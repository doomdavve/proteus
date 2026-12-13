/* The building window generator (scenery/building_windows.h): seeds are identity, windows follow
 * their facade record and wall exactly, and every migrated facade of the shipped packs expands
 * to windows that fit their wall and face outward. The pinned seeds were computed with Python's
 * zlib.crc32 and murmur3's finalizer, the formulas the facade shader repeats. */
#include "core/waterfront_city.h"
#include "core/waterfront_outer.h"
#include "scenery/building_windows.h"
#include "support/boat_test_scenery.h"

#include "core/boat_raylib_bridge.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static const BoatSceneryWindowStyle LEGACY = { 2.5f, 4, 1.5f, 3.2f, 2.2f, 1.9f, 1.5f, 1.5f, .035f };

static int seeds(void)
{
    // crc32("way/164963584") and the crc32 of its facades, continued, not recomputed.
    CHECK(building_window_facade_seed(0x9df80401u, 0) == 0x6b6a729eu);
    CHECK(building_window_facade_seed(0x9df80401u, 3) == 0xf2632324u);
    CHECK(building_window_facade_seed(0x9df80401u, 17) == 0x6478aff2u);
    CHECK(building_window_facade_seed(0xebba2ed3u, 1) == 0x74d85a01u);
    CHECK(building_window_facade_seed(0x15cba16du, 250) == 0x2e375177u);
    CHECK(building_window_seed(0x6b6a729eu, 0, 0) == 0xd19c0a6fu);
    CHECK(building_window_seed(0xf2632324u, 2, 1) == 0xe5de6477u);
    CHECK(building_window_seed(0x6478aff2u, 5, 4) == 0xd4b1fd71u);
    CHECK(building_window_seed(0x74d85a01u, 0, 2) == 0x3301c0bdu);
    CHECK(building_window_seed(0x2e375177u, 13, 9) == 0xbcce642fu);
    // Glass and occupancy follow the legacy mapping: seed % 7 and the hashed 3 of 8.
    CHECK(0xd19c0a6fu % 7 == 0 && !building_window_occupied(0xd19c0a6fu));
    BoatColor glass = building_window_glass(0xd19c0a6fu);
    CHECK(glass.r == 138 && glass.g == 185 && glass.b == 204 && glass.a == 255);
    CHECK(building_window_occupied(0x3301c0bdu) && building_window_occupied(0xbcce642fu));
    glass = building_window_glass(3);
    CHECK(glass.r == 181 && glass.g == 211 && glass.b == 221);
    glass = building_window_glass(6);
    CHECK(glass.r == 66 && glass.g == 100 && glass.b == 120);
    // A large sample: about three in eight lit, all three glasses used.
    unsigned lit = 0, kinds[3] = { 0 };
    uint32_t facade = building_window_facade_seed(0x12345678u, 9);
    for (unsigned bay = 0; bay < 100; ++bay)
        for (unsigned floor = 0; floor < 80; ++floor) {
            uint32_t seed = building_window_seed(facade, bay, floor);
            lit += building_window_occupied(seed);
            ++kinds[seed % 7 < 3 ? 0 : seed % 7 == 3 ? 1 : 2];
        }
    CHECK(lit > 8000 * 3 / 8 - 300 && lit < 8000 * 3 / 8 + 300);
    CHECK(kinds[0] > 3000 && kinds[1] > 700 && kinds[2] > 3000);
    // Distinct facades of one building and distinct buildings differ.
    CHECK(
        building_window_facade_seed(0x9df80401u, 4) != building_window_facade_seed(0x9df80401u, 3));
    CHECK(
        building_window_facade_seed(0x9df80402u, 3) != building_window_facade_seed(0x9df80401u, 3));
    return 0;
}

// Lit windows of a large sample at HOUR (virtual: the schedule takes a minute, never a clock).
static unsigned lit_at(unsigned profile, int minute, unsigned *occupied)
{
    unsigned lit = 0;
    *occupied = 0;
    uint32_t facade = building_window_facade_seed(0x4242u, 7);
    for (unsigned bay = 0; bay < 100; ++bay)
        for (unsigned floor = 0; floor < 80; ++floor) {
            uint32_t seed = building_window_seed(facade, bay, floor);
            *occupied += building_window_occupied(seed);
            lit += building_window_lit(profile, seed, minute);
        }
    return lit;
}

static int schedules(void)
{
    const unsigned total = 8000;
    unsigned occupied;
    // Without a clock every occupied window is lit, whatever its profile.
    for (unsigned p = 0; p < BUILDING_PROFILE_COUNT; ++p)
        CHECK(lit_at(p, -1, &occupied) == occupied);
    // Pinned: one occupied window of each kind (seeds found by search, stable by construction).
    unsigned residential[24];
    for (unsigned h = 0; h < 24; ++h)
        residential[h] = lit_at(BUILDING_PROFILE_RESIDENTIAL, (int)h * 60 + 30, &occupied);
    CHECK(occupied > total * 3 / 8 - 300 && occupied < total * 3 / 8 + 300);
    // Residential: none at midday, all occupied rooms in the evening, about 7% (3 of 16 of the
    // lit rooms) through the small hours, and a few early risers at 06:00.
    CHECK(residential[12] == 0 && residential[14] == 0);
    CHECK(residential[22] > occupied * 8 / 10 && residential[22] <= occupied);
    CHECK(residential[3] > total * 5 / 100 && residential[3] < total * 9 / 100);
    CHECK(residential[6] > total * 2 / 100 && residential[6] < total * 9 / 100);
    CHECK(residential[9] == 0);
    // Switch-on is spread over 16:00-20:00: a rising count, none before, all by 20:00.
    CHECK(lit_at(0, 15 * 60 + 59, &occupied) == 0 && lit_at(0, 21 * 60, &occupied) > 0);
    unsigned previous = 0;
    for (int minute = 16 * 60; minute <= 20 * 60; minute += 20) {
        unsigned now = lit_at(0, minute, &occupied);
        CHECK(now >= previous);
        previous = now;
    }
    // Bedtime is spread over 22:00-01:00: a falling count after, past midnight too.
    unsigned evening = lit_at(0, 21 * 60 + 59, &occupied),
             late = lit_at(0, 23 * 60 + 30, &occupied);
    unsigned after = lit_at(0, 60, &occupied), night = lit_at(0, 2 * 60, &occupied);
    CHECK(evening > late && late > after && after >= night && night > 0);
    // Districts differ: industrial is mostly dark in the evening, a quiet boatyard darker still,
    // a shop floor lit as residential in the working evening and dark late.
    unsigned shop = lit_at(BUILDING_PROFILE_WORKPLACE, 17 * 60, &occupied);
    CHECK(shop == occupied);
    CHECK(lit_at(BUILDING_PROFILE_WORKPLACE, 23 * 60, &occupied) < occupied / 8);
    unsigned industrial = lit_at(BUILDING_PROFILE_INDUSTRIAL, 20 * 60, &occupied);
    CHECK(industrial > occupied / 5 && industrial < occupied * 3 / 10);
    unsigned quiet = lit_at(BUILDING_PROFILE_QUIET, 18 * 60, &occupied);
    CHECK(quiet > occupied / 5 && quiet < occupied * 3 / 10);
    CHECK(lit_at(BUILDING_PROFILE_QUIET, 2 * 60, &occupied) == 0);
    CHECK(lit_at(BUILDING_PROFILE_INDUSTRIAL, 2 * 60, &occupied) > 0);
    // A window is never lit unless occupied; minutes wrap; an unknown profile reads as residential.
    for (uint32_t seed = 0; seed < 5000; ++seed) {
        for (int minute = 0; minute < 1440; minute += 97)
            CHECK(!building_window_lit(0, seed, minute) || building_window_occupied(seed));
        CHECK(building_window_lit(9, seed, 22 * 60) == building_window_lit(0, seed, 22 * 60));
        CHECK(
            building_window_lit(1, seed, 1440 + 17 * 60) == building_window_lit(1, seed, 17 * 60));
    }
    // The settled share the facade shader uses matches the sample within sampling error.
    for (unsigned p = 0; p < BUILDING_PROFILE_COUNT; ++p)
        for (int minute = 0; minute < 1440; minute += 60 + p * 7) {
            float share = building_window_lit_share(p, minute);
            float sampled = (float)lit_at(p, minute, &occupied) / total;
            CHECK(fabsf(share - sampled) < .03f);
        }
    CHECK(building_window_lit_share(0, -1) == 3.0f / 8);
    return 0;
}

typedef struct {
    size_t count;
    uint32_t hash; // Order-dependent over the corners and look.
    BuildingWindow first, last;
} Tally;

static void tally(const BuildingWindow *w, void *user)
{
    Tally *t = user;
    if (!t->count)
        t->first = *w;
    t->last = *w;
    ++t->count;
    uint32_t bits[14];
    memcpy(bits, w->corners, sizeof(w->corners)); // 12 floats
    bits[12] = (uint32_t)w->glass.r | (uint32_t)w->glass.g << 8 | (uint32_t)w->glass.b << 16;
    bits[13] = w->occupied | w->bay << 1 | w->floor << 16;
    for (int i = 0; i < 14; ++i)
        t->hash = (t->hash ^ bits[i]) * 16777619u;
}

// A flat wall along +X from (10, 5, 0) to (30, 5, 0), 12 m high, as (a, c, b), (a, d, c).
static int synthetic(void)
{
    static const BoatVec3 vertices[] = { { 10, 5, 0 }, { 30, 17, 0 }, { 30, 5, 0 }, { 10, 17, 0 },
        { 10, 5, 40 }, { 40, 5, 40 }, { 40, 20, 40 }, { 10, 20, 40 } };
    static const Triangle3D triangles[]
        = { { { 0, 1, 2 }, { 1, 2, 3, 255 } }, { { 0, 3, 1 }, { 1, 2, 3, 255 } },
              { { 4, 6, 5 }, { 1, 2, 3, 255 } }, { { 4, 7, 6 }, { 1, 2, 3, 255 } } };
    Mesh3D mesh = { vertices, triangles, 4 };
    BoatSceneryFacade facade = { 0x9df80401u, 0, 3, 4, 3, 0, 0 };
    BuildingWall wall;
    CHECK(building_wall(&mesh, &facade, &wall));
    CHECK(wall.length == 20 && wall.top == 17 && wall.along.x == 1 && wall.normal.z == -1
        && wall.normal.x == 0 && wall.origin.y == 5 && wall.end.x == 30);
    CHECK(building_window_count(&facade) == 12);
    Tally a = { 0 };
    CHECK(building_windows(&facade, &LEGACY, &wall, tally, &a) == 12 && a.count == 12);
    // First window: ground floor 2.2 x 1.9 at 2.5 m, 1.5 m up, 3.5 cm outside the wall (-Z).
    const BuildingWindow *w = &a.first;
    CHECK(w->corners[0].x == 12.5f && w->corners[0].y == 6.5f
        && fabsf(w->corners[0].z + .035f) < 1e-6f);
    CHECK(w->corners[1].y == 8.4f && fabsf(w->corners[2].x - 14.7f) < 1e-5f
        && w->corners[3].y == 6.5f);
    // Last: bay 3, floor 2, 1.5 x 1.5 at 14.5 m along, 11.9 m up from the base.
    w = &a.last;
    CHECK(w->bay == 3 && w->floor == 2 && fabsf(w->corners[0].x - 24.5f) < 1e-5f
        && fabsf(w->corners[0].y - (5 + 1.5f + 6.4f)) < 1e-5f
        && fabsf(w->corners[2].x - 26.0f) < 1e-5f
        && fabsf(w->corners[2].y - (w->corners[0].y + 1.5f)) < 1e-5f);
    // Each window agrees with the one-window call, and seeds are those of the formulas.
    BuildingWindow one;
    CHECK(building_window(&facade, &LEGACY, &wall, 3, 2, &one)
        && memcmp(one.corners, a.last.corners, sizeof(one.corners)) == 0
        && one.occupied == a.last.occupied && one.glass.g == a.last.glass.g);
    uint32_t seed = building_window_seed(building_window_facade_seed(0x9df80401u, 3), 3, 2);
    CHECK(one.occupied == building_window_occupied(seed)
        && one.glass.r == building_window_glass(seed).r);
    CHECK(!building_window(&facade, &LEGACY, &wall, 4, 0, &one)
        && !building_window(&facade, &LEGACY, &wall, 0, 3, &one));
    // Deterministic, and independent of the wall's place: the same id and facade number on another
    // wall (a different mesh position and triangle) draws the same glass and lit pattern.
    Tally b = { 0 };
    building_windows(&facade, &LEGACY, &wall, tally, &b);
    CHECK(b.hash == a.hash);
    BoatSceneryFacade moved = facade;
    moved.wall = 2;
    BuildingWall far_wall;
    CHECK(building_wall(&mesh, &moved, &far_wall) && far_wall.length == 30);
    for (unsigned floor = 0; floor < 3; ++floor)
        for (unsigned bay = 0; bay < 4; ++bay) {
            BuildingWindow p, q;
            CHECK(building_window(&facade, &LEGACY, &wall, bay, floor, &p)
                && building_window(&moved, &LEGACY, &far_wall, bay, floor, &q));
            CHECK(p.occupied == q.occupied && p.glass.r == q.glass.r && p.glass.g == q.glass.g);
        }
    // Another facade number of the same building changes the pattern.
    BoatSceneryFacade other = facade;
    other.index = 4;
    unsigned differing = 0;
    for (unsigned floor = 0; floor < 3; ++floor)
        for (unsigned bay = 0; bay < 4; ++bay) {
            BuildingWindow p, q;
            building_window(&facade, &LEGACY, &wall, bay, floor, &p);
            building_window(&other, &LEGACY, &wall, bay, floor, &q);
            differing += p.occupied != q.occupied || p.glass.r != q.glass.r;
        }
    CHECK(differing > 0);
    // The pane's faces tile the window exactly (their areas add up to its area), lie in its plane
    // and face outward; the reveal projects outward only, within the margin, deterministically.
    for (unsigned floor = 0; floor < 3; ++floor)
        for (unsigned bay = 0; bay < 4; ++bay) {
            BuildingWindow p;
            CHECK(building_window(&facade, &LEGACY, &wall, bay, floor, &p));
            // Every window is an exact rectangle on its wall: a skewed look in a picture comes from
            // the rasteriser (perspective, pixel stepping), not from the generator.
            BoatVec3 across = boat_vec3_sub(p.corners[3], p.corners[0]);
            BoatVec3 upward = boat_vec3_sub(p.corners[1], p.corners[0]);
            CHECK(fabsf(boat_vec3_dot(across, upward)) < 1e-4f
                && boat_vec3_dist(
                       boat_vec3_add(p.corners[0], boat_vec3_add(across, upward)), p.corners[2])
                    < 1e-4f);
            BuildingWindowFace faces[BUILDING_WINDOW_FACES_MAX], again[BUILDING_WINDOW_FACES_MAX];
            size_t n = building_window_faces(&p, faces);
            CHECK(n == 4 && building_window_faces(&p, again) == n
                && memcmp(faces, again, sizeof(faces[0]) * n) == 0);
            float area = 0,
                  whole = boat_vec3_len(boat_vec3_sub(p.corners[3], p.corners[0]))
                * (p.corners[1].y - p.corners[0].y);
            for (size_t i = 0; i < n; ++i) {
                BoatVec3 e1 = boat_vec3_sub(faces[i].corners[1], faces[i].corners[0]);
                BoatVec3 e2 = boat_vec3_sub(faces[i].corners[2], faces[i].corners[1]);
                BoatVec3 cross = boat_vec3_cross(e1, e2);
                CHECK(boat_vec3_dot(cross, wall.normal) > 0);
                area += boat_vec3_len(cross);
                for (int k = 0; k < 4; ++k)
                    CHECK(fabsf(faces[i].corners[k].z - p.corners[0].z) < 1e-5f);
            }
            CHECK(fabsf(area - whole) < 1e-3f * whole);
            BuildingWindowFace relief[BUILDING_WINDOW_REVEAL_MAX];
            size_t m = building_window_reveal(&p, &wall, relief);
            CHECK(
                m == (floor == 0 && boat_vec3_dist(p.corners[0], p.corners[3]) >= 1.8f ? 7u : 6u));
            for (size_t i = 0; i < m; ++i) {
                CHECK(relief[i].color.a == 0);
                BoatVec3 e1 = boat_vec3_sub(relief[i].corners[1], relief[i].corners[0]);
                BoatVec3 e2 = boat_vec3_sub(relief[i].corners[2], relief[i].corners[1]);
                CHECK(boat_vec3_len(boat_vec3_cross(e1, e2)) > 1e-4f);
                for (int k = 0; k < 4; ++k) {
                    // Out of the wall plane (z = 0 here, outward -Z) by at most the margin, never
                    // behind the wall.
                    float out = -relief[i].corners[k].z;
                    CHECK(out >= -1e-5f && out <= BUILDING_WINDOW_MARGIN);
                    CHECK(fabsf(relief[i].corners[k].x - 20) < 11 && relief[i].corners[k].y > 4.9f);
                }
            }
        }
    // A wall that is not the generated pair is refused.
    BoatSceneryFacade bad = facade;
    bad.wall = 1;
    CHECK(!building_wall(&mesh, &bad, &wall));
    bad.wall = 3;
    CHECK(!building_wall(&mesh, &bad, &wall));
    CHECK(!building_wall(NULL, &facade, &wall));
    return 0;
}

// Every facade of a loaded pack expands inside its wall and building, facing outward, once.
static int pack(const BoatMapDescription *map, size_t min_facades, size_t min_windows)
{
    const BoatMapDescription *full = boat_scenery_of(map);
    size_t buildings = 0, facades = 0, styles = 0;
    const BoatSceneryBuilding *b = boat_scenery_buildings(map, &buildings);
    const BoatSceneryFacade *f = boat_scenery_facades(map, &facades);
    const BoatSceneryWindowStyle *style = boat_scenery_window_styles(map, &styles);
    CHECK(full && b && f && style && styles == 8 && facades >= min_facades);
    size_t windows = 0, profiles[BUILDING_PROFILE_COUNT] = { 0 };
    uint32_t forward = 0, backward = 0;
    for (size_t k = 0; k < buildings; ++k) {
        for (size_t i = 0; i < b[k].facade_count; ++i) {
            const BoatSceneryFacade *w = &f[b[k].facade_first + i];
            CHECK(w->profile < BUILDING_PROFILE_COUNT);
            ++profiles[w->profile];
            const BoatSceneryWindowStyle *s = &style[w->style];
            BuildingWall wall;
            CHECK(building_wall(full->mesh, w, &wall));
            CHECK(wall.top
                > wall.origin.y + 2.5f); // Walls under 2.6 m (a cottage's floor) take none.
            // No two facades share a wall (no window set twice).
            for (size_t j = 0; j < i; ++j)
                CHECK(f[b[k].facade_first + j].wall != w->wall);
            Tally t = { 0 };
            CHECK(building_windows(w, s, &wall, tally, &t) == building_window_count(w));
            windows += t.count;
            forward += t.hash;
            // Corners: on the wall's outside, inside its extent and the building's bounds.
            for (unsigned floor = 0; floor < w->floors; floor += w->floors > 1 ? w->floors - 1 : 1)
                for (unsigned bay = 0; bay < w->bays; bay += w->bays > 1 ? w->bays - 1 : 1) {
                    BuildingWindow q;
                    CHECK(building_window(w, s, &wall, bay, floor, &q));
                    BoatVec3 edge = boat_vec3_sub(q.corners[2], q.corners[0]);
                    BoatVec3 up = boat_vec3_sub(q.corners[1], q.corners[0]);
                    BoatVec3 n = boat_vec3_cross(up, edge);
                    CHECK(
                        boat_vec3_dot(n, wall.normal) > 0 && fabsf(n.y) < 1e-3f * boat_vec3_len(n));
                    for (int c = 0; c < 4; ++c) {
                        BoatVec3 d = boat_vec3_sub(q.corners[c], wall.origin);
                        float along = boat_vec3_dot(d, wall.along);
                        float out = boat_vec3_dot(d, wall.normal);
                        CHECK(along >= -1e-3f && along <= wall.length + 1e-3f);
                        CHECK(fabsf(out - s->offset) < 1e-3f);
                        CHECK(q.corners[c].y >= wall.origin.y && q.corners[c].y <= wall.top);
                        CHECK(q.corners[c].x > b[k].min.x - .1f && q.corners[c].x < b[k].max.x + .1f
                            && q.corners[c].z > b[k].min.z - .1f
                            && q.corners[c].z < b[k].max.z + .1f);
                    }
                }
        }
        // Reversed order gives the same set (identity is the building, not the position).
        for (size_t i = b[k].facade_count; i-- > 0;) {
            const BoatSceneryFacade *w = &f[b[k].facade_first + i];
            BuildingWall wall;
            Tally t = { 0 };
            CHECK(building_wall(full->mesh, w, &wall));
            building_windows(w, &style[w->style], &wall, tally, &t);
            backward += t.hash;
        }
    }
    CHECK(forward == backward);
    CHECK(windows >= min_windows);
    printf("facade profiles: %zu residential, %zu workplace, %zu industrial, %zu quiet\n",
        profiles[0], profiles[1], profiles[2], profiles[3]);
    CHECK(profiles[BUILDING_PROFILE_RESIDENTIAL] > 0 && profiles[BUILDING_PROFILE_WORKPLACE] > 0);
    return 0;
}

int main(void)
{
    CHECK(seeds() == 0);
    CHECK(synthetic() == 0);
    CHECK(schedules() == 0);
    const BoatWorldDefinition *outer = boat_location(BOAT_LOCATION_OUTER);
    CHECK(boat_scenery_load_all(PROTEUS_SOURCE_DIR "/assets/"));
    CHECK(pack(&waterfront_city_river_map, 5000, 80000) == 0);
    CHECK(pack(outer->map, 20000, 250000) == 0);
    boat_scenery_unload();
    printf("building_windows=ok\n");
    return 0;
}

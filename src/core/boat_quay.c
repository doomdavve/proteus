#include "core/boat_quay.h"

#include "core/boat_cargo.h"
#include "core/boat_convoy.h"
#include "core/boat_math.h"
#include "core/boat_scene_definition.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_service.h"
#include "core/waterfront_traffic.h"

#include <math.h>
#include <string.h>

// Generous approach tolerances (LV1): forgiving on dinghy, HALV FEM and PLAN B.
static const float APPROACH_ENTER_SPEED = 2.2f; // m/s (~4.3 kt).
static const float APPROACH_KEEP_SPEED = 2.6f; // Hysteresis against wave bobbing.
static const float APPROACH_ANGLE = 40.0f * BOAT_DEG2RAD; // Either direction along quay.
static const float APPROACH_ALONG_SLACK = 3.5f; // Beyond quay->half_length.
static const float APPROACH_OUT_MIN = 0.25f; // Beyond hull half-beam.
static const float APPROACH_OUT_MAX = 7.0f; // Beyond hull half-beam.
static const float BERTH_CAST_GAP = 0.3f; // To a boat of the cast in a berth of its own.
static const float BESIDE_GAP = 0.9f; // Bow to stern between two boats at one quay.
static const float BERTH_FENDER_GAP = 0.75f; // Wall-to-gunwale gap (exceeds 0.35 m clearance).

// Standard story hull envelopes checked when validating every visitor quay.
static const BoatHull HULL_DINGHY = { 1.6f, 1.6f, 0.75f, 1.6f };
static const BoatHull HULL_FISHING = { 2.75f, 2.75f, 1.05f, 5.0f };
static const BoatHull HULL_PLANB = { 4.7f, 4.7f, 1.60f, 18.0f };

static const BoatHandling TEST_HANDLINGS[] = {
    { .thrust = 1.65f, .hull = &HULL_DINGHY },
    { .thrust = 5.0f, .hull = &HULL_FISHING },
    { .thrust = 8.0f, .hull = &HULL_PLANB },
    { .thrust = 11.0f, .hull = NULL }, // Speedboat (3.6 x 1.5 m).
};
enum { TEST_HANDLING_COUNT = (int)(sizeof(TEST_HANDLINGS) / sizeof(TEST_HANDLINGS[0])) };

static float handling_half_beam(const BoatHandling *handling)
{
    return handling && handling->hull ? handling->hull->half_beam : 0.75f;
}

static float handling_bow(const BoatHandling *handling)
{
    return handling && handling->hull ? handling->hull->bow : 2.0f;
}

static float handling_stern(const BoatHandling *handling)
{
    return handling && handling->hull ? handling->hull->stern : 1.6f;
}

static int nearest_place(const BoatGeneratedWorld *gw, BoatVec2 pos, float max_dist)
{
    float best = max_dist;
    int home = -1;
    for (size_t i = 0; i < gw->place_count; ++i) {
        const float d = hypotf(pos.x - gw->places[i].position.x, pos.y - gw->places[i].position.y);
        if (d < best) {
            best = d;
            home = (int)i;
        }
    }
    return home;
}

static float align_heading(float quay_heading, float preferred)
{
    const float rev = remainderf(quay_heading + BOAT_PI, 2 * BOAT_PI);
    const float d0 = fabsf(remainderf(preferred - quay_heading, 2 * BOAT_PI));
    const float d1 = fabsf(remainderf(preferred - rev, 2 * BOAT_PI));
    return d0 <= d1 ? quay_heading : rev;
}

static bool traffic_free_at(
    const BoatWorld *world, BoatVec2 pos, float heading, const BoatHandling *handling, double time)
{
    const BoatGeneratedWorld *gw = boat_generated_world(world->definition->map);
    if (!gw || !gw->life)
        return true;
    const float bow = handling_bow(handling), stern = handling_stern(handling);
    const float half_beam = handling_half_beam(handling);
    WaterfrontTrafficContact contact;
    if (waterfront_traffic_contact_height_scene(gw->life, pos, heading, bow + 0.8f, stern + 0.8f,
            half_beam + 0.8f, -1.0f, 3.0f, world->water, time, &contact))
        return false;
    for (unsigned v = 0; gw->life->services_present && v < gw->life->vessel_count; ++v) {
        WaterfrontServiceHull hull;
        if (!waterfront_service_hull(gw->life, v, time, &hull))
            continue;
        const BoatVec2 sp = { -hull.position.x, hull.position.z };
        const BoatVec2 rel = boat_vec2_sub(pos, sp);
        const BoatVec2 sfwd = { sinf(hull.heading), -cosf(hull.heading) };
        const BoatVec2 sright = { cosf(hull.heading), sinf(hull.heading) };
        const float along = fabsf(boat_vec2_dot(rel, sfwd));
        const float across = fabsf(boat_vec2_dot(rel, sright));
        const float my_len = fmaxf(bow, stern);
        // Oriented separation: a vessel on the opposite side of a solid 4 m jetty stays clear.
        const float d_cos = fabsf(cosf(heading - hull.heading));
        const float d_sin = fabsf(sinf(heading - hull.heading));
        const float proj_along = my_len * d_cos + half_beam * d_sin;
        const float proj_across = half_beam * d_cos + my_len * d_sin;
        if (along < hull.spec.length * 0.5f + proj_along + 1.2f
            && across < hull.spec.beam * 0.5f + proj_across + 1.2f)
            return false;
    }
    return true;
}

// Validate static clearance for a single hull in both directions along the quay.
static bool hull_clear_both(const BoatWorld *world, BoatVec2 wall, BoatVec2 outward, float heading,
    const BoatHandling *handling)
{
    const float base = handling_half_beam(handling) + BERTH_FENDER_GAP;
    for (float extra = 0; extra <= 0.9f; extra += 0.3f) {
        const BoatVec2 pos = boat_vec2_add(wall, boat_vec2_scale(outward, base + extra));
        if (!boat_map_water(&world->resources->map, pos, 1.4f))
            continue;
        Boat fwd = { .position = pos, .heading = heading };
        Boat rev = { .position = pos, .heading = remainderf(heading + BOAT_PI, 2 * BOAT_PI) };
        if (boat_handling_clear(&fwd, world, handling, 0)
            && boat_handling_clear(&rev, world, handling, 0))
            return true;
    }
    return false;
}

// Check static clearance for all hulls and timetable clearance against scheduled services/traffic.
static bool quay_clear_all(const BoatWorld *world, const BoatGeneratedWorld *gw,
    const bool serviced[BOAT_SCENE_BERTHS], BoatVec2 wall, BoatVec2 outward, float heading)
{
    const BoatVec2 ref_pos
        = boat_vec2_add(wall, boat_vec2_scale(outward, HULL_PLANB.half_beam + BERTH_FENDER_GAP));
    if (!boat_map_water(&world->resources->map, ref_pos, 1.8f))
        return false;
    // Fast rejection: check PLAN B first, then all hulls.
    if (!hull_clear_both(world, wall, outward, heading, &TEST_HANDLINGS[2]))
        return false;
    for (int i = 0; i < TEST_HANDLING_COUNT; ++i)
        if (i != 2 && !hull_clear_both(world, wall, outward, heading, &TEST_HANDLINGS[i]))
            return false;
    // Reject berths on the same face as any serviced berth (allowing opposite sides of a pier).
    if (gw->life) {
        for (unsigned bi = 0; bi < gw->life->berth_count; ++bi) {
            if (!serviced[bi])
                continue;
            const BoatSceneBerth *sb = &gw->life->berths[bi];
            const BoatVec2 rel = { ref_pos.x - sb->x, ref_pos.y - sb->z };
            const BoatVec2 sfwd = { sinf(sb->heading), -cosf(sb->heading) };
            const BoatVec2 sright = { cosf(sb->heading), sinf(sb->heading) };
            const float along = fabsf(boat_vec2_dot(rel, sfwd));
            const float across = fabsf(boat_vec2_dot(rel, sright));
            if (along < 12.0f && across < 5.5f)
                return false;
        }
        // Check approach water 7 m out so the player can actually enter and leave the berth.
        const BoatVec2 approach = boat_vec2_add(wall, boat_vec2_scale(outward, 7.0f));
        if (!boat_map_water(&world->resources->map, approach, 2.0f))
            return false;
        // Sample scheduled traffic & services across the full ferry/route timetable (every 4 s).
        for (int t = 0; t <= 2400; t += 4)
            if (!traffic_free_at(world, ref_pos, heading, &TEST_HANDLINGS[2], (double)t))
                return false;
    }
    return true;
}

// Check that a straight quay wall runs along [wall - half_len * tan, wall + half_len * tan].
static bool straight_quay_face(
    const BoatMap *map, BoatVec2 wall, BoatVec2 tangent, BoatVec2 outward, float half_len)
{
    for (float s = -half_len; s <= half_len + 0.01f; s += 1.5f) {
        const BoatVec2 p = boat_vec2_add(wall, boat_vec2_scale(tangent, s));
        const BoatVec2 water_pt = boat_vec2_add(p, boat_vec2_scale(outward, 0.7f));
        const BoatVec2 deck_pt = boat_vec2_sub(p, boat_vec2_scale(outward, 0.8f));
        if (!boat_map_physical_water(map, water_pt, 0.2f))
            return false;
        if (boat_map_physical_water(map, deck_pt, 0.05f))
            return false;
    }
    return true;
}

static bool str_contains(const char *haystack, const char *needle)
{
    if (!haystack || !needle || !needle[0])
        return false;
    const size_t nlen = strlen(needle);
    for (const char *p = haystack; *p; ++p)
        if (!strncmp(p, needle, nlen))
            return true;
    return false;
}

// Find the closest visible, non-aboard cast person at PLACE_NAME within MAX_DIST of WALL.
static int find_cast_greeter(
    const BoatCastView *view, const char *place_name, BoatVec2 wall, float deck_y, float max_dist)
{
    if (!view || !view->cast || !place_name)
        return -1;
    const BoatCast *cast = view->cast;
    float best = max_dist;
    int found = -1;
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        const bool visible = boat_cast_anyone(view) ? boat_cast_here(view, i) : !p->hidden;
        if (p->aboard[0] || !visible || strcmp(p->place, place_name) != 0)
            continue;
        if (!boat_cast_always(p->hours)) // They have a day of their own.
            continue;
        if (p->manner == BOAT_CAST_FISHES || p->manner == BOAT_CAST_SITS
            || p->manner == BOAT_CAST_SLEEPS || p->manner == BOAT_CAST_ROWS)
            continue;
        if (fabsf(p->spot.y - deck_y) > 0.6f)
            continue;
        const float d = hypotf(p->spot.x - wall.x, p->spot.z - wall.y);
        if (d < best) {
            best = d;
            found = (int)i;
        }
    }
    return found;
}

// Populate bollards, sign post, and greeter walk points on solid deck behind WALL.
static void furnish_quay(BoatVisitorQuay *q, const BoatMap *map, const BoatGeneratedWorld *gw,
    const BoatCastView *cast, int place_idx)
{
    const BoatVec2 tan = q->tangent, out = q->outward;
    const float y = q->deck_y;
    const float bollard_span = fminf(3.4f, q->half_length - 1.2f);
    for (int i = 0; i < 2; ++i) {
        const float s = i == 0 ? bollard_span : -bollard_span;
        const BoatVec2 p = boat_vec2_sub(
            boat_vec2_add(q->wall, boat_vec2_scale(tan, s)), boat_vec2_scale(out, 0.55f));
        q->bollards[i] = (BoatVec3) { p.x, y, p.y };
    }
    // Place the visitors' sign behind one end of the berth on solid deck.
    q->sign = (BoatVec3) { q->wall.x - out.x * 1.0f, y, q->wall.y - out.y * 1.0f };
    static const float sign_along[] = { -4.4f, 4.4f, -3.8f, 3.8f, 0.0f };
    static const float sign_back[] = { 1.15f, 0.75f };
    bool sign_placed = false;
    for (int b = 0; b < 2 && !sign_placed; ++b) {
        for (int a = 0; a < 5 && !sign_placed; ++a) {
            const BoatVec2 p
                = boat_vec2_sub(boat_vec2_add(q->wall, boat_vec2_scale(tan, sign_along[a])),
                    boat_vec2_scale(out, sign_back[b]));
            if (!boat_map_physical_water(map, p, 0.1f)) {
                q->sign = (BoatVec3) { p.x, y, p.y };
                sign_placed = true;
            }
        }
    }
    // Greeter stands right at the quay edge beside the moored boat.
    BoatVec2 stand = boat_vec2_sub(q->wall, boat_vec2_scale(out, 0.9f));
    if (boat_map_physical_water(map, stand, 0.05f))
        stand = boat_vec2_sub(q->wall, boat_vec2_scale(out, 0.55f));
    q->greet_stand = (BoatVec3) { stand.x, y, stand.y };

    // Resident coat colour fallback from this village's first resident.
    q->greeter_coat = (BoatColor) { 58, 92, 124, 255 };
    for (size_t r = 0; gw->residents && r < gw->resident_count; ++r) {
        const BoatArchipelagoResident *res = &gw->residents[r];
        if (nearest_place(gw, (BoatVec2) { res->start.x, res->start.z }, 350.0f) == place_idx) {
            q->greeter_coat = res->coat;
            break;
        }
    }
    // Prefer a nearby cast person on the same quay deck; otherwise walk in along the quay.
    const char *pname = gw->places[place_idx].name;
    q->greeter_cast = find_cast_greeter(cast, pname, q->wall, y, 24.0f);
    if (q->greeter_cast >= 0) {
        const BoatCastSpot *sp = &cast->cast->people[q->greeter_cast].spot;
        q->greet_start = (BoatVec3) { sp->x, sp->y, sp->z };
    } else {
        q->greet_start = q->greet_stand;
        static const float walk_along[] = { 4.8f, -4.8f, 3.2f, -3.2f };
        for (int a = 0; a < 4; ++a) {
            const BoatVec2 p
                = boat_vec2_sub(boat_vec2_add(q->wall, boat_vec2_scale(tan, walk_along[a])),
                    boat_vec2_scale(out, 0.95f));
            if (!boat_map_physical_water(map, p, 0.1f)) {
                q->greet_start = (BoatVec3) { p.x, y, p.y };
                break;
            }
        }
    }
}

// Compute wall, outward normal, tangent and deck height from an authored empty berth.
static bool berth_wall(const BoatGeneratedWorld *gw, const BoatMap *map, unsigned bi,
    BoatVec2 *out_wall, BoatVec2 *out_outward, BoatVec2 *out_tangent, float *out_heading,
    float *out_deck_y)
{
    const BoatSceneBerth *b = &gw->life->berths[bi];
    const BoatVec2 bpos = { b->x, b->z };
    if (bi < gw->mooring_count) {
        const BoatVec3 m0 = gw->moorings[bi][0], m1 = gw->moorings[bi][1];
        const BoatVec2 p0 = { -m0.x, m0.z }, p1 = { -m1.x, m1.z };
        const BoatVec2 diff = boat_vec2_sub(p1, p0);
        const float len = boat_vec2_len(diff);
        if (len > 1.0f) {
            const BoatVec2 mid = boat_vec2_scale(boat_vec2_add(p0, p1), 0.5f);
            BoatVec2 tan = boat_vec2_scale(diff, 1.0f / len);
            BoatVec2 out = { -tan.y, tan.x };
            if (boat_vec2_dot(boat_vec2_sub(bpos, mid), out) < 0)
                out = boat_vec2_scale(out, -1.0f);
            // March from mooring line into water to locate exact timber quay face.
            BoatVec2 wall = mid;
            for (float d = 0.0f; d <= 5.0f; d += 0.15f) {
                const BoatVec2 pt = boat_vec2_add(mid, boat_vec2_scale(out, d));
                if (boat_map_physical_water(map, pt, 0.05f)) {
                    wall = pt;
                    break;
                }
            }
            *out_wall = wall;
            *out_outward = out;
            *out_tangent = tan;
            *out_heading = align_heading(atan2f(tan.x, -tan.y), b->heading);
            *out_deck_y = (m0.y + m1.y) * 0.5f;
            return true;
        }
    }
    // Fallback without mooring tie points: probe perpendicular to berth heading.
    const BoatVec2 tan = { sinf(b->heading), -cosf(b->heading) };
    BoatVec2 best_out = { -tan.y, tan.x };
    float best_d = 99.0f;
    for (int side = -1; side <= 1; side += 2) {
        const BoatVec2 dir = boat_vec2_scale((BoatVec2) { -tan.y, tan.x }, (float)side);
        for (float d = 0.5f; d <= 6.0f; d += 0.25f) {
            const BoatVec2 pt = boat_vec2_sub(bpos, boat_vec2_scale(dir, d));
            if (!boat_map_physical_water(map, pt, 0.05f)) {
                if (d < best_d) {
                    best_d = d;
                    best_out = dir;
                }
                break;
            }
        }
    }
    if (best_d > 50.0f)
        return false;
    *out_wall = boat_vec2_sub(bpos, boat_vec2_scale(best_out, best_d - 0.15f));
    *out_outward = best_out;
    *out_tangent = tan;
    *out_heading = b->heading;
    const float gh = boat_generated_ground(
        &gw->ground, boat_vec2_sub(*out_wall, boat_vec2_scale(best_out, 1.0f)));
    *out_deck_y = gh > 0.8f ? gh : 1.6f;
    return true;
}

typedef struct {
    BoatVec2 wall, outward, tangent;
    float heading, deck_y, half_length;
    int source_berth;
    float score;
} Candidate;

static float nearest_cast_dist(
    const BoatCastView *view, const char *place_name, BoatVec2 pos, float *out_y)
{
    if (!view || !view->cast || !place_name)
        return 1e9f;
    const BoatCast *cast = view->cast;
    float best = 1e9f;
    for (unsigned i = 0; i < cast->person_count; ++i) {
        const BoatCastPerson *p = &cast->people[i];
        const bool visible = boat_cast_anyone(view) ? boat_cast_here(view, i) : !p->hidden;
        if (p->aboard[0] || !visible || strcmp(p->place, place_name) != 0
            || !boat_cast_always(p->hours))
            continue;
        const float d = hypotf(p->spot.x - pos.x, p->spot.z - pos.y);
        if (d < best) {
            best = d;
            if (out_y)
                *out_y = p->spot.y;
        }
    }
    return best;
}

// Nearest flat quay-level resident footway point belonging to PLACE_IDX.
static float nearest_resident_quay(
    const BoatGeneratedWorld *gw, int place_idx, BoatVec2 pos, float *out_y)
{
    float best = 1e9f;
    float best_y = 1.6f;
    for (size_t r = 0; gw->residents && r < gw->resident_count; ++r) {
        const BoatArchipelagoResident *res = &gw->residents[r];
        if (nearest_place(gw, (BoatVec2) { res->start.x, res->start.z }, 350.0f) != place_idx)
            continue;
        const BoatVec3 ends[2] = { res->start, res->end };
        const BoatVec3 *pts = res->point_count ? res->points : ends;
        const unsigned cnt = res->point_count ? res->point_count : 2;
        for (unsigned k = 0; k < cnt; ++k) {
            if (pts[k].y < 1.1f || pts[k].y > 3.6f)
                continue;
            const bool sloped = (k + 1 < cnt && fabsf(pts[k + 1].y - pts[k].y) > 0.08f)
                && (k == 0 || fabsf(pts[k].y - pts[k - 1].y) > 0.08f);
            if (sloped)
                continue;
            const float d = hypotf(pts[k].x - pos.x, pts[k].z - pos.y);
            if (d < best) {
                best = d;
                best_y = pts[k].y;
            }
        }
    }
    if (out_y)
        *out_y = best_y;
    return best;
}

unsigned boat_quay_resolve(const BoatGeneratedWorld *generated, const BoatWorld *world,
    const BoatCastView *cast, BoatVisitorQuay out[BOAT_QUAYS_MAX])
{
    if (!generated || !world || !world->resources || !boat_map_ready(&world->resources->map)
        || !out)
        return 0;
    const BoatMap *map = &world->resources->map;
    const Mesh3D *mesh = map->description->mesh;

    // Mark berths used by any scheduled service (ferry, fishing trips, leisure trips, saltvik).
    bool serviced[BOAT_SCENE_BERTHS] = { 0 };
    if (generated->life && generated->life->services_present) {
        for (unsigned s = 0; s < generated->life->service_count; ++s) {
            const BoatSceneService *sv = &generated->life->services[s];
            for (unsigned k = 0; k <= sv->later_count; ++k) {
                const char *bid = boat_scene_service_stop_berth(sv, k);
                const BoatSceneBerth *b = bid ? boat_scene_find_berth(generated->life, bid) : NULL;
                if (b)
                    serviced[b - generated->life->berths] = true;
            }
        }
    }

    unsigned count = 0;
    for (size_t pi = 0; pi < generated->place_count && count < BOAT_QUAYS_MAX; ++pi) {
        const BoatArchipelagoPlace *place = &generated->places[pi];
        if (!place->name || !place->name[0] || !(place->radius > 0))
            continue;
        // Only inhabited places get physical visitor quays.
        unsigned residents = 0;
        for (size_t r = 0; generated->residents && r < generated->resident_count; ++r)
            if (nearest_place(generated,
                    (BoatVec2) { generated->residents[r].start.x, generated->residents[r].start.z },
                    350.0f)
                == (int)pi)
                ++residents;
        if (!residents)
            continue;

        Candidate best = { .score = 1e9f, .source_berth = -1 };

        // Tier 1: Unscheduled empty berth whose nearest place is pi.
        if (generated->life) {
            for (unsigned bi = 0; bi < generated->life->berth_count; ++bi) {
                const BoatSceneBerth *b = &generated->life->berths[bi];
                if (!b->empty || serviced[bi])
                    continue;
                if (nearest_place(generated, (BoatVec2) { b->x, b->z }, 240.0f) != (int)pi)
                    continue;
                BoatVec2 wall, outward, tangent;
                float heading = 0, deck_y = 1.6f;
                if (!berth_wall(generated, map, bi, &wall, &outward, &tangent, &heading, &deck_y))
                    continue;
                if (!quay_clear_all(world, generated, serviced, wall, outward, heading))
                    continue;
                float score
                    = hypotf(wall.x - place->position.x, wall.y - place->position.y) * 0.25f;
                if (!str_contains(b->id, "visit"))
                    score += 30.0f;
                const float cd = nearest_cast_dist(cast, place->name, wall, NULL);
                if (cd < 35.0f)
                    score -= 40.0f - cd;
                if (score < best.score) {
                    best = (Candidate) { .wall = wall,
                        .outward = outward,
                        .tangent = tangent,
                        .heading = heading,
                        .deck_y = deck_y,
                        .half_length = 6.0f,
                        .source_berth = (int)bi,
                        .score = score };
                }
            }
        }

        // Tier 2: Derived clear main-wharf face or opposite face of a serviced outer pier.
        if (best.score >= 1e8f) {
            // 2a: Check opposite side of serviced empty piers belonging to pi (e.g. outer ferry
            // pier).
            if (generated->life) {
                for (unsigned bi = 0; bi < generated->life->berth_count; ++bi) {
                    const BoatSceneBerth *b = &generated->life->berths[bi];
                    if (!b->empty || !serviced[bi] || bi >= generated->mooring_count)
                        continue;
                    if (nearest_place(generated, (BoatVec2) { b->x, b->z }, 240.0f) != (int)pi)
                        continue;
                    const BoatVec3 m0 = generated->moorings[bi][0], m1 = generated->moorings[bi][1];
                    const BoatVec2 p0 = { -m0.x, m0.z }, p1 = { -m1.x, m1.z };
                    const float len = boat_vec2_dist(p0, p1);
                    if (len < 3.0f)
                        continue;
                    const BoatVec2 mid = boat_vec2_scale(boat_vec2_add(p0, p1), 0.5f);
                    const BoatVec2 tan = boat_vec2_scale(boat_vec2_sub(p1, p0), 1.0f / len);
                    BoatVec2 ferry_out = { -tan.y, tan.x };
                    if (boat_vec2_dot(boat_vec2_sub((BoatVec2) { b->x, b->z }, mid), ferry_out) < 0)
                        ferry_out = boat_vec2_scale(ferry_out, -1.0f);
                    const BoatVec2 opp_out = boat_vec2_scale(ferry_out, -1.0f);
                    BoatVec2 opp_wall = { 0 };
                    bool found_edge = false;
                    for (float d = 1.0f; d <= 7.0f; d += 0.15f) {
                        const BoatVec2 pt = boat_vec2_add(mid, boat_vec2_scale(opp_out, d));
                        if (boat_map_physical_water(map, pt, 0.05f)) {
                            opp_wall = pt;
                            found_edge = true;
                            break;
                        }
                    }
                    if (!found_edge || !straight_quay_face(map, opp_wall, tan, opp_out, 5.0f))
                        continue;
                    const float heading = align_heading(atan2f(tan.x, -tan.y), b->heading);
                    if (!quay_clear_all(world, generated, serviced, opp_wall, opp_out, heading))
                        continue;
                    const float deck_y = (m0.y + m1.y) * 0.5f;
                    // Prefer the main wharf beside the cast person if one exists, so give outer
                    // pier a modest baseline score (around +55).
                    const float score = 55.0f
                        + hypotf(opp_wall.x - place->position.x, opp_wall.y - place->position.y)
                            * 0.1f;
                    if (score < best.score) {
                        best = (Candidate) { .wall = opp_wall,
                            .outward = opp_out,
                            .tangent = tan,
                            .heading = heading,
                            .deck_y = deck_y,
                            .half_length = 5.5f,
                            .source_berth = -1,
                            .score = score };
                    }
                }
            }

            // 2b: Scan BoatMap shore edges adjacent to this village's quay-level residents / cast.
            for (size_t ei = 0; ei < map->shore_count; ++ei) {
                const BoatVec3 va = mesh->vertices[map->shore[ei].a];
                const BoatVec3 vb = mesh->vertices[map->shore[ei].b];
                const BoatVec2 a = { -va.x, va.z }, b = { -vb.x, vb.z };
                const float elen = boat_vec2_dist(a, b);
                if (elen < 2.0f)
                    continue;
                const BoatVec2 emid = boat_vec2_scale(boat_vec2_add(a, b), 0.5f);
                if (hypotf(emid.x - place->position.x, emid.y - place->position.y) > 240.0f)
                    continue;
                const BoatVec2 tan = boat_vec2_scale(boat_vec2_sub(b, a), 1.0f / elen);
                const BoatVec2 n1 = { -tan.y, tan.x };
                const bool w1 = boat_map_physical_water(
                    map, boat_vec2_add(emid, boat_vec2_scale(n1, 1.4f)), 0.1f);
                const bool w2 = boat_map_physical_water(
                    map, boat_vec2_sub(emid, boat_vec2_scale(n1, 1.4f)), 0.1f);
                if (w1 == w2)
                    continue;
                const BoatVec2 out = w1 ? n1 : boat_vec2_scale(n1, -1.0f);
                const float heading = atan2f(tan.x, -tan.y);
                const int steps = elen > 6.0f ? (int)ceilf(elen / 4.0f) : 1;
                for (int si = 0; si < steps; ++si) {
                    const float frac = ((float)si + 0.5f) / (float)steps;
                    const BoatVec2 pt = boat_vec2_lerp(a, b, frac);
                    if (nearest_place(generated, pt, 240.0f) != (int)pi)
                        continue;
                    float res_y = 1.6f, cast_y = 1.6f;
                    const float rdist = nearest_resident_quay(generated, (int)pi, pt, &res_y);
                    const float cdist = nearest_cast_dist(cast, place->name, pt, &cast_y);
                    if (rdist > 14.0f && cdist > 18.0f)
                        continue;
                    if (cdist < 25.0f)
                        res_y = cast_y;
                    if (!straight_quay_face(map, pt, tan, out, 5.5f))
                        continue;
                    // Strongly favour tying up right beside the village speaker on the main wharf.
                    float score = cdist < 28.0f ? cdist : 35.0f + rdist * 1.5f;
                    if (!boat_map_water(map, boat_vec2_add(pt, boat_vec2_scale(out, 14.0f)), 2.5f))
                        score += 18.0f;
                    if (score >= best.score)
                        continue;
                    if (!quay_clear_all(world, generated, serviced, pt, out, heading))
                        continue;
                    best = (Candidate) { .wall = pt,
                        .outward = out,
                        .tangent = tan,
                        .heading = heading,
                        .deck_y = res_y,
                        .half_length = 6.0f,
                        .source_berth = -1,
                        .score = score };
                }
            }
        }

        if (best.score < 1e8f) {
            BoatVisitorQuay *q = &out[count++];
            *q = (BoatVisitorQuay) { .valid = true,
                .place = (int)pi,
                .wall = best.wall,
                .outward = best.outward,
                .tangent = best.tangent,
                .heading = best.heading,
                .deck_y = best.deck_y,
                .half_length = best.half_length,
                .source_berth = best.source_berth };
            furnish_quay(q, map, generated, cast, (int)pi);
        }
    }
    return count;
}

const BoatVisitorQuay *boat_quay_for_place(const BoatVisitorQuay *quays, unsigned count, int place)
{
    for (unsigned i = 0; quays && i < count; ++i)
        if (quays[i].valid && quays[i].place == place)
            return &quays[i];
    return NULL;
}

bool boat_quay_berth_pose(const BoatVisitorQuay *quay, const BoatWorld *world,
    const BoatHandling *handling, float preferred_heading, double time, BoatVec2 *out_position,
    float *out_heading)
{
    if (!quay || !quay->valid || !world || !world->resources)
        return false;
    const float hdg = align_heading(quay->heading, preferred_heading);
    const float base = handling_half_beam(handling) + BERTH_FENDER_GAP;
    for (float extra = 0.0f; extra <= 1.2f; extra += 0.15f) {
        const BoatVec2 pos
            = boat_vec2_add(quay->wall, boat_vec2_scale(quay->outward, base + extra));
        if (!boat_map_water(&world->resources->map, pos, 1.2f))
            continue;
        Boat candidate = { .position = pos, .heading = hdg };
        if (boat_handling_clear(&candidate, world, handling, time)) {
            if (out_position)
                *out_position = pos;
            if (out_heading)
                *out_heading = hdg;
            return true;
        }
    }
    return false;
}

// Whether a boat of HANDLING can lie at POS, for all but what comes by on the timetable.
static bool lies_clear(const BoatWorld *world, const BoatCast *cast, const BoatHandling *handling,
    BoatVec2 pos, float heading, double time)
{
    const Boat boat = { .position = pos, .heading = heading };
    if (!boat_map_water(&world->resources->map, pos, 1.2f)
        || !boat_handling_clear(&boat, world, handling, time))
        return false;
    const float length = 2 * fmaxf(handling_bow(handling), handling_stern(handling));
    for (unsigned i = 0; cast && i < cast->boat_count; ++i)
        for (unsigned k = 0; k < cast->boats[i].berth_count; ++k) {
            const BoatCastBerth *berth = &cast->boats[i].berths[k];
            if (boat_convoy_gap(pos, heading, length, 2 * handling_half_beam(handling),
                    berth->position, berth->heading, cast->boats[i].look.length,
                    cast->boats[i].look.beam)
                < BERTH_CAST_GAP)
                return false;
        }
    return true;
}

bool boat_quay_timetable_clear(const BoatWorld *world, const BoatHandling *handling, BoatVec2 pos,
    float heading, int *second, int samples)
{
    for (; samples > 0 && *second <= BOAT_QUAY_TIMETABLE; --samples) {
        if (!traffic_free_at(world, pos, heading, handling, (double)*second))
            return false;
        *second += 4; // As quay_clear_all samples it.
    }
    return true;
}

static float segment_distance(BoatVec2 p, BoatVec2 a, BoatVec2 b)
{
    const BoatVec2 way = boat_vec2_sub(b, a);
    const float square = boat_vec2_len_sqr(way);
    const float t
        = square > 0 ? boat_clamp(boat_vec2_dot(boat_vec2_sub(p, a), way) / square, 0, 1) : 0;
    return boat_vec2_dist(p, boat_vec2_add(a, boat_vec2_scale(way, t)));
}

// Whether a boat of HANDLING at POS would lie where a boat of CAST comes by, on its route or on the
// way in to a berth.
static bool in_the_way(
    const BoatCast *cast, const BoatHandling *handling, BoatVec2 pos, float heading)
{
    const BoatVec2 forward = { sinf(heading), -cosf(heading) };
    const float ends[] = { handling_bow(handling), 0, -handling_stern(handling) };
    for (unsigned i = 0; cast && i < cast->boat_count; ++i) {
        const BoatCastBoat *b = &cast->boats[i];
        const float room = handling_half_beam(handling) + b->look.beam * .5f + BERTH_CAST_GAP;
        for (int e = 0; e < 3; ++e) {
            const BoatVec2 p = boat_vec2_add(pos, boat_vec2_scale(forward, ends[e]));
            for (unsigned k = 1; k < b->route.count; ++k)
                if (segment_distance(p, b->route.points[k - 1], b->route.points[k]) < room)
                    return true;
            for (unsigned k = 0; k < b->berth_count; ++k)
                if (b->berths[k].round
                    && segment_distance(p, b->berths[k].by, b->berths[k].position) < room)
                    return true;
        }
    }
    return false;
}

// Whether POS lies along QUAY's wall, or what goes on from it, and not off the end.
static bool along_wall(const BoatVisitorQuay *quay, const BoatWorld *world,
    const BoatHandling *handling, BoatVec2 pos, float heading)
{
    const BoatVec2 forward = { sinf(heading), -cosf(heading) };
    const float in = handling_half_beam(handling) + BERTH_FENDER_GAP + 2.4f;
    for (int at = -1; at <= 1; ++at) {
        const BoatVec2 p = boat_vec2_sub(
            boat_vec2_add(pos, boat_vec2_scale(forward, at * .5f * handling_bow(handling))),
            boat_vec2_scale(quay->outward, in));
        if (!boat_map_physical_water(&world->resources->map, p, .05f))
            return true;
    }
    return false;
}

BoatLyingHull boat_quay_kept_berth(const BoatVisitorQuay *quay, const BoatHandling *handling)
{
    const float half = handling_half_beam(handling);
    return (BoatLyingHull) { .position
        = boat_vec2_add(quay->wall, boat_vec2_scale(quay->outward, half + BERTH_FENDER_GAP)),
        .heading = quay->heading,
        .length = handling_bow(handling) + handling_stern(handling),
        .beam = 2 * half };
}

typedef struct {
    const BoatWorld *world;
    const BoatCast *cast;
    const BoatHandling *handling;
    const BoatLyingHull *there;
    unsigned count;
    float heading;
    double time;
} Berthing;

static bool fits(const Berthing *b, BoatVec2 pos, bool strict)
{
    const float length = handling_bow(b->handling) + handling_stern(b->handling);
    for (unsigned i = 0; i < b->count; ++i) // The cheapest first.
        if (boat_convoy_gap(pos, b->heading, length, 2 * handling_half_beam(b->handling),
                b->there[i].position, b->there[i].heading, b->there[i].length, b->there[i].beam)
            < BESIDE_GAP * .5f - .05f)
            return false;
    return !(strict && in_the_way(b->cast, b->handling, pos, b->heading))
        && lies_clear(b->world, b->cast, b->handling, pos, b->heading, b->time);
}

// At anchor round POINT. QUAY, or NULL, is the one whose way in must stay free.
static bool anchored(
    const Berthing *b, const BoatVisitorQuay *quay, BoatVec2 point, bool strict, BoatVec2 *out)
{
    for (int away = 6; away <= 78; away += 4)
        for (int n = 0; n < 16; ++n) {
            const float a = n * BOAT_PI / 8;
            const BoatVec2 pos
                = { point.x + (float)away * cosf(a), point.y + (float)away * sinf(a) };
            const BoatVec2 in = quay ? boat_vec2_sub(pos, quay->wall) : (BoatVec2) { 0 };
            if (quay && fabsf(boat_vec2_dot(in, quay->tangent)) < 12)
                continue;
            if (fits(b, pos, strict)) {
                *out = pos;
                return true;
            }
        }
    return false;
}

bool boat_quay_anchored_pose(BoatVec2 point, float heading, const BoatWorld *world,
    const BoatCast *cast, const BoatHandling *handling, const BoatLyingHull *there, unsigned count,
    double time, BoatVec2 *out_position)
{
    if (!world || !world->resources || !out_position || (count && !there))
        return false;
    const Berthing b = { world, cast, handling, there, count, heading, time };
    return anchored(&b, NULL, point, true, out_position)
        || anchored(&b, NULL, point, false, out_position);
}

static bool outside_of(const Berthing *b, const BoatVisitorQuay *quay, const BoatLyingHull *other,
    bool strict, BoatVec2 *out)
{
    const BoatVec2 pos = boat_vec2_add(other->position,
        boat_vec2_scale(
            quay->outward, other->beam * .5f + handling_half_beam(b->handling) + BESIDE_GAP * .5f));
    if (!fits(b, pos, strict))
        return false;
    *out = pos;
    return true;
}

// Along the wall of QUAY, ahead of the first boat or astern of it, or up to FARTHER metres on.
static bool in_line(
    const Berthing *b, const BoatVisitorQuay *quay, float farther, bool strict, BoatVec2 *out)
{
    const BoatVec2 forward = { sinf(b->heading), -cosf(b->heading) };
    const BoatLyingHull *first = b->there;
    const float length = handling_bow(b->handling) + handling_stern(b->handling);
    const float gap = handling_half_beam(b->handling) + BERTH_FENDER_GAP;
    const float along = boat_vec2_dot(boat_vec2_sub(first->position, quay->wall), forward);
    for (float more = 0; more <= farther; more += 1)
        for (int end = 0; end < 2; ++end) {
            const float off = (first->length + length) * .5f + BESIDE_GAP + more;
            for (float extra = 0; extra <= 1.2f; extra += .3f) {
                const BoatVec2 pos = boat_vec2_add(
                    boat_vec2_add(quay->wall, boat_vec2_scale(forward, along + (end ? -off : off))),
                    boat_vec2_scale(quay->outward, gap + extra));
                if ((!more || along_wall(quay, b->world, b->handling, pos, b->heading))
                    && fits(b, pos, strict)) {
                    *out = pos;
                    return true;
                }
            }
        }
    return false;
}

bool boat_quay_lying_pose(const BoatVisitorQuay *quay, const BoatWorld *world, const BoatCast *cast,
    const BoatHandling *handling, const BoatLyingHull *there, unsigned count, bool outside,
    double time, BoatVec2 *out_position)
{
    if (!quay || !quay->valid || !world || !world->resources || !out_position || !there || !count)
        return false;
    const Berthing b = { world, cast, handling, there, count, there[0].heading, time };
    for (int pass = 0; pass < 2; ++pass) {
        const bool strict = !pass;
        if (in_line(&b, quay, 0, strict, out_position)
            || (outside && outside_of(&b, quay, &there[0], strict, out_position))
            || in_line(&b, quay, 24, strict, out_position))
            return true;
        for (unsigned i = 1; i < count; ++i)
            if (outside_of(&b, quay, &there[i], strict, out_position))
                return true;
        if (anchored(&b, quay, boat_vec2_add(quay->wall, boat_vec2_scale(quay->outward, 8)), strict,
                out_position))
            return true;
    }
    return outside_of(&b, quay, &there[0], false, out_position);
}

bool boat_quay_approach(const BoatVisitorQuay *quay, const BoatWorld *world, const Boat *boat,
    const BoatHandling *handling, double time, bool was_ready, BoatVec2 *out_position,
    float *out_heading)
{
    if (!quay || !quay->valid || !world || !boat || boat->motion_state != BOAT_WATERBORNE)
        return false;
    const float speed = hypotf(boat->velocity.x, boat->velocity.y);
    const float max_speed = was_ready ? APPROACH_KEEP_SPEED : APPROACH_ENTER_SPEED;
    if (speed > max_speed)
        return false;
    const BoatVec2 rel = boat_vec2_sub(boat->position, quay->wall);
    const float along = boat_vec2_dot(rel, quay->tangent);
    const float out = boat_vec2_dot(rel, quay->outward);
    const float half_beam = handling_half_beam(handling);
    if (fabsf(along) > quay->half_length + APPROACH_ALONG_SLACK)
        return false;
    if (out < half_beam + APPROACH_OUT_MIN || out > half_beam + APPROACH_OUT_MAX)
        return false;
    const float hdg = align_heading(quay->heading, boat->heading);
    const float angle_err = fabsf(remainderf(boat->heading - hdg, 2 * BOAT_PI));
    if (angle_err > APPROACH_ANGLE)
        return false;
    BoatVec2 pos = { 0 };
    float berth_hdg = hdg;
    if (!boat_quay_berth_pose(quay, world, handling, boat->heading, time, &pos, &berth_hdg))
        return false;
    if (!traffic_free_at(world, pos, berth_hdg, handling, time))
        return false;
    if (out_position)
        *out_position = pos;
    if (out_heading)
        *out_heading = berth_hdg;
    return true;
}

bool boat_quay_approach_launch(const BoatVisitorQuay *quay, const BoatWorld *world,
    const BoatHandling *handling, double time, BoatVec2 *out_position, float *out_heading)
{
    if (!quay || !quay->valid || !world || !world->resources)
        return false;
    static const struct {
        float out_dist, along_shift;
    } tries[] = {
        { 28.0f, 5.0f },
        { 24.0f, 4.0f },
        { 32.0f, 0.0f },
        { 22.0f, -5.0f },
        { 18.0f, 0.0f },
    };
    for (unsigned i = 0; i < sizeof(tries) / sizeof(tries[0]); ++i) {
        const BoatVec2 pos = boat_vec2_add(
            boat_vec2_add(quay->wall, boat_vec2_scale(quay->outward, tries[i].out_dist)),
            boat_vec2_scale(quay->tangent, tries[i].along_shift));
        const BoatVec2 aim = boat_vec2_add(quay->wall, boat_vec2_scale(quay->outward, 2.5f));
        const BoatVec2 to_quay = boat_vec2_sub(aim, pos);
        const float hdg = atan2f(to_quay.x, -to_quay.y);
        if (!boat_map_water(&world->resources->map, pos, 2.5f))
            continue;
        Boat candidate = { .position = pos, .heading = hdg };
        if (boat_handling_clear(&candidate, world, handling, time)
            && traffic_free_at(world, pos, hdg, handling, time)) {
            if (out_position)
                *out_position = pos;
            if (out_heading)
                *out_heading = hdg;
            return true;
        }
    }
    return false;
}

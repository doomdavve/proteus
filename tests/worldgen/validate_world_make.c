#include "scenery/boat_world_pack.h"
#include "scenery/boat_world_write.h"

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

typedef struct {
    double done;
    bool back; // The bar went backwards.
    int steps[MAKE_STEPS];
    int stop_at; // A step, or -1.
    int refuse; // So many worlds.
    size_t size;
    unsigned char *pack;
} Watch;

static bool progress(void *context, WorldMakeStep step, double done)
{
    Watch *w = context;
    w->back = w->back || done < w->done;
    w->done = done;
    ++w->steps[step];
    return (int)step != w->stop_at;
}

static WorldInspection inspect(void *context, const MadeWorld *made)
{
    Watch *w = context;
    if (w->refuse-- > 0)
        return INSPECT_REFUSE;
    w->pack = boat_world_write(made, &w->size);
    return w->pack ? INSPECT_KEEP : INSPECT_NO_MEMORY;
}

static int check_orders(void)
{
    MadeWorld *made;
    CHECK(world_make(NULL, &made) == MAKE_BAD_INPUT && !made);
    CHECK(world_make(&(WorldOrder) { .seed = 5 }, &made) == MAKE_BAD_INPUT && !made);
    WorldStyle style = world_style_lofoten;
    style.palette_count = 0;
    CHECK(world_make(&(WorldOrder) { .style = &style }, &made) == MAKE_BAD_INPUT && !made);
    Watch w = { .stop_at = MAKE_TERRAIN };
    const WorldOrder order
        = { .style = &world_style_lofoten, .seed = 57, .progress = progress, .context = &w };
    CHECK(world_make(&order, &made) == MAKE_STOPPED && !made);
    CHECK(w.steps[MAKE_TERRAIN] == 1 && !w.steps[MAKE_SETTLE]);
    world_made_free(NULL);
    return 0;
}

// The map ends in open water on every side.
static int check_sea(const TerrainMesh *m)
{
    CHECK(m->columns == 232 && m->rows == 232);
    for (int n = 0; n < m->columns; ++n) {
        CHECK(!m->ground[n] && !m->ground[(m->rows - 1) * m->columns + n]);
        CHECK(!m->ground[n * m->columns] && !m->ground[n * m->columns + m->columns - 1]);
    }
    for (size_t n = 0; n < m->water_count; ++n)
        for (int k = 0; k < 3; ++k)
            CHECK(m->vertices[m->triangles[n].vertices[k]].y == 0);
    return 0;
}

// The game takes the pack, and it says what the world does.
static int check_pack(const MadeWorld *made, Watch *w)
{
    static BoatWorldPack pack;
    BoatWorldPackFailure failure;
    if (!boat_world_pack_load_bytes(&pack, w->pack, w->size, &failure)) {
        char text[256];
        boat_world_pack_failure_text(&failure, text, sizeof(text));
        fprintf(stderr, "%s\n", text);
        return 1;
    }
    CHECK(pack.world.identity.seed == made->seed && pack.map.ocean);
    CHECK(pack.scenery.triangle_count == made->mesh.triangle_count);
    CHECK(pack.water.triangle_count == made->mesh.water_count);
    CHECK(pack.life.berth_count == (unsigned)made->traffic->berth_count);
    CHECK(pack.life.service_count == (unsigned)made->traffic->craft_count);
    CHECK(boat_world_pack_leave(&pack));
    w->pack[w->size / 2] ^= 1;
    CHECK(!boat_world_pack_verify(w->pack, w->size, &failure) && !strcmp(failure.rule, "hash"));
    return 0;
}

// A player's choices change only what they name, and always fit.
static int check_choices(void)
{
    const WorldStyle *base = &world_style_lofoten;
    WorldStyle same = world_style_choose(base, STYLE_HIGH_MOUNTAINS, STYLE_SOME_VILLAGES);
    CHECK(
        same.range.top == base->range.top && !memcmp(same.quota, base->quota, sizeof(same.quota)));
    CHECK(!world_style_choose(base, STYLE_NO_MOUNTAINS, STYLE_SOME_VILLAGES).range.top);
    const int32_t low
        = world_style_choose(base, STYLE_LOW_MOUNTAINS, STYLE_SOME_VILLAGES).range.top;
    CHECK(low > base->range.least && low < base->range.top);
    int32_t before = 0;
    for (int v = STYLE_FEW_VILLAGES; v <= STYLE_MANY_VILLAGES; ++v) {
        const WorldStyle style = world_style_choose(base, STYLE_HIGH_MOUNTAINS, (StyleVillages)v);
        int32_t all = 1; // The start's harbour.
        for (int role = 0; role < COAST_ROLES; ++role)
            all += style.quota[role];
        CHECK(all > before && all <= SETTLE_PLANS);
        before = all;
    }
    return 0;
}

int main(void)
{
    if (check_orders() || check_choices())
        return 1;
    // Its first world is refused, so another candidate must follow.
    Watch w = { .stop_at = -1, .refuse = 1 };
    const WorldOrder order = { .style = &world_style_lofoten,
        .seed = 57,
        .progress = progress,
        .inspect = inspect,
        .context = &w };
    MadeWorld *made;
    CHECK(world_make(&order, &made) == MAKE_DONE);
    CHECK(!w.back && w.done == 1 && w.steps[MAKE_COAST] == made->tried);
    int refused = 0;
    for (int32_t n = 0; n < made->tried; ++n)
        refused += made->candidates[n].fault == CANDIDATE_REFUSED;
    CHECK(refused == 1 && made->candidates[made->tried - 1].fault == CANDIDATE_MADE);
    CHECK(made->place_count > 1 && !made->places[0].start && made->places[1].start);
    size_t size;
    unsigned char *again = boat_world_write(made, &size);
    CHECK(again && size == w.size && !memcmp(again, w.pack, size));
    free(again);
    if (check_sea(&made->mesh) || check_pack(made, &w))
        return 1;
    free(w.pack);
    world_made_free(made);
    puts("world_make=ok");
    return 0;
}

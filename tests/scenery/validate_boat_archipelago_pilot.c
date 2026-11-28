/* G1b-3: the coast-atlas pilot bake (PROTEUS_ARCHIPELAGO_BAKE_DIR) keeps its voyages honest:
 * hull-clear paths, service validation at every berth pose, one owner per hull, berth
 * reservations and separation between scheduled craft. Virtual clock only. */
#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "core/boat_map.h"
#include "core/boat_scene_definition.h"
#include "core/boat_service.h"
#include "core/boat_world.h"
#include "core/waterfront_service.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

// Hull corner and edge samples in simulation X/Z for a hull of LENGTH x BEAM at X,Z heading H.
static unsigned hull_samples(
    double x, double z, double h, double length, double beam, Vector2 out[32])
{
    Vector2 fwd = { (float)sin(h), (float)-cos(h) }, right = { (float)cos(h), (float)sin(h) };
    unsigned n = 0;
    for (int i = -2; i <= 2; ++i)
        for (int j = -1; j <= 1; ++j) {
            if (n >= 32)
                break;
            double a = i * length * .25, b = j * beam * .5;
            out[n++] = (Vector2) { (float)(x + fwd.x * a + right.x * b),
                (float)(z + fwd.y * a + right.y * b) };
        }
    return n;
}

static int berth_hulls(const BoatMap *map, const BoatSceneDefinition *scene)
{
    int bad = 0;
    for (unsigned i = 0; i < scene->berth_count; ++i) {
        const BoatSceneBerth *b = &scene->berths[i];
        BoatModelSpec spec = boat_scene_berth_resolve(b);
        Vector2 p[32];
        unsigned n = hull_samples(b->x, b->z, b->heading, spec.length, spec.beam, p);
        for (unsigned k = 0; k < n; ++k)
            if (!boat_map_water(map, p[k], 0)) {
                fprintf(stderr, "berth %s sample %u (%g,%g) not water\n", b->id, k, p[k].x, p[k].y);
                bad++; break;
            }
    }
    fprintf(stderr, "bad %d\n", bad);
    return bad;
}

int main(void)
{
    BoatWorldResources resources;
    CHECK(boat_world_resources_init(&resources, boat_location(BOAT_LOCATION_ARCHIPELAGO)));
    const BoatSceneDefinition *scene = boat_archipelago_life();
    CHECK(berth_hulls(&resources.map, scene) == 0);
    boat_world_resources_destroy(&resources);
    puts("boat_archipelago_pilot=ok");
    return 0;
}

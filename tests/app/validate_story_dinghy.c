#include "render/boat_cargo_view.h"
#include "render/boat_dinghy.h"
#include "support/boat_test_world.h"
#include "wake_velocity/wake_wave_trial.h"

#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

int main(void)
{
    static BoatSession s;
    static BoatPluginRevision revision;
    static BoatCalls calls;
    static BoatModel crew, loaded;
    WakeVillageBoat v;
    boat_session_init(&s, test_world(BOAT_LOCATION_BASIN), (BoatWater) { 0 });
    wake_village_boat_open_dinghy(&v, &s);
    const BoatHandling *live = s.handling;
    const BoatCargoWorkboat *own = wake_village_boat_shown(&v);
    CHECK(own && !own->id[0] && own->visual.length == 3.2f && own->visual.beam == 1.5f);
    CHECK(live->hull == &own->hull && live->open_rail && live->displacement);
    CHECK(wake_village_boat_is_dinghy(&v));

    boat_dinghy(&crew, &s.boat, 1);
    boat_cargo_view_dinghy(&loaded, &s.boat, 1, true);
    CHECK(!loaded.overflow && loaded.mesh.triangle_count > crew.mesh.triangle_count);
    CHECK(!memcmp(loaded.vertices, crew.vertices, 3 * crew.mesh.triangle_count * sizeof(BoatVec3)));

    revision.free.boat_count = 1;
    revision.free.boats[0] = (BoatSceneWorkBoat) {
        .id = "plan_b", .model = BOAT_SCENE_WORK_MODEL_WORKBOAT, .length = 9.4f, .beam = 3.2f
    };
    calls.revision = &revision;
    strcpy(calls.objective.boat, "plan_b");
    CHECK(wake_village_boat_update(&v, &calls, &s));
    CHECK(!wake_village_boat_is_dinghy(&v) && !live->open_rail && live->hull == &v.boat.hull);
    calls.objective.boat[0] = 0;
    CHECK(wake_village_boat_update(&v, &calls, &s));
    CHECK(s.handling == live && live->hull == &own->hull && live->open_rail);
    CHECK(wake_village_boat_shown(&v) == own && wake_village_boat_is_dinghy(&v));

    s.handling = &boat_handling_speedboat;
    wake_wave_boat(&v, &s, (WakeWaveTrial) { .sea = 'A' });
    CHECK(wake_village_boat_is_dinghy(&v) && !s.handling->open_rail);
    s.handling = &boat_handling_speedboat;
    wake_wave_boat(&v, &s, (WakeWaveTrial) { .sea = 'D' });
    CHECK(wake_village_boat_is_dinghy(&v) && s.handling->open_rail);
    boat_session_destroy(&s);
    test_worlds_close();
    return 0;
}

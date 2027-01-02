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

    // The fullest crew, and the fullest quay: every boat there is, and as many again of one kind.
    static BoatModel quay;
    const BoatCargoWorkboat plan_b = boat_cargo_workboat_from(&(BoatSceneWorkBoat) {
        .id = "plan_b", .model = BOAT_SCENE_WORK_MODEL_WORKBOAT, .length = 9.4f, .beam = 3.2f });
    boat_cargo_view_fishing(&quay, &s.boat, 1, true);
    BoatFlag flag = { 0 };
    boat_flag_reset(&flag, boat_pose_hull(&s.boat), boat_pose_velocity(&s.boat), 1);
    boat_crew_flag(&quay, &s.boat, &flag.surface, true);
    CHECK(!quay.overflow);
    const BoatTransferVisual across = { .from_hull = BOAT_CREW_HULL_DINGHY,
        .to_hull = BOAT_CREW_HULL_FISHING,
        .quay_outward = { 1, 0 },
        .parcel = true };
    boat_transfer_mesh(&quay, &across, 1, true);
    boat_crew_flag(&quay, &s.boat, &flag.surface, true);
    CHECK(!quay.overflow);
    boat_model_begin(&quay);
    boat_crew_hull_moored(&quay, BOAT_CREW_HULL_DINGHY, &s.boat);
    boat_crew_hull_moored(&quay, BOAT_CREW_HULL_FISHING, &s.boat);
    boat_cargo_view_moored(&quay, &s.boat, &plan_b);
    boat_cargo_view_moored(&quay, &s.boat, &plan_b);
    CHECK(!quay.overflow);

    // The picture is mirrored: a name on a hull has to be too, as on the boats of the harbours.
    static BoatModel named;
    BoatCargoWorkboat lettered = plan_b;
    snprintf(lettered.visual.name, sizeof(lettered.visual.name), "PLAN B");
    boat_model_begin(&quay);
    boat_cargo_view_moored(&quay, &s.boat, &lettered);
    CHECK(boat_model_generate_oriented(&named, lettered.visual, true));
    CHECK(quay.mesh.triangle_count == named.mesh.triangle_count);
    for (size_t i = 0; i < named.mesh.triangle_count; ++i) {
        const BoatVec3 p
            = boat_pose_attachment(&s.boat, named.vertices[named.mesh.triangles[i].vertices[0]]);
        CHECK(!memcmp(&p, &quay.vertices[3 * i], sizeof(p)));
    }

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

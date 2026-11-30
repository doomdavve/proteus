#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "core/boat_scene_definition.h"

// PROTEUS_ARCHIPELAGO_BAKE_DIR (CMake) swaps in another bake through forwarding headers in the
// build tree: an offline pilot such as assets/geometry/archipelago-pilot. Unset, the shipped bake
// below is compiled exactly as before.
//
// Baked life does not state WaterfrontRouteDefinition.fishing_workboats, which every Skerry Reach
// bake means; its only actor_count field opens the traffic definition, so it is set there.
#define actor_count fishing_workboats = true, .actor_count
#ifdef PROTEUS_ARCHIPELAGO_BAKE
#include "archipelago_bake/life.h"
#undef actor_count
#include "archipelago_bake/places.h"
#include "archipelago_bake/water.h"
#else
#include "../../assets/geometry/archipelago/life.h"
#undef actor_count
#include "../../assets/geometry/archipelago/places.h"
#include "../../assets/geometry/archipelago/water.h"
#endif

// A bake may state its own counts (an undressed pilot has none) and ground-table origin.
#ifndef ARCHIPELAGO_RESIDENT_COUNT
#define ARCHIPELAGO_RESIDENT_COUNT                                                                 \
    (sizeof(archipelago_residents) / sizeof(archipelago_residents[0]))
#endif
#ifndef ARCHIPELAGO_MOORING_COUNT
#define ARCHIPELAGO_MOORING_COUNT (sizeof(archipelago_moorings) / sizeof(archipelago_moorings[0]))
#endif
#ifndef ARCHIPELAGO_LANTERN_COUNT
#define ARCHIPELAGO_LANTERN_COUNT (sizeof(archipelago_lanterns) / sizeof(archipelago_lanterns[0]))
#endif
#ifndef ARCHIPELAGO_WINDOW_COUNT
#define ARCHIPELAGO_WINDOW_COUNT (sizeof(archipelago_windows) / sizeof(archipelago_windows[0]))
#endif
#ifndef ARCHIPELAGO_SPAWN_X
#define ARCHIPELAGO_SPAWN_X 0.0f
#define ARCHIPELAGO_SPAWN_Z 0.0f
#define ARCHIPELAGO_SPAWN_HEADING 0.0f
#endif
#ifndef ARCHIPELAGO_GROUND_X0
#define ARCHIPELAGO_GROUND_X0 (-1600)
#define ARCHIPELAGO_GROUND_Z0 (-3104)
#define ARCHIPELAGO_GROUND_STEP 32
#endif

static const Mesh3D archipelago
    = { archipelago_water_vertices, archipelago_water_triangles, archipelago_navigation_triangles };
static const Mesh3D archipelago_surface = { archipelago_water_vertices, archipelago_water_triangles,
    sizeof(archipelago_water_triangles) / sizeof(archipelago_water_triangles[0]) };

const BoatMapDescription boat_archipelago_map = { .mesh = &archipelago,
    .bridge_first_triangle = archipelago_navigation_triangles,
    .generated = &boat_archipelago_world };
const BoatMapDescription boat_archipelago_water_surface = { .mesh = &archipelago_surface,
    .bridge_first_triangle
    = sizeof(archipelago_water_triangles) / sizeof(archipelago_water_triangles[0]) };

// The identity stays unset: the compiled headers carry no seed, recipe or content hash (the bake's
// manifest.json does, and is not compiled).
const BoatGeneratedWorld boat_archipelago_world = {
    .map = &boat_archipelago_map,
    .water_surface = &boat_archipelago_water_surface,
    .life = &archipelago_life,
    .spawn = { ARCHIPELAGO_SPAWN_X, ARCHIPELAGO_SPAWN_Z },
    .spawn_heading = ARCHIPELAGO_SPAWN_HEADING,
    .ground = { archipelago_ground_cm, archipelago_ground_columns, archipelago_ground_rows,
        ARCHIPELAGO_GROUND_X0, ARCHIPELAGO_GROUND_Z0, ARCHIPELAGO_GROUND_STEP },
    .places = archipelago_places,
    .place_count = sizeof(archipelago_places) / sizeof(archipelago_places[0]),
    .moorings = archipelago_moorings,
    .mooring_count = ARCHIPELAGO_MOORING_COUNT,
    .windows = archipelago_windows,
    .window_count = ARCHIPELAGO_WINDOW_COUNT,
    .lanterns = archipelago_lanterns,
    .lantern_count = ARCHIPELAGO_LANTERN_COUNT,
    .residents = archipelago_residents,
    .resident_count = ARCHIPELAGO_RESIDENT_COUNT,
};

const BoatArchipelagoPlace *boat_archipelago_places(size_t *count)
{
    if (count)
        *count = boat_archipelago_world.place_count;
    return boat_archipelago_world.places;
}

const Vector3 *boat_archipelago_moorings(unsigned berth)
{
    return berth < boat_archipelago_world.mooring_count ? boat_archipelago_world.moorings[berth]
                                                        : NULL;
}

BoatModelSpec boat_archipelago_fishing_spec(void)
{
    BoatModelSpec s = boat_model_preset(BOAT_MODEL_WORKBOAT);
    s.bow_width = .12f;
    s.stern_width = .7f;
    s.cabin_length = 2.8f;
    s.cabin_offset = 2.1f;
    s.windshield_rake = .04f;
    s.mast_height = 6.4f;
    s.work_deck = false;
    s.fenders = true;
    s.hull = (Color) { 203, 151, 53, 255 };
    s.deck = (Color) { 156, 116, 65, 255 };
    s.trim = (Color) { 70, 62, 45, 255 };
    return s;
}

Vector2 boat_archipelago_spawn(float *heading)
{
    if (heading)
        *heading = boat_archipelago_world.spawn_heading;
    return boat_archipelago_world.spawn;
}

const BoatSceneDefinition *boat_archipelago_life(void) { return boat_archipelago_world.life; }

const BoatArchipelagoResident *boat_archipelago_residents(size_t *count)
{
    if (count)
        *count = boat_archipelago_world.resident_count;
    return boat_archipelago_world.residents;
}

float boat_archipelago_ground(Vector2 position)
{
    return boat_generated_ground(&boat_archipelago_world.ground, position);
}

const BoatArchipelagoLantern *boat_archipelago_lanterns(size_t *count)
{
    if (count)
        *count = boat_archipelago_world.lantern_count;
    return boat_archipelago_world.lanterns;
}

const BoatArchipelagoWindow *boat_archipelago_windows(size_t *count)
{
    if (count)
        *count = boat_archipelago_world.window_count;
    return boat_archipelago_world.windows;
}

#include "core/boat_archipelago.h"
#include "core/boat_clock.h"
#include "core/boat_scene_definition.h"

#include <math.h>

// PROTEUS_ARCHIPELAGO_BAKE_DIR (CMake) swaps in another bake through forwarding headers in the
// build tree: an offline pilot such as assets/geometry/archipelago-pilot. Unset, the shipped bake
// below is compiled exactly as before.
#ifdef PROTEUS_ARCHIPELAGO_BAKE
#include "archipelago_bake/life.h"
#include "archipelago_bake/places.h"
#include "archipelago_bake/water.h"
#else
#include "../../assets/geometry/archipelago/life.h"
#include "../../assets/geometry/archipelago/places.h"
#include "../../assets/geometry/archipelago/water.h"
#endif

// A bake may state its own counts (an undressed pilot has none) and ground-table origin.
#ifndef ARCHIPELAGO_RESIDENT_COUNT
#define ARCHIPELAGO_RESIDENT_COUNT (sizeof(archipelago_residents) / sizeof(archipelago_residents[0]))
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

const BoatMapDescription boat_archipelago_map = { &archipelago, archipelago_navigation_triangles };
const BoatMapDescription boat_archipelago_water_surface = { &archipelago_surface,
    sizeof(archipelago_water_triangles) / sizeof(archipelago_water_triangles[0]) };

const BoatArchipelagoPlace *boat_archipelago_places(size_t *count)
{
    if (count)
        *count = sizeof(archipelago_places) / sizeof(archipelago_places[0]);
    return archipelago_places;
}

const Vector3 *boat_archipelago_moorings(unsigned berth)
{
    return berth < ARCHIPELAGO_MOORING_COUNT
        ? archipelago_moorings[berth]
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
        *heading = ARCHIPELAGO_SPAWN_HEADING;
    return (Vector2) { ARCHIPELAGO_SPAWN_X, ARCHIPELAGO_SPAWN_Z };
}

const BoatSceneDefinition *boat_archipelago_life(void) { return &archipelago_life; }

const BoatArchipelagoResident *boat_archipelago_residents(size_t *count)
{
    if (count)
        *count = ARCHIPELAGO_RESIDENT_COUNT;
    return archipelago_residents;
}

float boat_archipelago_ground(Vector2 position)
{
    float u = (position.x - ARCHIPELAGO_GROUND_X0) / ARCHIPELAGO_GROUND_STEP,
          v = (position.y - ARCHIPELAGO_GROUND_Z0) / ARCHIPELAGO_GROUND_STEP;
    if (!(u >= 0 && v >= 0 && u < archipelago_ground_columns - 1
            && v < archipelago_ground_rows - 1))
        return 0;
    int x = (int)floorf(u), z = (int)floorf(v);
    float tx = u - x, tz = v - z;
    const unsigned short *a = archipelago_ground_cm + z * archipelago_ground_columns + x;
    const unsigned short *b = a + archipelago_ground_columns;
    return ((a[0] + (a[1] - (float)a[0]) * tx) * (1 - tz) + (b[0] + (b[1] - (float)b[0]) * tx) * tz)
        * .01f;
}

const BoatArchipelagoLantern *boat_archipelago_lanterns(size_t *count)
{
    if (count)
        *count = ARCHIPELAGO_LANTERN_COUNT;
    return archipelago_lanterns;
}

const BoatArchipelagoWindow *boat_archipelago_windows(size_t *count)
{
    if (count)
        *count = ARCHIPELAGO_WINDOW_COUNT;
    return archipelago_windows;
}

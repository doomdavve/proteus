#ifndef PROTEUS_WATERFRONT_TRAFFIC_H
#define PROTEUS_WATERFRONT_TRAFFIC_H

#include "core/boat_model.h"
#include "core/boat_water.h"

#define WATERFRONT_TRAFFIC_VESSELS 4 // Gothenburg defaults; other maps can supply their own routes.
// A3.5j: the outer map's upstream ferries and schooner (waterfront_upstream.h) follow them at
// indices WATERFRONT_TRAFFIC_VESSELS and up, active only where BoatWater.upstream is set.
#define WATERFRONT_TRAFFIC_ALL (WATERFRONT_TRAFFIC_VESSELS + 4)
#define WATERFRONT_TRAFFIC_TRIAL WATERFRONT_TRAFFIC_ALL // Contact index of the race trial ferry.
#define WATERFRONT_TRAFFIC_WAKE_SEGMENTS 8
#define WATERFRONT_TRAFFIC_WAKES (WATERFRONT_TRAFFIC_VESSELS * WATERFRONT_TRAFFIC_WAKE_SEGMENTS * 2)
#define WATERFRONT_CAST_WAKES (32 * 8 * 2) // Behind the boats of a package's cast.
#define WATERFRONT_TRAFFIC_WAKE_CAPACITY                                                           \
    (WATERFRONT_TRAFFIC_ALL * 16 * 2 + 32 + WATERFRONT_CAST_WAKES)
#define WATERFRONT_SERVICE_WAKE_VESSELS 6
#define WATERFRONT_TRAFFIC_LIGHTS 3
#define WATERFRONT_TRAFFIC_RECIPE_SLOTS 8 // Registered craft recipes; slots follow the defaults.
#define WATERFRONT_TRAFFIC_MESH_SLOTS (WATERFRONT_TRAFFIC_ALL + WATERFRONT_TRAFFIC_RECIPE_SLOTS)

typedef struct {
    BoatVec3 position, velocity; // Renderer/world X/Z, rest waterline Y=0.
    float heading, yaw_rate; // Model bow -Z; same heading as the reflected-X simulation.
} WaterfrontVesselMotion;

typedef struct {
    int id;
    Transform3D pose;
    WaterfrontVesselMotion motion;
    BoatVec3 lights[WATERFRONT_TRAFFIC_LIGHTS]; // port, starboard, stern
} WaterfrontVesselState;

typedef struct {
    Transform3D pose; // Shared unit plane, X across the trail, Z along it.
    BoatColor color;
} WaterfrontTrafficWake;

struct WaterfrontRouteDefinition;
struct BoatSceneDefinition;

typedef struct {
    int vessel_count; // WATERFRONT_TRAFFIC_VESSELS, or WATERFRONT_TRAFFIC_ALL upstream.
    unsigned char mesh[WATERFRONT_TRAFFIC_ALL]; // 0..7 compiled slots; 8+ registered recipe.
    WaterfrontVesselState vessels[WATERFRONT_TRAFFIC_ALL];
    // M4: actors that only provide a service vessel's path; renderers skip them entirely.
    bool hidden[WATERFRONT_TRAFFIC_ALL];
    bool lift; // Upstream: Hisingsbron's lift span, at LIFT_POSE (waterfront_upstream.h).
    Transform3D lift_pose;
    int wake_count;
    int service_wake_count[WATERFRONT_SERVICE_WAKE_VESSELS]; // Per-vessel cosmetic attribution.
    WaterfrontTrafficWake wakes[WATERFRONT_TRAFFIC_WAKE_CAPACITY];
    // L3.1: borrowed accepted route definition that produced this snapshot; NULL is compiled.
    const struct WaterfrontRouteDefinition *routes;
} WaterfrontTrafficFrame;

typedef struct {
    int vessel;
    BoatVec2 normal, velocity, local; // Simulation X/Z; contact point local to player hull.
    float penetration;
} WaterfrontTrafficContact;

// INDEX runs to WATERFRONT_TRAFFIC_ALL; the upstream vessels' entries are valid everywhere,
// but only upstream worlds evaluate, draw and collide with them.
BoatModelSpec waterfront_traffic_spec(int index);
const Mesh3D *waterfront_traffic_mesh(int index);
const Mesh3D *waterfront_traffic_mesh_slot(int slot);
// L3.1: the same queries against a caller-owned definition; NULL selects compiled defaults.
BoatModelSpec waterfront_traffic_spec_routes(
    const struct WaterfrontRouteDefinition *routes, int index);
const Mesh3D *waterfront_traffic_mesh_routes(
    const struct WaterfrontRouteDefinition *routes, int index);
// Closed authored routes; negative time supports wakes across the start and lap boundary.
WaterfrontVesselMotion waterfront_traffic_motion(int index, double time);
WaterfrontVesselMotion waterfront_traffic_motion_routes(
    const struct WaterfrontRouteDefinition *routes, int index, double time);
double waterfront_traffic_period(int index); // Exact route period in seconds.
double waterfront_traffic_period_routes(const struct WaterfrontRouteDefinition *routes, int index);
void waterfront_traffic_evaluate(BoatWater water, double time, WaterfrontTrafficFrame *frame);
void waterfront_traffic_evaluate_routes(const struct WaterfrontRouteDefinition *routes,
    BoatWater water, double time, WaterfrontTrafficFrame *frame);
// M4: as evaluate_routes for SCENE, but actors whose route a service uses are hidden: the harbor
// frame draws that vessel. Historical serviced hulls supply cosmetic trails exactly once;
// these persist for up to 5.6 seconds after emission and never add physical waves.
void waterfront_traffic_evaluate_scene(const struct BoatSceneDefinition *scene, BoatWater water,
    double time, WaterfrontTrafficFrame *frame);
// One piece of a trail from A to B, in renderer coordinates, on the water. FADE is 1 when new.
void waterfront_traffic_trail(BoatWater water, double time, WaterfrontTrafficFrame *frame,
    BoatVec3 a, BoatVec3 b, float width, float fade);
int waterfront_traffic_actor_count(const struct WaterfrontRouteDefinition *routes);
// Opt-in race fixture: an independent four-emitter pool seeded from 16 seconds of actual
// scenery motion. Advance once per fixed tick before boat physics; ordinary traffic is unchanged.
bool waterfront_traffic_wakes_init(BoatWakeObjects *wakes, double time);
bool waterfront_traffic_wakes_step(BoatWakeObjects *wakes, double time);
// Full rectangle SAT against moving, padded traffic hulls. Traffic follows its route;
// only the player responds. No basin traffic or traffic AI. The height-aware variant also
// checks WATER's opt-in authored ferry hull (vessel WATERFRONT_TRAFFIC_TRIAL) and, where
// WATER.upstream is set, the upstream vessels.
bool waterfront_traffic_contact(BoatVec2 position, float heading, float bow, float stern,
    float half_beam, double time, WaterfrontTrafficContact *contact);
bool waterfront_traffic_contact_height(BoatVec2 position, float heading, float bow, float stern,
    float half_beam, float bottom, float top, BoatWater water, double time,
    WaterfrontTrafficContact *contact);
// L3.2: the same contacts and camera exclusion against the accepted scene's travelling craft.
bool waterfront_traffic_contact_height_scene(const struct BoatSceneDefinition *scene,
    BoatVec2 position, float heading, float bow, float stern, float half_beam, float bottom,
    float top, BoatWater water, double time, WaterfrontTrafficContact *contact);
bool waterfront_traffic_camera_clear(BoatVec3 position, double time, float clearance);
bool waterfront_traffic_camera_clear_scene(
    const struct BoatSceneDefinition *scene, BoatVec3 position, double time, float clearance);

#endif

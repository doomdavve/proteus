#ifndef PROTEUS_WATERFRONT_SCENE_H
#define PROTEUS_WATERFRONT_SCENE_H

#include "core/boat_water.h"
#include "core/waterfront_city.h"
#include "core/waterfront_flock.h"
#include "core/waterfront_harbor.h"
#include "core/waterfront_traffic.h"
#include "platform/boat_image.h"
#include "render/boat_flag.h"
#include "render/boat_skin.h"
#include "render/renderer3d.h"
#include "render/waterfront_corner.h"
#include "render/waterfront_lighting.h"

// Renderer-independent authored data and time evaluation for the waterfront.
// The returned mesh refers to scene-owned, static generated geometry.
#define WATERFRONT_GULL_PARTS 3
#define WATERFRONT_HARBOR_GULLS 32
#define WATERFRONT_CAR_COUNT 20
#define WATERFRONT_MAX_LAMPS 32
#define WATERFRONT_PLAYER_PARTICLES 640

typedef struct {
    Transform3D transform;
    BoatColor color;
    bool spray;
} WaterfrontPlayerParticle;

typedef struct {
    Transform3D hull, cabin, engine;
    unsigned int skin; // Cosmetic preset, shared across all render passes.
    BoatFlagSurface flag;
    int particle_count;
    WaterfrontPlayerParticle particles[WATERFRONT_PLAYER_PARTICLES];
} WaterfrontPlayerState;

// Other boats in a shared session: ordinary opaque hulls drawn in every pass like the player,
// each with its own skin, flag and a smaller spray budget. Cosmetic only.
#define WATERFRONT_RIVALS 3
#define WATERFRONT_RIVAL_PARTICLES 96

typedef struct {
    Transform3D hull, cabin, engine;
    unsigned int skin;
    BoatFlagSurface flag;
    int particle_count;
    WaterfrontPlayerParticle particles[WATERFRONT_RIVAL_PARTICLES];
} WaterfrontRivalState;

typedef struct {
    int id; // Stable first-headlight ID; the second headlight is id + 1.
    int street;
    BoatVec3 position, forward, right;
    Transform3D body, cabin;
    BoatColor color;
    BoatVec3 lenses[2][2]; // rear/front, then left/right; shared with light selection
    BoatVec3 headlight_direction;
    BoatVec3 pool_position;
} WaterfrontCarState;

typedef struct {
    int id;
    int street;
    BoatVec3 position, pool_direction;
    Transform3D pole;
    BoatVec3 lens;
} WaterfrontLampState;

// A3.5: a weather patch painted into the sky behind all geometry: a cloud column of RADIUS
// metres over CENTRE (renderer X/Z) from BASE up to lumpy tops at most TOP, and rain beneath
// it, both scaled by GROWN (0..1; zero draws nothing). Shared by the CPU sky and the GPU sky
// shader, which must stay in step with waterfront_squall_sky.
typedef struct {
    BoatVec2 centre;
    float radius, base, top, grown;
} WaterfrontSquall;

// Owned snapshot: no simulation state or pointers into mutable actor storage.
// Evaluate once and share it across colour, reflection, shadow, and lighting passes.
typedef struct {
    View3D camera;
    bool player_active;
    bool hide_player; // Keep the water/focus anchor while a caller draws a custom boat.
    bool boating_basin;
    bool map_only; // Baked scenery without the compiled Gothenburg actors and fixtures.
    int scenery_count;
    // Baked window panes (three per window within 430 m) and lantern faces for the archipelago, and
    // the basin's boxes: G3b doubled this from 1,536 so a 60-house village fits with its
    // neighbours.
    struct {
        Transform3D transform;
        BoatColor color;
        bool emissive;
        bool glows; // Becomes emissive when it is dark (boat_cast_glow).
    } scenery[3072];
    WaterfrontClearing clearings[WATERFRONT_CLEARINGS];
    int clearing_count;
    BoatWater player_water; // Shared analytic boating parameters.
    WaterfrontPlayerState player;
    int rival_count;
    WaterfrontRivalState rivals[WATERFRONT_RIVALS];
    float ghost_opacity;
    unsigned int ghost_skin;
    Transform3D ghost_hull, ghost_cabin, ghost_engine;
    BoatFlagSurface ghost_flag;
    BoatVec3 breeze; // The place's wind now, as the boat's flag feels it: BoatFlag.breeze.
    double time; // World seconds; GPU uploads only reduced float phases and bounded clocks.
    // Optional cycle-driven glitter timeline. Set only when a valid BoatViewProps lighting cycle
    // supplied it; zero/false keeps the legacy phase from TIME and the light's glint_speed.
    double glitter_time;
    bool glitter_time_set;
    WaterfrontSquall squall; // Drawn in the sky pass only.
    WaterfrontLighting lighting; // Daytime from evaluation; the caller may choose another.
    Transform3D bridge;
    BoatColor bridge_color;
    WaterfrontCarState cars[WATERFRONT_CAR_COUNT];
    WaterfrontLampState lamps[WATERFRONT_MAX_LAMPS];
    int lamp_count;
    WaterfrontHarborFrame harbor;
    WaterfrontTrafficFrame traffic;
    int gull_count;
    Transform3D gulls[WATERFRONT_HARBOR_GULLS][WATERFRONT_GULL_PARTS];
} WaterfrontSceneFrame;

typedef struct {
    const BoatVec3 *points;
    int point_count;
} WaterfrontStreet;

// Reevaluate scene-owned actors at explicit time/water, preserving the caller's camera/player.
void waterfront_scene_evaluate_actors(double time, BoatWater water, WaterfrontSceneFrame *frame);
// Boat-study flocks: explicit-time social cues, feeding passes, and vessel avoidance.
// Player position/velocity use renderer coordinates; no accumulated simulation state.
void waterfront_boating_gulls(
    double time, BoatVec3 player, BoatVec3 velocity, WaterfrontSceneFrame *frame);
// L4.1: use the accepted traffic definition for avoidance while the compiled flocks remain.
void waterfront_boating_gulls_scene(const BoatSceneDefinition *scene, double time, BoatVec3 player,
    BoatVec3 velocity, WaterfrontSceneFrame *frame);
const Mesh3D *waterfront_gull_mesh(int part);
const Mesh3D *waterfront_player_hull_mesh(void);
const Mesh3D *waterfront_player_cabin_mesh(void);
const Mesh3D *waterfront_player_engine_mesh(void);

// Static scenery and actors at an explicit time; the caller supplies the camera.
void waterfront_scene_evaluate(double time, BoatWater water, WaterfrontSceneFrame *frame);
// The same with the river kit's street cars, lamps and harbour set on GROUND, the land height
// under renderer X/Z, instead of the river's flat 3.5 m ground; NULL keeps that.
void waterfront_scene_evaluate_ground(
    double time, BoatWater water, float (*ground)(float x, float z), WaterfrontSceneFrame *frame);
// L2.2: fill the shared frame from the accepted scene. NULL keeps the compiled marina.
void waterfront_scene_evaluate_scene(
    const BoatSceneDefinition *scene, double time, BoatWater water, WaterfrontSceneFrame *frame);
void waterfront_scene_evaluate_ground_scene(const BoatSceneDefinition *scene, double time,
    BoatWater water, float (*ground)(float x, float z), WaterfrontSceneFrame *frame);
WaterfrontStreet waterfront_scene_street(int index);
BoatVec3 waterfront_scene_street_position(
    WaterfrontStreet street, float distance, BoatVec3 *direction);

// Borrowed full-panorama RGBA8 reference under LIGHTING (scene-owned static storage; never pass
// to boat_image_free). Repainted when another light's sky or the timed reference's wind offset
// differs, invalidating previously returned pixels; the CPU draw path uses its own bounded
// visible-sample cache, and the GPU instead uploads the mask below once.
// U is atan2(direction.x, direction.z) / (2*pi) + 0.5; V is (1-direction.y) / 2.
BoatImage waterfront_sky_image(const WaterfrontLighting *lighting);
BoatImage waterfront_sky_image_at(const WaterfrontLighting *lighting, double time);
// Bounded simulation-time wind offset in deck-height units; independent of lighting hour.
BoatVec2 waterfront_cloud_offset(double time);
void waterfront_sky_draw_at(BoatColor *pixels, int width, int height, View3D camera,
    WaterfrontSquall squall, const WaterfrontLighting *lighting, double time);

// Sky evaluation work for tests and diagnostics. Samples count actual recipe texel evaluations;
// the draw cache evaluates each visible panorama texel once per distinct light/wind offset.
typedef struct {
    unsigned long long reference_samples; // Full-reference texels painted.
    unsigned long long draw_samples; // Visible texels evaluated by the draw cache.
    unsigned long long draw_reused; // Visible texels served from the draw cache.
    unsigned long long draw_calls; // Calls to the sky draw entry points.
    unsigned long long draw_generations; // Distinct skies adopted by the draw cache.
} WaterfrontSkyStats;

WaterfrontSkyStats waterfront_sky_stats(void);
// Borrowed light-independent RGBA8 flags on a repeating 32-unit world plane: R/G footprint,
// B three tonal terraces (85/170/255), point-sampled by CPU and GPU.
// Scene-owned static storage; never repainted or passed to boat_image_free.
BoatImage waterfront_sky_cloud_mask(void);
void waterfront_sky_draw(
    BoatColor *pixels, int width, int height, View3D camera, const WaterfrontLighting *lighting);
// The sky with SQUALL over it, seen from the camera.
void waterfront_sky_draw_squall(BoatColor *pixels, int width, int height, View3D camera,
    WaterfrontSquall squall, const WaterfrontLighting *lighting);
// SKY along the unit RAY from EYE, behind SQUALL's cloud and rain.
BoatColor waterfront_squall_sky(BoatColor sky, BoatVec3 eye, BoatVec3 ray, WaterfrontSquall squall);

#endif

#ifndef PROTEUS_BOAT_VIEW_H
#define PROTEUS_BOAT_VIEW_H

#include "core/boat_view_state.h"
#include "render/boat_presentation.h"
#include "render/boat_water_mesh.h"
#include "render/renderer3d.h"
#include "render/waterfront_corner.h"
#include "render/waterfront_harbor_view.h"
#include "render/waterfront_scene.h"

#define BOAT_DINGHY_DISTANCE 5.85f
#define BOAT_DINGHY_HEIGHT 2.65f
#define BOAT_CAMERA_DINGHY                                                                         \
    ((BoatCamera) { .distance = BOAT_DINGHY_DISTANCE, .height = BOAT_DINGHY_HEIGHT, .close = true })
#define BOAT_CAMERA_DEFAULT ((BoatCamera) { .distance = 20, .height = 14 })

typedef struct {
    float distance; // Horizontal distance behind the boat, 8..48, or from a nearer default.
    float height; // Height above the water, 4..36, or from a lower default.
    bool fixed_fov; // Disable the modest speed lens for a constant 55-degree vertical view.
    bool close; // Short arm and a closer aim, following the boat over crests.
    float lens; // Degrees that the view widens by at full speed. 0 for the 7 that other boats get.
    float lens_speed; // Full speed, in m/s. 0 for the 18 of other boats.
    BoatVec2
        aside; // Simulation metres from the boat to look at instead, while the crew changes boat.
    float unsettled; // 1..0 while CLOSE has just changed: how much of the other view is left.
    bool rear_view; // Stern-mounted, level aft view; independent of chase-camera smoothing.
} BoatCamera;

// A3.5 weather transition: the fraction (0..BOAT_VIEW_OVERCAST) by which a view of WORLD is
// blended toward BOAT_VIEW_STORM_LIGHT as the boat nears a grown weather patch. Both renderers
// apply it over the finished 3D frame; the HUD is drawn after it.
#define BOAT_VIEW_OVERCAST .45f
#define BOAT_VIEW_STORM_LIGHT ((BoatColor) { 46, 56, 66, 255 })
float boat_view_overcast(const BoatViewState *view, const BoatWorld *world);

// Resolve an optional working-harbour lighting cycle carried by VIEW's props. The normalized
// full-day HOUR and analytic glitter clock are written only on success; missing props, a false
// cycle flag, invalid hours/period, or a non-finite clock leave both outputs untouched. The
// helper reads no history or files and is shared by the CPU and GPU scene paths.
bool boat_view_lighting_clock(const BoatViewState *view, float *hour, double *glitter_seconds);
// The sky's cloud and rain for WORLD's weather patch at TIME; none for the race's squall.
WaterfrontSquall boat_view_squall(const BoatWorld *world, double time);

// The scene's camera for BOAT at TIME: the stern view, or the chase camera behind PRESENTATION's
// camera heading, kept under canal bridge decks (GH2), in front of a generated world's land (TW4b)
// and above the local displaced water surface. A function of pose and time alone, so replays and
// seeking give the same view.
View3D boat_view_camera(const Boat *boat, const BoatPresentation *presentation,
    const BoatWorld *world, double time, BoatCamera settings);
// Project a world point with the same camera as the scene. False behind the near plane.
bool boat_view_project(const BoatViewState *view, const BoatPresentation *presentation,
    const BoatWorld *world, BoatCamera settings, BoatVec3 point, int width, int height,
    BoatVec2 *screen);

// Other boats of a shared session, drawn as ordinary opaque hulls in every pass like the
// player. VIEW supplies pose and skin (its time is ignored); PRESENTATION (may be NULL)
// supplies spray, at most WATERFRONT_RIVAL_PARTICLES pieces, and cloth.
typedef struct {
    BoatViewState view;
    const BoatPresentation *presentation;
} BoatRival;

typedef struct {
    unsigned count; // At most WATERFRONT_RIVALS.
    BoatRival boats[WATERFRONT_RIVALS];
} BoatRivals;

// Views draw a VIEW (live session, replay sample or ghost) at its time in WORLD with its
// PRESENTATION (particles, cloth and camera follow). Drawing reads only; a ghost contributes
// its pose and optional cloth.

// One CPU view's map-bound resources: its displaced-water cache and the scenery of the map it
// last drew, both rebound when a draw's world has another map. Zero-initialize; never copy or
// share with another view; release with boat_cpu_view_destroy.
typedef struct {
    BoatWaterMeshCache water_mesh;
    WaterfrontScenery scenery;
    WaterfrontHarborModels harbor;
    float daylight; // Presentation phase, 0 (day, the zero default) .. 1 (dusk).
    float hour; // Full-day hour used when hour_set; never aliases daylight.
    bool hour_set; // Zero-init false keeps the legacy daylight phase.
} BoatCpuView;

// Safe on a zeroed or destroyed view.
void boat_cpu_view_destroy(BoatCpuView *cpu);
// Drop the bound map's scenery, so its world can be released while the view stays.
void boat_cpu_view_release_map(BoatCpuView *cpu);

// FLAG may be NULL or uninitialized; the cloth then starts at rest on the hoist.
void boat_player_pose(
    const BoatViewState *view, const BoatFlag *flag, WaterfrontPlayerState *player);
void boat_scene_frame(const BoatViewState *view, const BoatPresentation *presentation,
    const BoatWorld *world, BoatCamera camera, WaterfrontSceneFrame *frame);
bool boat_draw(Renderer3D *renderer, BoatCpuView *cpu, BoatColor *pixels, int width, int height,
    const BoatViewState *view, const BoatPresentation *presentation, const BoatWorld *world,
    BoatCamera camera_settings);
// Add RIVALS (may be NULL) to a frame built by boat_scene_frame at TIME.
void boat_scene_rivals(
    const BoatRivals *rivals, const BoatWorld *world, double time, WaterfrontSceneFrame *frame);
// The complete scene: the player, RIVALS (may be NULL) and an optional dithered GHOST.
bool boat_draw_scene(Renderer3D *renderer, BoatCpuView *cpu, BoatColor *pixels, int width,
    int height, const BoatViewState *view, const BoatPresentation *presentation,
    const BoatWorld *world, BoatCamera camera, const BoatRivals *rivals, const BoatViewState *ghost,
    const BoatFlag *ghost_flag, float opacity);
bool boat_draw_with_ghost(Renderer3D *renderer, BoatCpuView *cpu, BoatColor *pixels, int width,
    int height, const BoatViewState *view, const BoatPresentation *presentation,
    const BoatWorld *world, BoatCamera camera, const BoatViewState *ghost,
    const BoatFlag *ghost_flag, float opacity);

#endif

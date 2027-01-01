#ifndef WAKE_TITLE_SCENE_H
#define WAKE_TITLE_SCENE_H

// Live 3D HALVFEM backdrop for the title screen (wake_title_view.c).
// Owns the loaded HALVFEM world pack, Saltvika guest-quay dinghy pose, and WakeSdlRenderer.
// Destroy before closing WakeSdlHost so all scenery views are released before
// boat_world_pack_leave.

#include "scenery/boat_world_pack.h"
#include "wake_velocity/wake_title_view.h"
#include "wake_velocity/wake_velocity_sdl.h"

#include <stdbool.h>

typedef struct WakeSdlHost WakeSdlHost;
typedef struct WakeTitleSceneState WakeTitleSceneState;

// Load assets/worlds/lofoten/world.pack and resolve the framed village guest quay (from DATA_DIR's
// HALVFEM favours save when present, falling back to Saltvika). Returns NULL (allowing static
// title art fallback) when the pack cannot be loaded.
WakeTitleSceneState *wake_title_scene_open(WakeSdlHost *host, const char *data_dir);
// Destroys WakeSdlRenderer before leaving the BoatWorldPack, unless wake_title_scene_keep was
// called, in which case both are staged for seamless adoption by the upcoming session.
void wake_title_scene_close(WakeTitleSceneState *state);

// Re-resolve the framed quay and saved time-of-day from DATA_DIR (e.g. after resetting progress).
void wake_title_scene_refresh(WakeTitleSceneState *state, const char *data_dir);

// Between frames: sync WakeSdlRenderer with SCENE's graphics settings and resize offscreen
// targets for TARGET_WIDTH x TARGET_HEIGHT. Writes layout.scene_filtered to OUT_FILTERED.
bool wake_title_scene_prepare(WakeTitleSceneState *state, const WakeTitleScene *scene,
    int target_width, int target_height, bool *out_filtered);

// Inside an active host frame: render the live 3D HALVFEM scene at SCENE->time.
bool wake_title_scene_render(WakeTitleSceneState *state, const WakeTitleScene *scene);

// Copy the last rendered camera pose into OUT. Returns false before any live frame has rendered.
bool wake_title_scene_handoff(const WakeTitleSceneState *state, WakeTitleHandoff *out);

// Mark STATE so wake_title_scene_close stages its live pack and renderer for session handoff.
void wake_title_scene_keep(WakeTitleSceneState *state);
// Take the staged heap-allocated HALVFEM pack (caller owns it). NULL if none is staged.
BoatWorldPack *wake_title_scene_take_pack(void);
// Take the staged warm WakeSdlRenderer if its creation config matches CONFIG (ignoring lighting,
// which the caller updates via wake_sdl_renderer_set_lighting). Always clears the slot (destroying
// the staged renderer if CONFIG does not match). NULL if none was staged or config differed.
WakeSdlRenderer *wake_title_scene_take_renderer(const WakeSdlConfig *config);
// Destroy any staged renderer first (releasing scenery views) and leave/free any staged pack.
void wake_title_scene_discard_handoff(void);

#endif

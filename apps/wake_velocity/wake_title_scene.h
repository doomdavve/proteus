#ifndef WAKE_TITLE_SCENE_H
#define WAKE_TITLE_SCENE_H

// Live 3D HALVFEM backdrop for the title screen (wake_title_view.c).
// Owns the loaded HALVFEM world pack, Saltvika guest-quay dinghy pose, and WakeSdlRenderer.
// Destroy before closing WakeSdlHost so all scenery views are released before
// boat_world_pack_leave.

#include "wake_velocity/wake_title_view.h"

#include <stdbool.h>

typedef struct WakeSdlHost WakeSdlHost;
typedef struct WakeTitleSceneState WakeTitleSceneState;

// Load assets/worlds/lofoten/world.pack and resolve the framed village guest quay (from DATA_DIR's
// HALVFEM favours save when present, falling back to Saltvika). Returns NULL (allowing static
// title art fallback) when the pack cannot be loaded.
WakeTitleSceneState *wake_title_scene_open(WakeSdlHost *host, const char *data_dir);
// Destroys WakeSdlRenderer before leaving the BoatWorldPack.
void wake_title_scene_close(WakeTitleSceneState *state);

// Between frames: sync WakeSdlRenderer with SCENE's graphics settings and resize offscreen
// targets for TARGET_WIDTH x TARGET_HEIGHT. Writes layout.scene_filtered to OUT_FILTERED.
bool wake_title_scene_prepare(WakeTitleSceneState *state, const WakeTitleScene *scene,
    int target_width, int target_height, bool *out_filtered);

// Inside an active host frame: render the live 3D HALVFEM scene at SCENE->time.
bool wake_title_scene_render(WakeTitleSceneState *state, const WakeTitleScene *scene);

// Copy the last rendered camera pose into OUT. Returns false before any live frame has rendered.
bool wake_title_scene_handoff(const WakeTitleSceneState *state, WakeTitleHandoff *out);

#endif

#ifndef PROTEUS_BOAT_CARGO_VIEW_GPU_H
#define PROTEUS_BOAT_CARGO_VIEW_GPU_H

#include "core/geometry3d.h"
#include "raylib.h"
#include "render/waterfront_lighting.h"

#include <stdbool.h>

// GPU upload of a BoatModel-sized Mesh3D per call (flat-shaded, vertex colours, raylib's default
// material), for the harness and the game's cargo props. Zero-initialize; init needs a window.
typedef struct {
    Mesh mesh;
    Material material;
} BoatCargoViewGpu;

bool boat_cargo_view_gpu_init(BoatCargoViewGpu *g);
// Draw M inside BeginMode3D with a fixed key light (LIT) or flat colours (not LIT). This is the
// standalone cargo harness's legacy look and intentionally does not follow the daylight frame, so
// its regression fixtures keep their original shading and truncated colour bytes. Game scenes that
// should share the authored frame light use boat_cargo_view_gpu_draw_lighting instead.
void boat_cargo_view_gpu_draw(BoatCargoViewGpu *g, const Mesh3D *m, bool lit);
// Draw M inside BeginMode3D using LIGHTING's CPU flat-material frame policy: each triangle's unit
// normal is lit by cpu_ambient + cpu_direct * max(0, N.sun_direction), tinted per channel by
// cpu_tint and clamped to the byte range. This gives the workboat, crane and cargo props the same
// authored light as the CPU frame. LIGHTING is borrowed for the call.
void boat_cargo_view_gpu_draw_lighting(
    BoatCargoViewGpu *g, const Mesh3D *m, const WaterfrontLighting *lighting);
void boat_cargo_view_gpu_destroy(BoatCargoViewGpu *g);

#endif

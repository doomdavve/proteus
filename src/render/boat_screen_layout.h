#ifndef PROTEUS_BOAT_SCREEN_LAYOUT_H
#define PROTEUS_BOAT_SCREEN_LAYOUT_H

// Raylib-free resolution modes and integer-scaled scene/overlay layout calculation (RE3.4a).

#include "core/boat_types.h"

#include <stdbool.h>

// How the 3D scene is sized against the logical frame. The HUD, menus and hit targets always use
// the same destination. Low uses the logical frame. The GPU-only 2x and High modes replace
// --gpu-aa, scale the scene and reflection together and use a finer HUD grid.
typedef enum {
    BOAT_RESOLUTION_LOW,
    BOAT_RESOLUTION_2X,
    BOAT_RESOLUTION_HIGH,
    BOAT_RESOLUTIONS
} BoatResolution;

#define BOAT_SCREEN_HIGH_SCALE 4
#define BOAT_SCREEN_MAX_TARGET 2048 // Longest scene target side, inside WebGL2's minimum.
#define BOAT_SCREEN_REFLECTION_WIDTH 160 // Low reflection; high multiplies it.
#define BOAT_SCREEN_REFLECTION_HEIGHT 120

typedef struct BoatScreenMetrics {
    int scale; // Screen pixels per logical pixel, at least 1.
    BoatRect destination; // The logical frame on screen, centred.
    int scene_scale; // Scene pixels per logical pixel.
    int scene_width, scene_height;
    int overlay_scale; // HUD overlay grid multiple (1 for low, 2 for 2x/high).
    int overlay_width, overlay_height;
    int reflection_width, reflection_height;
    // Scene pixels do not land on whole screen pixels (a non-divisible scale): the
    // presentation filters bilinearly instead of with uneven nearest pixels.
    bool scene_filtered;
} BoatScreenMetrics;

bool boat_resolution_parse(const char *text, BoatResolution *resolution);
const char *boat_resolution_name(BoatResolution resolution);
// The window's initial multiple of the logical frame: 3, or the high scale.
int boat_resolution_window_scale(BoatResolution resolution);
// The HUD overlay grid multiple for RESOLUTION: 1 for low (320x200), 2 for 2x/high (640x400).
int boat_resolution_overlay_scale(BoatResolution resolution);
// LOGICAL and SCREEN sizes must be positive.
BoatScreenMetrics boat_screen_metrics(BoatResolution resolution, int logical_width,
    int logical_height, int screen_width, int screen_height);

#endif

#ifndef PROTEUS_BOAT_SCREEN_H
#define PROTEUS_BOAT_SCREEN_H
#include "raylib.h"
#include "render/boat_screen_layout.h"

#include <stdbool.h>

typedef struct {
    int scale; // Screen pixels per logical pixel, at least 1.
    Rectangle destination; // The logical frame on screen, centred.
    int scene_scale; // Scene pixels per logical pixel.
    int scene_width, scene_height;
    int reflection_width, reflection_height;
    // Scene pixels do not land on whole screen pixels (a non-divisible scale): the
    // presentation filters bilinearly instead of with uneven nearest pixels.
    bool scene_filtered;
} BoatScreenLayout;

// LOGICAL and SCREEN sizes must be positive.
BoatScreenLayout boat_screen_layout(BoatResolution resolution, int logical_width,
    int logical_height, int screen_width, int screen_height);

// Each enlarged mode draws the HUD into a transparent logical target between these calls, which
// accumulate premultiplied colour, and then presents it over the scene.
void boat_screen_begin_overlay(void);
void boat_screen_end_overlay(void);
// Draw the GPU SCENE (an OpenGL render target, mirrored as every GPU scene is) and then the
// logical OVERLAY target into LAYOUT's destination, inside BeginDrawing or another target.
void boat_screen_present_overlay(
    const BoatScreenLayout *layout, Texture2D scene, Texture2D overlay);

#endif

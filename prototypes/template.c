// @NAME@: a prototype started from prototypes/template.c. See README.md for its question.
#include "tools/review_sdl_host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LOW_W = 320, LOW_H = 180, SCALE = 4 };

int main(int argc, char **argv)
{
    int frames = -1; // --frames N exits by itself after N frames
    for (int i = 1; i + 1 < argc; i++)
        if (strcmp(argv[i], "--frames") == 0)
            frames = atoi(argv[i + 1]);

    // A canvas of LOW_W x LOW_H; with_scene adds the game's 3D renderer.
    ReviewSdlHost host = { 0 };
    ReviewSdlConfig config = { .title = "@NAME@",
        .width = LOW_W,
        .height = LOW_H,
        .window_width = LOW_W * SCALE,
        .window_height = LOW_H * SCALE,
        .with_ui = true };
    if (!review_sdl_host_init(&host, &config)) {
        fprintf(stderr, "@NAME@: %s\n", host.error);
        return 1; // no display
    }

    HostInput input = { 0 };
    ProteusSdlFrameEvents events;
    int result = 0;
    for (int frame = 0;
        frame != frames && proteus_sdl_shell_poll_events(&host.shell, &input, &events)
        && !host_input_key_pressed(&input, HOST_KEY_ESCAPE);
        frame++) {
        BoatUiCanvas *canvas = review_sdl_host_begin_canvas(&host, (BoatColor) { 12, 24, 40, 255 });
        if (canvas)
            boat_ui_canvas_fill_rect_i(canvas, frame % (LOW_W - 16), LOW_H / 2 - 8, 16, 16,
                (BoatColor) { 240, 200, 80, 255 });
        if (!canvas || !review_sdl_host_end_canvas(&host)) {
            fprintf(stderr, "@NAME@: %s\n", host.error);
            result = 1;
            break;
        }
    }
    review_sdl_host_destroy(&host);
    return result;
}

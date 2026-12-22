// @NAME@: a prototype started from prototypes/template.c. See README.md for its question.
#include "raylib.h"

#include <stdlib.h>
#include <string.h>

enum { LOW_W = 320, LOW_H = 180, SCALE = 4 };

int main(int argc, char **argv)
{
    int frames = -1; // --frames N exits by itself after N frames
    for (int i = 1; i + 1 < argc; i++)
        if (strcmp(argv[i], "--frames") == 0)
            frames = atoi(argv[i + 1]);

    SetTraceLogLevel(LOG_WARNING);
    InitWindow(LOW_W * SCALE, LOW_H * SCALE, "@NAME@");
    if (!IsWindowReady())
        return 1; // no display
    RenderTexture2D target = LoadRenderTexture(LOW_W, LOW_H);
    SetTextureFilter(target.texture, TEXTURE_FILTER_POINT);

    for (int frame = 0; !WindowShouldClose() && frame != frames; frame++) {
        BeginTextureMode(target);
        ClearBackground((Color) { 12, 24, 40, 255 });
        DrawRectangle(frame % (LOW_W - 16), LOW_H / 2 - 8, 16, 16, (Color) { 240, 200, 80, 255 });
        EndTextureMode();

        BeginDrawing();
        ClearBackground(BLACK);
        // The render target is stored upside down, hence the negative source height.
        DrawTexturePro(target.texture, (Rectangle) { 0, 0, LOW_W, -LOW_H },
            (Rectangle) { 0, 0, LOW_W * SCALE, LOW_H * SCALE }, (Vector2) { 0, 0 }, 0, WHITE);
        EndDrawing();
    }
    UnloadRenderTexture(target);
    CloseWindow();
    return 0;
}

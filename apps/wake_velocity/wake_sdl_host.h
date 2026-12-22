#ifndef WAKE_SDL_HOST_H
#define WAKE_SDL_HOST_H
// The game's native window with its SDL_GPU device and 2D drawing. The title and every session
// started from it share one; a session launched directly opens its own, and so does a capture,
// hidden. Draw between begin_frame and end_frame; the scene renderer (wake_velocity_sdl.h) and the
// title's view (wake_title_view.h) add what they need and release it again.

#include "platform/boat_image.h"
#include "platform/sdl_shell.h"
#include "render/boat_ui_canvas.h"
#include "render/gpu_sdl_device.h"
#include "render/gpu_sdl_ui.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct WakeSdlHost {
    ProteusSdlShell shell;
    GpuSdlDevice *device;
    GpuSdlUi *ui;
    BoatUiFonts fonts;
    bool frame_open;
    bool hidden;
} WakeSdlHost;

// A HIDDEN window has a fixed size. NULL with the reason in ERROR when no window or device opens.
WakeSdlHost *wake_sdl_host_open(int width, int height, bool hidden, char *error, size_t error_size);
void wake_sdl_host_close(WakeSdlHost *host);

// Between frames: present in step with the display, or at once.
bool wake_sdl_host_set_vsync(WakeSdlHost *host, bool vsync);

bool wake_sdl_host_begin_frame(WakeSdlHost *host);
// Submit the frame and wait until the next may start. True without an open frame.
bool wake_sdl_host_end_frame(WakeSdlHost *host);
// Submit the frame and write its composite target as a PNG.
bool wake_sdl_host_end_capture(WakeSdlHost *host, const char *png_path);
// Leave a frame that failed or was cut short, so that the next user of the window can start one.
void wake_sdl_host_abandon_frame(WakeSdlHost *host);

#endif

#include "wake_velocity/wake_sdl_host.h"

#include "platform/boat_assets.h"

#include <stdio.h>
#include <stdlib.h>

static void set_error(char *error, size_t size, const char *message)
{
    if (error && size)
        snprintf(error, size, "%s", message && *message ? message : "unknown SDL error");
}

static bool load_fonts(WakeSdlHost *host, char *error, size_t error_size)
{
    char path[4096];
    if (!boat_asset_path(path, sizeof(path), "fonts/m5x7.fnt")
        || !gpu_sdl_ui_load_bmfont(host->ui, path, &host->fonts.ui)
        || !boat_asset_path(path, sizeof(path), "fonts/m3x6.fnt")
        || !gpu_sdl_ui_load_bmfont(host->ui, path, &host->fonts.compact)) {
        set_error(error, error_size, "cannot load the fonts/ assets");
        return false;
    }
    const BoatUiFont *fallback = gpu_sdl_ui_default_fallback_font(host->ui);
    if (fallback)
        host->fonts.fallback = *fallback;
    gpu_sdl_ui_set_fonts(host->ui, &host->fonts);
    return true;
}

WakeSdlHost *wake_sdl_host_open(int width, int height, bool hidden, char *error, size_t error_size)
{
    WakeSdlHost *host = calloc(1, sizeof(*host));
    if (!host) {
        set_error(error, error_size, "out of memory");
        return NULL;
    }
    host->hidden = hidden;
    ProteusSdlWindowConfig window = {
        .title = "Wake Velocity",
        .width = width,
        .height = height,
        .hidden = hidden,
        .resizable = !hidden,
    };
    if (!proteus_sdl_shell_open(&host->shell, &window)) {
        set_error(error, error_size, proteus_sdl_shell_error(&host->shell));
        wake_sdl_host_close(host);
        return NULL;
    }
    // Every scene is rendered mirrored. Its targets get their size from the scene renderer.
    GpuSdlDeviceConfig device = { .present_flip_x = true };
    host->device = gpu_sdl_device_create(&host->shell, &device, error, error_size);
    if (!host->device) {
        wake_sdl_host_close(host);
        return NULL;
    }
    host->ui = gpu_sdl_ui_create(host->device);
    if (!host->ui) {
        set_error(error, error_size, gpu_sdl_device_error(host->device));
        wake_sdl_host_close(host);
        return NULL;
    }
    if (!load_fonts(host, error, error_size)) {
        wake_sdl_host_close(host);
        return NULL;
    }
    return host;
}

void wake_sdl_host_close(WakeSdlHost *host)
{
    if (!host)
        return;
    if (host->ui) {
        gpu_sdl_ui_destroy_font(host->ui, &host->fonts.ui);
        gpu_sdl_ui_destroy_font(host->ui, &host->fonts.compact);
        gpu_sdl_ui_destroy(host->ui);
    }
    gpu_sdl_device_destroy(host->device);
    proteus_sdl_shell_close(&host->shell);
    free(host);
}

bool wake_sdl_host_set_vsync(WakeSdlHost *host, bool vsync)
{
    return gpu_sdl_device_set_vsync(host->device, vsync);
}

bool wake_sdl_host_begin_frame(WakeSdlHost *host)
{
    host->frame_open = gpu_sdl_device_begin_frame(host->device);
    if (!host->frame_open)
        fprintf(stderr, "SDL GPU frame failed: %s\n", gpu_sdl_device_error(host->device));
    return host->frame_open;
}

bool wake_sdl_host_end_frame(WakeSdlHost *host)
{
    if (!host->frame_open)
        return true;
    host->frame_open = false;
    if (!gpu_sdl_device_end_frame(host->device)) {
        fprintf(stderr, "SDL GPU present failed: %s\n", gpu_sdl_device_error(host->device));
        return false;
    }
    if (!proteus_sdl_shell_state(&host->shell)->minimized)
        gpu_sdl_device_wait_swapchain(host->device);
    return true;
}

bool wake_sdl_host_end_capture(WakeSdlHost *host, const char *png_path)
{
    BoatImage image = { 0 };
    host->frame_open = false;
    if (!gpu_sdl_ui_end_frame_readback_composite(host->ui, &image)) {
        fprintf(stderr, "SDL GPU readback failed: %s\n", gpu_sdl_device_error(host->device));
        return false;
    }
    bool ok = boat_image_save_png_file(&image, png_path);
    boat_image_free(&image);
    return ok;
}

void wake_sdl_host_abandon_frame(WakeSdlHost *host)
{
    if (!host->frame_open)
        return;
    // A pass left open would refuse the next one. Submitting is safe with or without a drawable.
    (void)gpu_sdl_ui_end_swapchain(host->ui);
    host->frame_open = false;
    (void)gpu_sdl_device_end_frame(host->device);
}

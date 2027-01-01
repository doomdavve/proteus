#include "wake_velocity/wake_title_view.h"

#include "render/gpu_sdl_mesh.h"
#include "wake_velocity/boat_title.h"
#include "wake_velocity/wake_sdl_host.h"
#include "wake_velocity/wake_title_scene.h"

#include <stdio.h>
#include <stdlib.h>

struct WakeTitleView {
    WakeSdlHost *host;
    GpuSdlTexture *backdrop, *backdrop_high, *wordmark;
    WakeTitleArt art;
    WakeTitleSceneState *live;
    bool last_frame_live;
};

static const BoatColor white = { 255, 255, 255, 255 };

static GpuSdlTexture *upload(WakeSdlHost *host, BoatImage *image, BoatUiTexture *out)
{
    GpuSdlTexture *texture = gpu_sdl_texture_upload_image(host->device, image, false);
    boat_image_free(image);
    if (texture)
        *out = gpu_sdl_ui_wrap_texture(texture);
    return texture;
}

WakeTitleView *wake_title_view_open(WakeSdlHost *host, const char *data_dir)
{
    WakeTitleView *view = calloc(1, sizeof(*view));
    if (!view)
        return NULL;
    view->host = host;
    BoatImage image;
    if (boat_title_load_backdrop_image(&image, false))
        view->backdrop = upload(host, &image, &view->art.backdrop);
    if (boat_title_load_backdrop_image(&image, true))
        view->backdrop_high = upload(host, &image, &view->art.backdrop_high);
    if (boat_title_load_wordmark_image(&image))
        view->wordmark = upload(host, &image, &view->art.wordmark);
    if (!view->backdrop || !view->wordmark) {
        fprintf(stderr, "Cannot load the title screen.\n");
        wake_title_view_close(view);
        return NULL;
    }
    view->live = wake_title_scene_open(host, data_dir);
    return view;
}

void wake_title_view_close(WakeTitleView *view)
{
    if (!view)
        return;
    wake_title_scene_close(view->live);
    gpu_sdl_texture_destroy(view->host->device, view->backdrop);
    gpu_sdl_texture_destroy(view->host->device, view->backdrop_high);
    gpu_sdl_texture_destroy(view->host->device, view->wordmark);
    free(view);
}

void wake_title_view_refresh_scene(WakeTitleView *view, const char *data_dir)
{
    if (view && view->live)
        wake_title_scene_refresh(view->live, data_dir);
}

bool wake_title_view_has_live_backdrop(const WakeTitleView *view)
{
    return view && view->live != NULL;
}

bool wake_title_view_handoff(const WakeTitleView *view, WakeTitleHandoff *out)
{
    if (!out)
        return false;
    *out = (WakeTitleHandoff) { 0 };
    if (!view || !view->live || !view->last_frame_live)
        return false;
    return wake_title_scene_handoff(view->live, out);
}

void wake_title_view_keep_live(WakeTitleView *view)
{
    if (view && view->live)
        wake_title_scene_keep(view->live);
}

static void draw_whole(BoatUiCanvas *canvas, BoatUiTexture texture, BoatRect destination)
{
    bool exact
        = texture.width == (int)destination.width && texture.height == (int)destination.height;
    boat_ui_canvas_draw_texture(canvas, texture,
        (BoatRect) { 0, 0, (float)texture.width, (float)texture.height }, destination, white,
        !exact);
}

// The finished picture in the composite target, WIDTH x HEIGHT.
static bool compose(WakeTitleView *view, const WakeTitleFrame *frame, int width, int height,
    bool use_live, bool scene_filtered, WakeTitleDraw *draw, void *context)
{
    GpuSdlUi *ui = view->host->ui;
    BoatColor clear = boat_ui_theme_palette().shadow;
    if (use_live && !wake_title_scene_render(view->live, &frame->scene))
        return false;
    BoatUiCanvas *canvas = gpu_sdl_ui_begin_overlay(ui, frame->width, frame->height);
    if (!canvas)
        return false;
    draw(canvas, &view->art, context);
    if (!gpu_sdl_ui_end_overlay(ui))
        return false;
    if (use_live) {
        return gpu_sdl_ui_compose_scene_and_overlay(
            ui, width, height, frame->destination, true, scene_filtered, true, clear);
    }
    if (frame->layered) {
        canvas
            = gpu_sdl_ui_begin_composite(ui, width, height, true, clear, GPU_SDL_UI_BLEND_OPAQUE);
        if (!canvas)
            return false;
        draw_whole(canvas,
            boat_ui_texture_valid(view->art.backdrop_high) ? view->art.backdrop_high
                                                           : view->art.backdrop,
            frame->destination);
        if (!gpu_sdl_ui_end_composite(ui))
            return false;
    }
    canvas = gpu_sdl_ui_begin_composite(ui, width, height, !frame->layered, clear,
        frame->layered ? GPU_SDL_UI_BLEND_PREMUL_COMPOSITE : GPU_SDL_UI_BLEND_OPAQUE);
    if (!canvas)
        return false;
    // The menu keeps its own pixels, so text stays crisp when the backdrop is scaled.
    BoatUiTexture menu = gpu_sdl_ui_overlay_texture(ui);
    boat_ui_canvas_draw_texture(canvas, menu,
        (BoatRect) { 0, 0, (float)menu.width, (float)menu.height }, frame->destination, white,
        false);
    return gpu_sdl_ui_end_composite(ui);
}

bool wake_title_view_draw(
    WakeTitleView *view, const WakeTitleFrame *frame, WakeTitleDraw *draw, void *context)
{
    WakeSdlHost *host = view->host;
    const ProteusSdlWindowState *window = proteus_sdl_shell_state(&host->shell);
    if (window->minimized)
        return true;
    bool scene_filtered = false;
    bool use_live = view->live && frame->scene.active && frame->layered
        && wake_title_scene_prepare(
            view->live, &frame->scene, window->pixel_width, window->pixel_height, &scene_filtered);
    view->last_frame_live = use_live;
    if (!wake_sdl_host_begin_frame(host))
        return false;
    if (!compose(view, frame, window->pixel_width, window->pixel_height, use_live, scene_filtered,
            draw, context)) {
        fprintf(stderr, "Cannot draw the title: %s\n", gpu_sdl_device_error(host->device));
        wake_sdl_host_abandon_frame(host);
        return false;
    }
    int width, height;
    BoatUiCanvas *canvas = gpu_sdl_ui_begin_swapchain(
        host->ui, true, boat_ui_theme_palette().shadow, &width, &height);
    if (!canvas)
        return true; // No drawable this time; the frame still ends.
    draw_whole(canvas, gpu_sdl_ui_composite_texture(host->ui),
        (BoatRect) { 0, 0, (float)width, (float)height });
    return gpu_sdl_ui_end_swapchain(host->ui);
}

bool wake_title_view_capture(WakeTitleView *view, const WakeTitleFrame *frame, WakeTitleDraw *draw,
    void *context, const char *path)
{
    WakeSdlHost *host = view->host;
    bool scene_filtered = false;
    bool use_live = view->live && frame->scene.active && frame->layered
        && wake_title_scene_prepare(
            view->live, &frame->scene, frame->target_width, frame->target_height, &scene_filtered);
    if (!wake_sdl_host_begin_frame(host))
        return false;
    if (!compose(view, frame, frame->target_width, frame->target_height, use_live, scene_filtered,
            draw, context)) {
        fprintf(stderr, "Cannot draw the title: %s\n", gpu_sdl_device_error(host->device));
        wake_sdl_host_abandon_frame(host);
        return false;
    }
    return wake_sdl_host_end_capture(host, path);
}

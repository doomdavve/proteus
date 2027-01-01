#ifndef WAKE_TITLE_VIEW_H
#define WAKE_TITLE_VIEW_H
// The title screen's artwork on the game's window (wake_sdl_host.h), and the way its frames get
// there or into a capture. boat_title.c draws the menu itself on the canvas it is given.

#include "render/boat_screen_layout.h"
#include "render/boat_ui_canvas.h"
#include "wake_velocity/boat_title.h"

#include <stdbool.h>

typedef struct WakeSdlHost WakeSdlHost;
typedef struct WakeTitleView WakeTitleView;

typedef struct {
    BoatUiTexture backdrop;
    BoatUiTexture backdrop_high; // Invalid without that asset.
    BoatUiTexture wordmark;
} WakeTitleArt;

typedef struct {
    BoatResolution resolution;
    bool smooth_edges;
    bool classic_water;
    int nordic[5];
    unsigned lighting;
    double time;
    bool active;
} WakeTitleScene;

typedef struct {
    int width, height; // The menu's canvas.
    BoatRect destination; // The canvas in target pixels: the window's, or the capture's.
    int target_width, target_height; // Of a capture; a window has its own size.
    // The canvas is transparent, above the full-size backdrop at DESTINATION. Otherwise it holds
    // the whole picture.
    bool layered;
    WakeTitleScene scene;
} WakeTitleFrame;

typedef void WakeTitleDraw(BoatUiCanvas *canvas, const WakeTitleArt *art, void *context);

// NULL, with a message on stderr, when an asset is missing. HOST must outlive the view.
// DATA_DIR may be NULL (deterministic Saltvika framing, e.g. in screenshot captures).
WakeTitleView *wake_title_view_open(WakeSdlHost *host, const char *data_dir);
void wake_title_view_close(WakeTitleView *view);
// Re-resolve the live HALVFEM backdrop pose and lighting from DATA_DIR (e.g. after resetting
// HALVFEM progress).
void wake_title_view_refresh_scene(WakeTitleView *view, const char *data_dir);
bool wake_title_view_has_live_backdrop(const WakeTitleView *view);
// Copy the last rendered live HALVFEM camera pose into OUT, returning false if none was active.
bool wake_title_view_handoff(const WakeTitleView *view, WakeTitleHandoff *out);
// Keep the live HALVFEM world pack and warm renderer alive across wake_title_view_close so the
// upcoming session can adopt them without reloading or re-uploading scenery.
void wake_title_view_keep_live(WakeTitleView *view);
// Draw a frame on the window, for wake_window_present to show. Nothing is drawn while it is
// minimised.
bool wake_title_view_draw(
    WakeTitleView *view, const WakeTitleFrame *frame, WakeTitleDraw *draw, void *context);
bool wake_title_view_capture(WakeTitleView *view, const WakeTitleFrame *frame, WakeTitleDraw *draw,
    void *context, const char *path);

#endif

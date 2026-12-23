#ifndef WAKE_TITLE_VIEW_H
#define WAKE_TITLE_VIEW_H
// The title screen's artwork on the game's window (wake_sdl_host.h), and the way its frames get
// there or into a capture. boat_title.c draws the menu itself on the canvas it is given.

#include "render/boat_ui_canvas.h"

#include <stdbool.h>

typedef struct WakeSdlHost WakeSdlHost;
typedef struct WakeTitleView WakeTitleView;

typedef struct {
    BoatUiTexture backdrop;
    BoatUiTexture backdrop_high; // Invalid without that asset.
    BoatUiTexture wordmark;
} WakeTitleArt;

typedef struct {
    int width, height; // The menu's canvas.
    BoatRect destination; // The canvas in target pixels: the window's, or the capture's.
    int target_width, target_height; // Of a capture; a window has its own size.
    // The canvas is transparent, above the full-size backdrop at DESTINATION. Otherwise it holds
    // the whole picture.
    bool layered;
} WakeTitleFrame;

typedef void WakeTitleDraw(BoatUiCanvas *canvas, const WakeTitleArt *art, void *context);

// NULL, with a message on stderr, when an asset is missing. HOST must outlive the view.
WakeTitleView *wake_title_view_open(WakeSdlHost *host);
void wake_title_view_close(WakeTitleView *view);
// Draw a frame on the window, for wake_window_present to show. Nothing is drawn while it is
// minimised.
bool wake_title_view_draw(
    WakeTitleView *view, const WakeTitleFrame *frame, WakeTitleDraw *draw, void *context);
bool wake_title_view_capture(WakeTitleView *view, const WakeTitleFrame *frame, WakeTitleDraw *draw,
    void *context, const char *path);

#endif

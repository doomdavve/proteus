#ifndef PROTEUS_BOAT_HUD_LAYOUT_H
#define PROTEUS_BOAT_HUD_LAYOUT_H

#include "core/boat_types.h"

#include <stdbool.h>

// Where everything on the picture goes, decided once a frame before any of it is drawn. Each window
// has one home. It leaves it only for one that has the right of way, and then it moves straight
// down or up its own side, folds to its small form, or is not shown. Nothing here draws.

// In the order of their right of way.
typedef enum {
    BOAT_HUD_CASE, // The instruments.
    BOAT_HUD_CAPTIONS, // The radio's strip on the case, kept free also while it is silent.
    BOAT_HUD_TALK, // While somebody talks, only the instruments stay.
    BOAT_HUD_MIRROR,
    BOAT_HUD_NOTICE, // One line that matters now. It lies on top, so nothing moves for it.
    BOAT_HUD_MAP, // Small or large, on the right.
    BOAT_HUD_SIGN, // Somebody to visit.
    BOAT_HUD_MENU, // How to take the mouse.
    BOAT_HUD_NOTES, // The notebook, on the left.
    BOAT_HUD_TIME,
    BOAT_HUD_REVIEW,
    BOAT_HUD_WINDOWS
} BoatHudWindow;

enum { BOAT_HUD_RESERVED = 16, BOAT_HUD_CASE_WIDTH = 166, BOAT_HUD_CASE_HEIGHT = 46 };

typedef struct {
    int width, height, foot;
    bool hidden;
    struct {
        BoatRect at; // No width when it is not shown.
        int width, height, small_width, small_height;
        bool fold, folded;
    } windows[BOAT_HUD_WINDOWS];
    BoatRect reserved[BOAT_HUD_RESERVED];
    unsigned reserved_count;
} BoatHudLayout;

// A picture of WIDTH x HEIGHT with the instruments' lower edge at FOOT. HIDDEN leaves only the talk
// and the notice.
void boat_hud_layout_begin(BoatHudLayout *layout, int width, int height, int foot, bool hidden);
// Something that is drawn elsewhere, such as a touch button: every window but the talk avoids it.
void boat_hud_layout_reserve(BoatHudLayout *layout, BoatRect taken);
void boat_hud_layout_want(BoatHudLayout *layout, BoatHudWindow window, int width, int height);
// The small form, for when there is no room or when the player folded it (NOW).
void boat_hud_layout_fold(
    BoatHudLayout *layout, BoatHudWindow window, int width, int height, bool now);
void boat_hud_layout_solve(BoatHudLayout *layout);
// False when it is not shown. AT may be NULL.
bool boat_hud_layout_at(const BoatHudLayout *layout, BoatHudWindow window, BoatRect *at);

#endif

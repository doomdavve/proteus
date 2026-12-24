#ifndef WAKE_VELOCITY_MENU_H
#define WAKE_VELOCITY_MENU_H
#include "render/boat_ui_canvas.h"
#include "wake_velocity/wake_velocity_input.h"

#include <stdbool.h>

// The in-game P/Escape menu. It is drawn in the scene's 320x200 coordinates (placed over the
// integer-scaled destination) and never changes a session itself: the study acts on
// the returned choice. Solo play pauses while it is open; rooms keep running.
typedef enum {
    BOAT_MENU_NONE,
    BOAT_MENU_RESUME,
    BOAT_MENU_STEERING, // Toggle mouse / keyboard steering.
    BOAT_MENU_CONTROLS, // Open the keyboard guide over the menu.
    BOAT_MENU_FULLSCREEN, // Toggle borderless fullscreen.
    BOAT_MENU_RESET, // Explicit reset/restart/request, using the session's existing action.
    BOAT_MENU_RETURN, // Optional row: return the crate to its source pad (the working harbour).
    BOAT_MENU_LEAVE,
} BoatMenuChoice;

typedef struct {
    bool open;
    int selected;
    double time;
    bool can_leave; // Show the LEAVE row.
    const char *reset_label; // RESET BOAT, RESTART RUN or REQUEST RESET.
    const char *return_label; // NULL: no such row; otherwise the working harbour's RETURN CRATE.
    const char *reset_hint; // NULL keeps the HOLD BACKSPACE hint; otherwise this text while the
                            // reset row is selected.
    const char *leave_label; // QUIT, BACK TO TITLE, LEAVE ROOM or CLOSE ROOM.
    int row_height; // In menu pixels, for fingers, without the rows they do not need; 0: normal.
    const char *room_hint; // Replaces the networked hint (a hosted room), if set.
} BoatMenu;

// Where the caller draws the menu: window pixels = (X, Y) + ZOOM * menu coordinates.
typedef struct {
    float x, y, zoom;
} BoatMenuPlacement;

void boat_menu_open(BoatMenu *menu);
// Keyboard and pointer input for one frame; P/Escape stay with the caller.
BoatMenuChoice boat_menu_update(
    BoatMenu *menu, const BoatAppInput *input, BoatMenuPlacement placement, float dt);
void boat_menu_draw_canvas(BoatUiCanvas *canvas, const BoatMenu *menu, bool mouse_steering,
    bool networked, bool fullscreen);
#endif

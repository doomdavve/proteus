#include "render/boat_hud_layout.h"

#include <math.h>
#include <stddef.h>

#define BIT(window) (1u << (window))
enum { CAPTIONS_HEIGHT = 14, APART = 2 };

typedef enum { LEFT, MIDDLE, RIGHT } Side;

static const struct {
    Side side;
    bool low; // Measured from the lower edge, and moves up instead of down.
    int edge; // How far from that edge.
    unsigned over; // May lie over these.
    bool asked; // The player opened it: it goes home when there is no room at all.
} homes[BOAT_HUD_WINDOWS] = {
    [BOAT_HUD_TALK] = { MIDDLE, false, 8, BIT(BOAT_HUD_CASE) | BIT(BOAT_HUD_CAPTIONS), true },
    [BOAT_HUD_MIRROR] = { MIDDLE, false, 1, 0, true },
    [BOAT_HUD_NOTICE] = { LEFT, false, 17, 0, true },
    [BOAT_HUD_MAP] = { RIGHT, false, 4, BIT(BOAT_HUD_CAPTIONS) | BIT(BOAT_HUD_NOTICE), true },
    [BOAT_HUD_SIGN] = { LEFT, true, 3, BIT(BOAT_HUD_NOTICE), false },
    [BOAT_HUD_MENU] = { LEFT, false, 4, 0, false },
    [BOAT_HUD_NOTES] = { LEFT, false, 32, 0, false },
    [BOAT_HUD_TIME] = { LEFT, true, 4, BIT(BOAT_HUD_NOTICE), false },
    [BOAT_HUD_REVIEW] = { LEFT, true, 4, BIT(BOAT_HUD_NOTICE), false },
};

void boat_hud_layout_begin(BoatHudLayout *layout, int width, int height, int foot, bool hidden)
{
    *layout = (BoatHudLayout) { .width = width, .height = height, .foot = foot, .hidden = hidden };
}

void boat_hud_layout_reserve(BoatHudLayout *layout, BoatRect taken)
{
    if (taken.width > 0 && taken.height > 0 && layout->reserved_count < BOAT_HUD_RESERVED)
        layout->reserved[layout->reserved_count++] = taken;
}

void boat_hud_layout_want(BoatHudLayout *layout, BoatHudWindow window, int width, int height)
{
    layout->windows[window].width = width;
    layout->windows[window].height = height;
}

void boat_hud_layout_fold(
    BoatHudLayout *layout, BoatHudWindow window, int width, int height, bool now)
{
    layout->windows[window].small_width = width;
    layout->windows[window].small_height = height;
    layout->windows[window].fold = now;
}

static BoatRect home(const BoatHudLayout *layout, BoatHudWindow window, int width, int height)
{
    int x = 4;
    if (homes[window].side == RIGHT)
        x = layout->width - width - 4;
    if (homes[window].side == MIDDLE || width + 8 > layout->width)
        x = (int)floorf((float)(layout->width - width) / 2);
    int y = homes[window].low ? layout->height - homes[window].edge - height : homes[window].edge;
    if (!homes[window].low && y + height > layout->height)
        y = layout->height - height;
    return (BoatRect) { (float)x, (float)y, (float)width, (float)height };
}

static bool meet(BoatRect a, BoatRect b)
{
    return b.width > 0 && a.x < b.x + b.width + APART && b.x < a.x + a.width + APART
        && a.y < b.y + b.height + APART && b.y < a.y + a.height + APART;
}

// Each step passes something for good, so this ends.
static bool settle(const BoatHudLayout *layout, BoatHudWindow window, BoatRect *at)
{
    for (;;) {
        const BoatRect *in_the_way = NULL;
        for (unsigned i = 0; i < layout->reserved_count && !in_the_way; ++i)
            if (meet(*at, layout->reserved[i]))
                in_the_way = &layout->reserved[i];
        for (int i = 0; i < (int)window && !in_the_way; ++i)
            if (!(homes[window].over & BIT(i)) && meet(*at, layout->windows[i].at))
                in_the_way = &layout->windows[i].at;
        if (!in_the_way)
            return at->y >= 0 && at->y + at->height <= (float)layout->height;
        at->y = homes[window].low ? floorf(in_the_way->y) - APART - at->height
                                  : ceilf(in_the_way->y + in_the_way->height) + APART;
        if (at->y < 0 || at->y + at->height > (float)layout->height)
            return false;
    }
}

void boat_hud_layout_solve(BoatHudLayout *layout)
{
    const bool talk = layout->windows[BOAT_HUD_TALK].width > 0;
    if (!layout->hidden) {
        const float left = (float)((layout->width - BOAT_HUD_CASE_WIDTH) / 2);
        const float top = (float)(layout->foot - BOAT_HUD_CASE_HEIGHT);
        layout->windows[BOAT_HUD_CASE].at
            = (BoatRect) { left, top, BOAT_HUD_CASE_WIDTH, BOAT_HUD_CASE_HEIGHT };
        layout->windows[BOAT_HUD_CAPTIONS].at
            = (BoatRect) { 0, top - CAPTIONS_HEIGHT, (float)layout->width, CAPTIONS_HEIGHT };
    }
    for (int i = BOAT_HUD_TALK; i < BOAT_HUD_WINDOWS; ++i) {
        const BoatHudWindow window = (BoatHudWindow)i;
        if (layout->windows[i].width <= 0 || (talk && window != BOAT_HUD_TALK)
            || (layout->hidden && window != BOAT_HUD_TALK && window != BOAT_HUD_NOTICE))
            continue;
        BoatRect at = home(layout, window, layout->windows[i].width, layout->windows[i].height);
        bool shown
            = window == BOAT_HUD_TALK || (!layout->windows[i].fold && settle(layout, window, &at));
        if (!shown && layout->windows[i].small_width > 0) {
            at = home(
                layout, window, layout->windows[i].small_width, layout->windows[i].small_height);
            shown = layout->windows[i].folded = settle(layout, window, &at);
        }
        if (!shown && homes[i].asked) {
            at = home(layout, window, layout->windows[i].width, layout->windows[i].height);
            shown = true;
        }
        if (shown)
            layout->windows[i].at = at;
    }
}

bool boat_hud_layout_at(const BoatHudLayout *layout, BoatHudWindow window, BoatRect *at)
{
    if (at)
        *at = layout->windows[window].at;
    return layout->windows[window].at.width > 0;
}

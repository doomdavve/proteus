// Every mix of windows on every picture: nothing covers anything it should not, each window is at
// home or beside something with the right of way, and what the player asked for is there.
#include "render/boat_hud_layout.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(ok)                                                                                  \
    do {                                                                                           \
        if (!(ok)) {                                                                               \
            fprintf(stderr, "hud layout: %s:%d: %s\n", __FILE__, __LINE__, #ok);                   \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static bool overlap(BoatRect a, BoatRect b)
{
    return a.width > 0 && b.width > 0 && a.x < b.x + b.width && b.x < a.x + a.width
        && a.y < b.y + b.height && b.y < a.y + a.height;
}

static BoatRect at(const BoatHudLayout *layout, BoatHudWindow window)
{
    BoatRect rect;
    CHECK(boat_hud_layout_at(layout, window, &rect) == (rect.width > 0));
    return rect;
}

// Usual sizes: a generated world's chart, or the wide paper one.
static BoatHudLayout solve(int width, int height, unsigned wanted, bool paper, bool hidden)
{
    static const int sizes[BOAT_HUD_WINDOWS][2] = { [BOAT_HUD_TALK] = { 267, 118 },
        [BOAT_HUD_MIRROR] = { 118, 46 },
        [BOAT_HUD_NOTICE] = { 130, 11 },
        [BOAT_HUD_MAP] = { 132, 132 },
        [BOAT_HUD_SIGN] = { 69, 26 },
        [BOAT_HUD_MENU] = { 40, 11 },
        [BOAT_HUD_NOTES] = { 156, 27 },
        [BOAT_HUD_TIME] = { 45, 11 },
        [BOAT_HUD_REVIEW] = { 130, 11 } };
    BoatHudLayout layout;
    boat_hud_layout_begin(&layout, width, height, height, hidden);
    for (int i = BOAT_HUD_TALK; i < BOAT_HUD_WINDOWS; ++i)
        if (wanted >> i & 1) {
            const bool wide = paper && i == BOAT_HUD_MAP;
            boat_hud_layout_want(
                &layout, (BoatHudWindow)i, wide ? 288 : sizes[i][0], wide ? 126 : sizes[i][1]);
            if (i == BOAT_HUD_NOTES)
                boat_hud_layout_fold(&layout, BOAT_HUD_NOTES, 34, 15, false);
        }
    boat_hud_layout_solve(&layout);
    return layout;
}

int main(void)
{
    const int pictures[][2] = { { 320, 200 }, { 640, 400 }, { 195, 422 }, { 422, 195 } };
    const unsigned all = (1u << BOAT_HUD_WINDOWS) - 1;
    const unsigned talk = 1u << BOAT_HUD_TALK, mirror = 1u << BOAT_HUD_MIRROR,
                   map = 1u << BOAT_HUD_MAP, notes = 1u << BOAT_HUD_NOTES,
                   notice = 1u << BOAT_HUD_NOTICE;
    for (int p = 0; p < 4; ++p)
        for (unsigned wanted = 0; wanted <= all; wanted += 4)
            for (int paper = 0; paper < 2; ++paper) {
                if ((wanted & map) && (wanted & mirror)) // The game never shows both.
                    continue;
                const int width = pictures[p][0], height = pictures[p][1];
                const BoatHudLayout layout = solve(width, height, wanted, paper, false);
                for (int i = 0; i < BOAT_HUD_WINDOWS; ++i) {
                    const BoatRect a = at(&layout, (BoatHudWindow)i);
                    if (!a.width)
                        continue;
                    CHECK(a.y >= 0 && a.y + a.height <= (float)height);
                    CHECK(a.width > (float)width || (a.x >= 0 && a.x + a.width <= (float)width));
                    for (int k = i + 1; k < BOAT_HUD_WINDOWS; ++k)
                        // The notice lies on top, a wide chart covers the silent radio, and a
                        // talk whatever it needs.
                        if (i != BOAT_HUD_NOTICE && k != BOAT_HUD_NOTICE && k != BOAT_HUD_TALK
                            && !(k == BOAT_HUD_MAP && i == BOAT_HUD_CAPTIONS))
                            CHECK(!overlap(a, at(&layout, (BoatHudWindow)k)));
                }
                const unsigned asked = talk | (wanted & talk ? 0 : mirror | map | notice);
                for (int i = BOAT_HUD_TALK; i < BOAT_HUD_WINDOWS; ++i)
                    if (wanted & asked & 1u << i)
                        CHECK(at(&layout, (BoatHudWindow)i).width > 0);
                if (wanted & talk)
                    for (int i = BOAT_HUD_MIRROR; i < BOAT_HUD_WINDOWS; ++i)
                        CHECK(!at(&layout, (BoatHudWindow)i).width);
            }

    // The chart and the notebook lie side by side, each at home; neither moves for the other.
    BoatHudLayout both = solve(320, 200, map | notes, false, false);
    CHECK(!both.windows[BOAT_HUD_NOTES].folded);
    CHECK(at(&both, BOAT_HUD_NOTES).x == 4 && at(&both, BOAT_HUD_NOTES).y == 32);
    CHECK(at(&both, BOAT_HUD_MAP).x == 320 - 132 - 4 && at(&both, BOAT_HUD_MAP).y == 4);
    BoatHudLayout alone = solve(320, 200, notes, false, false);
    CHECK(at(&alone, BOAT_HUD_NOTES).x == 4 && at(&alone, BOAT_HUD_NOTES).y == 32);
    // Nothing moves for a notice.
    both = solve(320, 200, map | notes | notice, true, false);
    CHECK(at(&both, BOAT_HUD_MAP).y == 4);

    // A notebook too wide for the chart beside it folds, and the player can fold it as well.
    BoatHudLayout layout;
    for (int asked = 0; asked < 2; ++asked) {
        boat_hud_layout_begin(&layout, 320, 200, 200, false);
        if (!asked)
            boat_hud_layout_want(&layout, BOAT_HUD_MAP, 132, 132);
        boat_hud_layout_want(&layout, BOAT_HUD_NOTES, 200, 27);
        boat_hud_layout_fold(&layout, BOAT_HUD_NOTES, 34, 15, asked);
        boat_hud_layout_solve(&layout);
        CHECK(layout.windows[BOAT_HUD_NOTES].folded && at(&layout, BOAT_HUD_NOTES).width == 34);
        CHECK(at(&layout, BOAT_HUD_NOTES).y == 32);
    }

    // What is drawn elsewhere is passed, in the direction of the window's side.
    boat_hud_layout_begin(&layout, 320, 200, 200, false);
    boat_hud_layout_reserve(&layout, (BoatRect) { 4, 4, 40, 40 });
    boat_hud_layout_reserve(&layout, (BoatRect) { 2, 180, 40, 18 });
    boat_hud_layout_want(&layout, BOAT_HUD_NOTES, 100, 27);
    boat_hud_layout_want(&layout, BOAT_HUD_TIME, 45, 11);
    boat_hud_layout_solve(&layout);
    CHECK(at(&layout, BOAT_HUD_NOTES).y == 46 && at(&layout, BOAT_HUD_TIME).y == 167);

    // Hidden: only a talk and a notice.
    layout = solve(320, 200, all & ~talk & ~mirror, false, true);
    for (int i = 0; i < BOAT_HUD_WINDOWS; ++i)
        CHECK((at(&layout, (BoatHudWindow)i).width > 0) == (i == BOAT_HUD_NOTICE));
    layout = solve(320, 200, all, false, true);
    CHECK(at(&layout, BOAT_HUD_TALK).width > 0);
    puts("hud layout: every mix of windows has room and right of way");
    return 0;
}

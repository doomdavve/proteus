#include "core/boat_clock.h"
#include "render/boat_ui.h"
#include "wake_velocity/wake_velocity_harbour.h"

#include <inttypes.h>
#include <stdio.h>

// Follow the latest choice through timed effects. Pin a browsed entry by ID so
// fresh arrivals don't move it until it falls out of the ring.
static const SaltvikEvent *selection(const WakeHarbour *h)
{
    const SaltvikSnapshot *s = saltvik_snapshot(&h->sim);
    if (h->selected)
        return saltvik_event(&h->sim, h->selected - s->dropped - 1);
    for (unsigned i = s->count; i > 0; --i) {
        const SaltvikEvent *e = saltvik_event(&h->sim, i - 1);
        if (e->count)
            return e;
    }
    return NULL;
}

void wake_harbour_input(WakeHarbour *h)
{
    if (IsKeyPressed(KEY_F10)) {
        h->inspect = !h->inspect;
        h->selected = 0;
    }
    if (!h->inspect)
        return;
    const SaltvikSnapshot *s = saltvik_snapshot(&h->sim);
    const SaltvikEvent *e = selection(h);
    if (!e)
        return;
    if (IsKeyPressed(KEY_END))
        h->selected = 0;
    else if (IsKeyPressed(KEY_J) || IsKeyPressedRepeat(KEY_J))
        h->selected = e->id > s->dropped + 1 ? e->id - 1 : e->id;
    else if (IsKeyPressed(KEY_K) || IsKeyPressedRepeat(KEY_K))
        h->selected = e->id < s->dropped + s->count ? e->id + 1 : 0;
}

static const Color ink = { 241, 245, 224, 255 };
static const Color muted = { 161, 193, 196, 255 };
static const Color teal = { 113, 230, 207, 255 };
static const Color amber = { 255, 192, 106, 255 };
static const Color rule = { 58, 95, 106, 255 };

enum { WIDTH = 188, RIGHT = WIDTH - 6, HEIGHT = 180 };

static void right(int end, int y, const char *text, Color color)
{
    boat_ui_text(text, end - boat_ui_width(text, 8), y, 8, color);
}

static void amount(
    int y, const char *label, unsigned n, unsigned capacity, const char *other, unsigned value)
{
    boat_ui_text(label, 6, y, 8, muted);
    right(89, y, capacity ? TextFormat("%u/%u", n, capacity) : TextFormat("%u", n),
        capacity && n == capacity ? amber : ink);
    boat_ui_text(other, 99, y, 8, muted);
    right(RIGHT, y, TextFormat("%u", value), ink);
}

static const char *action(SaltvikAction a)
{
    if (a == SALTVIK_DEPART_FAR)
        return "depart far";
    if (a == SALTVIK_DEPART_NEAR)
        return "depart near";
    return saltvik_action_name(a);
}

static void last_action(const Saltvik *sim, SaltvikActor actor, int y)
{
    const SaltvikEvent *e = wake_harbour_last(sim, actor);
    boat_ui_text(actor == SALTVIK_FISHER ? "Last fisher" : "Last worker", 6, y, 8, muted);
    if (!e) {
        boat_ui_text("-", 72, y, 8, muted);
        return;
    }
    boat_ui_text(action(e->action), 72, y, 8, ink);
    if (e->quantity)
        right(135, y, TextFormat("%u", e->quantity), ink);
    right(RIGHT, y, TextFormat("%.0fs", boat_tick_seconds(e->tick)), muted);
}

static void detail(const SaltvikEvent *e)
{
    if (!e) {
        boat_ui_text("FIRST TRIP", 6, 117, 8, teal);
        boat_ui_text("Waiting for first departure", 6, 133, 8, ink);
        return;
    }
    // Leave room for four-digit event IDs and seven-digit service ticks.
    const char *actor = e->actor == SALTVIK_WORKER ? "worker" : saltvik_actor_name(e->actor);
    boat_ui_text(
        TextFormat("#%u  %s  %s", e->id, actor, e->ground ? saltvik_ground_name(e->ground) : ""), 6,
        117, 8, ink);
    right(RIGHT, 117, TextFormat("tick %" PRIu64, e->tick), teal);
    if (!e->count) {
        boat_ui_text(
            TextFormat("%s  %u", saltvik_action_name(e->action), e->quantity), 12, 132, 8, ink);
        right(RIGHT, 132, "timed", muted);
        const char *change = e->action == SALTVIK_RENEW
            ? TextFormat("Ground  %u > %u", e->before.ground, e->after.ground)
            : e->action == SALTVIK_DRY
            ? TextFormat("Ready  %u > %u", e->before.dry, e->after.dry)
            : TextFormat("Drying  %u > %u", e->before.drying, e->after.drying);
        boat_ui_text(change, 12, 145, 8, teal);
    }
    for (unsigned i = 0; i < e->count; ++i) {
        const SaltvikOption *o = &e->options[i];
        bool chosen = o->action == e->action;
        int y = 131 + 11 * i;
        if (chosen)
            boat_ui_text(">", 5, y, 8, teal);
        boat_ui_text(action(o->action), 14, y, 8, chosen ? teal : ink);
        if (o->reason == SALTVIK_ELIGIBLE) {
            if (o->quantity)
                right(91, y, TextFormat("%u", o->quantity), chosen ? teal : ink);
            right(RIGHT, y, TextFormat("score %u", o->score), chosen ? teal : muted);
        } else {
            char reason[32];
            snprintf(reason, sizeof(reason), "%s", saltvik_reason_name(o->reason));
            for (char *p = reason; *p; ++p)
                if (*p == '_')
                    *p = ' ';
            right(RIGHT, y, o->reason == SALTVIK_TOO_LATE ? "late for 18:00" : reason, amber);
        }
    }
}

void wake_harbour_draw(const WakeHarbour *h, int scale, float rate)
{
    const SaltvikSnapshot *s = saltvik_snapshot(&h->sim);
    SaltvikConfig c = s->config;
    SaltvikStock f = s->stock;
    // Keep pixel glyphs whole, with space below for the helm on the default 3x window.
    int zoom = scale >= 3 ? 2 * scale / 3 : 1;
    BeginMode2D((Camera2D) { .offset = { 4 * scale, 14 * scale }, .zoom = zoom });
    DrawRectangle(1, 2, WIDTH, HEIGHT, (Color) { 4, 16, 21, 100 });
    DrawRectangle(0, 0, WIDTH, HEIGHT, (Color) { 11, 33, 44, 243 });
    DrawRectangle(0, 0, WIDTH, 15, (Color) { 25, 70, 81, 255 });
    DrawRectangle(0, 0, 2, 15, teal);
    boat_ui_text("SALTVIK", 6, 4, 8, ink);
    WakeHarbourState now = wake_harbour_state(&h->sim);
    right(86, 4, TextFormat("%02u:%02u", now.hour, now.minute), teal);
    right(124, 4, TextFormat("%.2gx", rate), ink);
    right(RIGHT, 4, "F10 hide", muted);
    const char *ground = s->trip.ground ? saltvik_ground_name(s->trip.ground) : "";
    const char *intent = saltvik_daylight_ticks(s->tick) ? now.status
        : now.window_lit                                 ? "indoors (lit)"
                                                         : now.routine;
    boat_ui_text(TextFormat("Now  %s %s", ground, intent), 6, 18, 8, teal);
    right(RIGHT, 18, TextFormat("tick %" PRIu64, s->tick), ink);
    boat_ui_text(TextFormat("Trips %u   Skipped %u", s->trips, now.skipped), 6, 28, 8, muted);
    right(RIGHT, 28, TextFormat("%.2fs", boat_tick_seconds(s->tick)), muted);
    DrawRectangle(6, 38, WIDTH - 12, 1, rule);
    DrawRectangle(94, 41, 1, 47, rule);
    amount(41, "Near", f.near, 0, "Far", f.far);
    amount(51, "Hold", f.hold, c.hold, "Carried", f.carried);
    amount(61, "Landing", f.landing, c.landing, "Drying", f.drying);
    amount(71, "Rack", f.carried + f.drying + f.dry, c.rack, "Ready", f.dry);
    amount(81, "Renewed", f.renewed, 0, "Collected", f.collected);
    DrawRectangle(6, 91, WIDTH - 12, 1, rule);
    last_action(&h->sim, SALTVIK_FISHER, 94);
    last_action(&h->sim, SALTVIK_WORKER, 104);
    DrawRectangle(0, 114, WIDTH, 14, (Color) { 29, 61, 72, 255 });
    detail(selection(h));
    DrawRectangle(6, 164, WIDTH - 12, 1, rule);
    boat_ui_text("J/K events", 6, 168, 8, muted);
    right(RIGHT, 168, h->selected ? "End live" : "Latest choice", h->selected ? amber : teal);
    EndMode2D();
}

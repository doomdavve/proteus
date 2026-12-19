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

enum { WIDTH = 166, RIGHT = WIDTH - 6, HEIGHT = 180 };

static void right(int end, int y, const char *text, Color color)
{
    boat_ui_text(text, end - boat_ui_width(text, 8), y, 8, color);
}

static void amount(
    int y, const char *label, unsigned n, unsigned capacity, const char *other, unsigned value)
{
    boat_ui_text(label, 6, y, 8, muted);
    right(79, y, capacity ? TextFormat("%u/%u", n, capacity) : TextFormat("%u", n),
        capacity && n == capacity ? amber : ink);
    boat_ui_text(other, 89, y, 8, muted);
    right(RIGHT, y, TextFormat("%u", value), ink);
}

static void last_action(const Saltvik *sim, SaltvikActor actor, int y)
{
    boat_ui_text(saltvik_actor_name(actor), 6, y, 8, teal);
    for (unsigned i = saltvik_snapshot(sim)->count; i > 0; --i) {
        const SaltvikEvent *e = saltvik_event(sim, i - 1);
        if (e->actor == actor) {
            boat_ui_text(saltvik_action_name(e->action), 66, y, 8, ink);
            if (e->quantity)
                right(115, y, TextFormat("%u", e->quantity), ink);
            right(RIGHT, y, TextFormat("%.0fs", boat_tick_seconds(e->tick)), muted);
            return;
        }
    }
    boat_ui_text("no recent event", 66, y, 8, muted);
}

static void detail(const SaltvikEvent *e)
{
    if (!e) {
        boat_ui_text("FIRST TRIP", 6, 117, 8, teal);
        boat_ui_text("Waiting for first haul", 6, 133, 8, ink);
        return;
    }
    // Leave room for four-digit event IDs and seven-digit service ticks.
    const char *actor = e->actor == SALTVIK_WORKER ? "worker" : saltvik_actor_name(e->actor);
    boat_ui_text(TextFormat("#%u  %s", e->id, actor), 6, 117, 8, ink);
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
        boat_ui_text(saltvik_action_name(o->action), 14, y, 8, chosen ? teal : ink);
        if (o->reason == SALTVIK_ELIGIBLE) {
            if (o->quantity)
                right(73, y, TextFormat("%u", o->quantity), chosen ? teal : ink);
            right(RIGHT, y, TextFormat("score %u", o->score), chosen ? teal : muted);
        } else {
            char reason[32];
            snprintf(reason, sizeof(reason), "%s", saltvik_reason_name(o->reason));
            for (char *p = reason; *p; ++p)
                if (*p == '_')
                    *p = ' ';
            right(RIGHT, y, reason, amber);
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
    right(105, 4, TextFormat("%.2gx", rate), teal);
    right(RIGHT, 4, "F10 hide", muted);
    boat_ui_text(TextFormat("%.2fs", boat_tick_seconds(s->tick)), 6, 19, 8, ink);
    right(RIGHT, 19, TextFormat("tick %" PRIu64, s->tick), teal);
    DrawRectangle(6, 30, WIDTH - 12, 1, rule);
    DrawRectangle(84, 35, 1, 48, rule);
    amount(34, "Ground", f.ground, c.ground, "Carried", f.carried);
    amount(45, "Hold", f.hold, c.hold, "Drying", f.drying);
    amount(56, "Landing", f.landing, c.landing, "Ready", f.dry);
    amount(67, "Rack", f.carried + f.drying + f.dry, c.rack, "Collected", f.collected);
    amount(78, "Renewed", f.renewed, 0, "Trips", s->trips);
    DrawRectangle(6, 89, WIDTH - 12, 1, rule);
    last_action(&h->sim, SALTVIK_FISHER, 93);
    last_action(&h->sim, SALTVIK_WORKER, 104);
    DrawRectangle(0, 114, WIDTH, 14, (Color) { 29, 61, 72, 255 });
    detail(selection(h));
    DrawRectangle(6, 164, WIDTH - 12, 1, rule);
    boat_ui_text("J/K events", 6, 168, 8, muted);
    right(RIGHT, 168, h->selected ? "End live" : "Latest choice", h->selected ? amber : teal);
    EndMode2D();
}

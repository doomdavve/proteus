#include "core/boat_clock.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_ui_canvas_rl.h"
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

static const BoatColor ink = { 241, 245, 224, 255 };
static const BoatColor muted = { 161, 193, 196, 255 };
static const BoatColor teal = { 113, 230, 207, 255 };
static const BoatColor amber = { 255, 192, 106, 255 };
static const BoatColor rule = { 58, 95, 106, 255 };

enum { WIDTH = 188, RIGHT = WIDTH - 6, HEIGHT = 180 };

typedef struct {
    BoatUiCanvas *canvas;
    int ox, oy, zoom;
} HarbourDraw;

static void h_rect(const HarbourDraw *d, int x, int y, int w, int h, BoatColor color)
{
    boat_ui_canvas_fill_rect_i(
        d->canvas, d->ox + x * d->zoom, d->oy + y * d->zoom, w * d->zoom, h * d->zoom, color);
}

static void h_text(const HarbourDraw *d, const char *text, int x, int y, BoatColor color)
{
    int size = 8 * d->zoom;
    boat_ui_canvas_text(d->canvas, text, d->ox + x * d->zoom, d->oy + y * d->zoom, size, color);
}

static void right(const HarbourDraw *d, int end, int y, const char *text, BoatColor color)
{
    int size = 8 * d->zoom;
    int w = boat_ui_canvas_text_width(d->canvas, text, size);
    boat_ui_canvas_text(
        d->canvas, text, d->ox + end * d->zoom - w, d->oy + y * d->zoom, size, color);
}

static void amount(const HarbourDraw *d, int y, const char *label, unsigned n, unsigned capacity,
    const char *other, unsigned value)
{
    char buf[32];
    h_text(d, label, 6, y, muted);
    if (capacity)
        snprintf(buf, sizeof(buf), "%u/%u", n, capacity);
    else
        snprintf(buf, sizeof(buf), "%u", n);
    right(d, 89, y, buf, capacity && n == capacity ? amber : ink);
    h_text(d, other, 99, y, muted);
    snprintf(buf, sizeof(buf), "%u", value);
    right(d, RIGHT, y, buf, ink);
}

static const char *action(SaltvikAction a)
{
    if (a == SALTVIK_DEPART_FAR)
        return "depart far";
    if (a == SALTVIK_DEPART_NEAR)
        return "depart near";
    return saltvik_action_name(a);
}

static void last_action(const HarbourDraw *d, const Saltvik *sim, SaltvikActor actor, int y)
{
    char buf[32];
    const SaltvikEvent *e = wake_harbour_last(sim, actor);
    h_text(d, actor == SALTVIK_FISHER ? "Last fisher" : "Last worker", 6, y, muted);
    if (!e) {
        h_text(d, "-", 72, y, muted);
        return;
    }
    h_text(d, action(e->action), 72, y, ink);
    if (e->quantity) {
        snprintf(buf, sizeof(buf), "%u", e->quantity);
        right(d, 135, y, buf, ink);
    }
    snprintf(buf, sizeof(buf), "%.0fs", boat_tick_seconds(e->tick));
    right(d, RIGHT, y, buf, muted);
}

static void detail(const HarbourDraw *d, const SaltvikEvent *e)
{
    char buf[96];
    if (!e) {
        h_text(d, "FIRST TRIP", 6, 117, teal);
        h_text(d, "Waiting for first departure", 6, 133, ink);
        return;
    }
    // Leave room for four-digit event IDs and seven-digit service ticks.
    const char *actor = e->actor == SALTVIK_WORKER ? "worker" : saltvik_actor_name(e->actor);
    snprintf(buf, sizeof(buf), "#%u  %s  %s", e->id, actor,
        e->ground ? saltvik_ground_name(e->ground) : "");
    h_text(d, buf, 6, 117, ink);
    snprintf(buf, sizeof(buf), "tick %" PRIu64, e->tick);
    right(d, RIGHT, 117, buf, teal);
    if (!e->count) {
        snprintf(buf, sizeof(buf), "%s  %u", saltvik_action_name(e->action), e->quantity);
        h_text(d, buf, 12, 132, ink);
        right(d, RIGHT, 132, "timed", muted);
        if (e->action == SALTVIK_RENEW)
            snprintf(buf, sizeof(buf), "Ground  %u > %u", e->before.ground, e->after.ground);
        else if (e->action == SALTVIK_DRY)
            snprintf(buf, sizeof(buf), "Ready  %u > %u", e->before.dry, e->after.dry);
        else
            snprintf(buf, sizeof(buf), "Drying  %u > %u", e->before.drying, e->after.drying);
        h_text(d, buf, 12, 145, teal);
    }
    for (unsigned i = 0; i < e->count; ++i) {
        const SaltvikOption *o = &e->options[i];
        bool chosen = o->action == e->action;
        int y = 131 + 11 * (int)i;
        if (chosen)
            h_text(d, ">", 5, y, teal);
        h_text(d, action(o->action), 14, y, chosen ? teal : ink);
        if (o->reason == SALTVIK_ELIGIBLE) {
            if (o->quantity) {
                snprintf(buf, sizeof(buf), "%u", o->quantity);
                right(d, 91, y, buf, chosen ? teal : ink);
            }
            snprintf(buf, sizeof(buf), "score %u", o->score);
            right(d, RIGHT, y, buf, chosen ? teal : muted);
        } else {
            char reason[32];
            snprintf(reason, sizeof(reason), "%s", saltvik_reason_name(o->reason));
            for (char *p = reason; *p; ++p)
                if (*p == '_')
                    *p = ' ';
            right(d, RIGHT, y, o->reason == SALTVIK_TOO_LATE ? "late for 18:00" : reason, amber);
        }
    }
}

void wake_harbour_draw_canvas(BoatUiCanvas *canvas, const WakeHarbour *h, int scale, float rate)
{
    if (!canvas || !h)
        return;
    const SaltvikSnapshot *s = saltvik_snapshot(&h->sim);
    SaltvikConfig c = s->config;
    SaltvikStock f = s->stock;
    // Keep pixel glyphs whole, with space below for the helm on the default 3x window.
    int zoom = scale >= 3 ? 2 * scale / 3 : 1;
    HarbourDraw d = { .canvas = canvas, .ox = 4 * scale, .oy = 14 * scale, .zoom = zoom };
    char buf[96];
    h_rect(&d, 1, 2, WIDTH, HEIGHT, (BoatColor) { 4, 16, 21, 100 });
    h_rect(&d, 0, 0, WIDTH, HEIGHT, (BoatColor) { 11, 33, 44, 243 });
    h_rect(&d, 0, 0, WIDTH, 15, (BoatColor) { 25, 70, 81, 255 });
    h_rect(&d, 0, 0, 2, 15, teal);
    h_text(&d, "SALTVIK", 6, 4, ink);
    WakeHarbourState now = wake_harbour_state(&h->sim);
    snprintf(buf, sizeof(buf), "%02u:%02u", now.hour, now.minute);
    right(&d, 86, 4, buf, teal);
    snprintf(buf, sizeof(buf), "%.2gx", rate);
    right(&d, 124, 4, buf, ink);
    right(&d, RIGHT, 4, "F10 hide", muted);
    const char *ground = s->trip.ground ? saltvik_ground_name(s->trip.ground) : "";
    const char *intent = saltvik_daylight_ticks(s->tick) ? now.status
        : now.window_lit                                 ? "indoors (lit)"
                                                         : now.routine;
    snprintf(buf, sizeof(buf), "Now  %s %s", ground, intent);
    h_text(&d, buf, 6, 18, teal);
    snprintf(buf, sizeof(buf), "tick %" PRIu64, s->tick);
    right(&d, RIGHT, 18, buf, ink);
    snprintf(buf, sizeof(buf), "Trips %u   Skipped %u", s->trips, now.skipped);
    h_text(&d, buf, 6, 28, muted);
    snprintf(buf, sizeof(buf), "%.2fs", boat_tick_seconds(s->tick));
    right(&d, RIGHT, 28, buf, muted);
    h_rect(&d, 6, 38, WIDTH - 12, 1, rule);
    h_rect(&d, 94, 41, 1, 47, rule);
    amount(&d, 41, "Near", f.near, 0, "Far", f.far);
    amount(&d, 51, "Hold", f.hold, c.hold, "Carried", f.carried);
    amount(&d, 61, "Landing", f.landing, c.landing, "Drying", f.drying);
    amount(&d, 71, "Rack", f.carried + f.drying + f.dry, c.rack, "Ready", f.dry);
    amount(&d, 81, "Renewed", f.renewed, 0, "Collected", f.collected);
    h_rect(&d, 6, 91, WIDTH - 12, 1, rule);
    last_action(&d, &h->sim, SALTVIK_FISHER, 94);
    last_action(&d, &h->sim, SALTVIK_WORKER, 104);
    h_rect(&d, 0, 114, WIDTH, 14, (BoatColor) { 29, 61, 72, 255 });
    detail(&d, selection(h));
    h_rect(&d, 6, 164, WIDTH - 12, 1, rule);
    h_text(&d, "J/K events", 6, 168, muted);
    right(&d, RIGHT, 168, h->selected ? "End live" : "Latest choice", h->selected ? amber : teal);
}

void wake_harbour_draw(const WakeHarbour *h, int scale, float rate)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(GetScreenWidth(), GetScreenHeight());
    wake_harbour_draw_canvas(&canvas, h, scale, rate);
}

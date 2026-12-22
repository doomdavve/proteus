#include "wake_velocity/wake_velocity_net.h"
#include "raylib.h"
#include "raymath.h"
#include "render/boat_hud.h"
#include "render/boat_raylib_types.h"
#include "render/boat_skin.h"
#include "render/boat_ui_canvas.h"
#include "render/boat_ui_canvas_rl.h"
#include <ctype.h>
#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

static const char *phase_text(BoatNetClientPhase phase)
{
    static const char *names[]
        = { "connecting", "handshake", "loading world", "playing", "rejected", "closed" };
    return names[phase];
}

// Keep the reason for the title screen as well as the console.
static void fail(WakeRoom *net, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(net->failure, sizeof(net->failure), format, arguments);
    va_end(arguments);
    fprintf(stderr, "%s\n", net->failure);
}

static void attach(WakeRoom *net, BoatSession *session)
{
    // The session draws the predicted water; its objects pointer borrows that pool.
    session->world = boat_fleet_world(boat_net_client_view(&net->client));
}

bool wake_room_connect(WakeRoom *net, const char *endpoint, const char *name, const char *token,
    const BoatWorldResources *worlds, BoatSession *session)
{
    char error[160];
    *net = (WakeRoom) { 0 };
    BoatNetTransport transport;
#if defined(__EMSCRIPTEN__)
    if (!boat_net_web_connect(endpoint, error, sizeof(error))) {
        fail(net, "Cannot connect: %s", error);
        return false;
    }
    transport = boat_net_web_transport();
#else
    char host[256];
    uint16_t port;
    if (!boat_net_parse_endpoint(endpoint, host, sizeof(host), &port)) {
        fail(net, "The address needs HOST:PORT, for example 127.0.0.1:%d", BOAT_NET_PORT);
        return false;
    }
    if (!boat_net_enet_startup()) {
        fail(net, "Cannot initialize networking.");
        return false;
    }
    net->enet = boat_net_enet_connect(host, port, error, sizeof(error));
    if (!net->enet) {
        fail(net, "Cannot connect: %s", error);
        boat_net_enet_cleanup();
        return false;
    }
    transport = boat_net_enet_transport(net->enet);
#endif
    net->transport_open = true;
    BoatNetClientConfig config = { .name = name,
        .token = token,
        .build = "wake_velocity M4",
        .predict = true,
        .defer_ready = true, // The window, GPU and audio device open after this returns.
        .resources = worlds };
    boat_net_client_init(&net->client, transport, &config, boat_net_clock());
    fprintf(stdout, "Connecting to %s...\n", endpoint);
    fflush(stdout);
    while (net->client.phase < BOAT_NET_CLIENT_PLAYING) {
        if (!boat_net_client_service(&net->client, boat_net_clock(), (BoatInput) { 0 }, true)) {
            if (net->client.phase == BOAT_NET_CLIENT_REJECTED
                && net->client.reject.reason == BOAT_NET_REJECT_CONTENT) {
                fail(net,
                    "Game data mismatch. Server: protocol %u, physics %u, hash %016" PRIx64
                    "; client: protocol %d, physics %d, hash %016" PRIx64,
                    (unsigned)net->client.reject.version,
                    (unsigned)net->client.reject.physics_revision,
                    net->client.reject.content_digest, BOAT_NET_VERSION, BOAT_PHYSICS_REVISION,
                    boat_net_content_digest());
            } else if (net->client.phase == BOAT_NET_CLIENT_REJECTED)
                fail(net, "Rejected by %s: %s (server protocol %u, revision %u; this build %d, %d)",
                    endpoint, boat_net_client_failure(&net->client),
                    (unsigned)net->client.reject.version,
                    (unsigned)net->client.reject.physics_revision, BOAT_NET_VERSION,
                    BOAT_PHYSICS_REVISION);
            else
                fail(net, "Cannot join %s: %s", endpoint, boat_net_client_failure(&net->client));
#if defined(__EMSCRIPTEN__)
            if (boat_net_web_failure()[0])
                fail(net, "%s", boat_net_web_failure());
#endif
            wake_room_close(net);
            return false;
        }
#if defined(__EMSCRIPTEN__)
        emscripten_sleep(10); // Let signaling and DataChannel events run during the handshake.
#else
        boat_net_enet_flush(net->enet);
        boat_net_enet_wait(net->enet, .01);
#endif
    }
    fprintf(stdout, "Joined as slot %u at tick %llu (%s, %s water).\n", net->client.slot + 1,
        (unsigned long long)net->client.fleet.state.tick,
        boat_location(net->client.accept.location)->name,
        net->client.accept.waves ? "wave" : "calm");
    net->presented_tick = boat_net_client_view(&net->client)->state.tick;
    net->correction = net->client.prediction.correction;
    attach(net, session);
    boat_reset_location(&session->boat, session->world.definition);
    boat_presentation_reset(&session->presentation);
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
        boat_presentation_reset(&net->presentations[i]);
    return true;
}

bool wake_room_ready(WakeRoom *net)
{
    if (!boat_net_client_ready(&net->client)) {
        fail(net, "Cannot finish joining after initialization.");
        return false;
    }
    return true;
}

// Fold the newest correction into the visual offsets, then decay them (about 95% in 120 ms).
static void blend_corrections(WakeRoom *net, float dt)
{
    const BoatPrediction *p = &net->client.prediction;
    if (p->correction != net->correction) {
        net->correction = p->correction;
        for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i) {
            BoatPredictionError *o = &net->offset[i];
            const BoatPredictionError *e = &p->error[i];
            *o = e->snap
                ? (BoatPredictionError) { 0 }
                : (BoatPredictionError) { boat_vec2_from_rl(Vector2Add(boat_vec2_to_rl(o->position),
                                              boat_vec2_to_rl(e->position))),
                      o->heading + e->heading, o->height + e->height, o->pitch + e->pitch,
                      o->roll + e->roll, false };
            if (Vector2Length(boat_vec2_to_rl(o->position)) > BOAT_PREDICTION_SNAP_DISTANCE)
                *o = (BoatPredictionError) { 0 };
        }
    }
    float keep = expf(-dt / .04f);
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i) {
        BoatPredictionError *o = &net->offset[i];
        *o = (BoatPredictionError) { boat_vec2_from_rl(
                                         Vector2Scale(boat_vec2_to_rl(o->position), keep)),
            o->heading * keep, o->height * keep, o->pitch * keep, o->roll * keep, false };
    }
}

static Boat shown(const WakeRoom *net, unsigned slot)
{
    Boat boat = boat_net_client_view(&net->client)->state.slots[slot].boat;
    const BoatPredictionError *o = &net->offset[slot];
    boat.position = boat_vec2_from_rl(
        Vector2Add(boat_vec2_to_rl(boat.position), boat_vec2_to_rl(o->position)));
    boat.heading += o->heading;
    boat.height += o->height;
    boat.pitch += o->pitch;
    boat.roll += o->roll;
    return boat;
}

bool wake_room_frame(WakeRoom *net, BoatSession *session, BoatInput input, float thrust_target,
    float steering_target, bool active, bool reset)
{
    BoatNetClient *c = &net->client;
    double now = boat_net_clock();
    if (!active || reset)
        net->weapons_blocked = true;
    if (!IsKeyDown(KEY_SPACE) && !IsKeyDown(KEY_E) && !IsKeyDown(KEY_Q) && active)
        net->weapons_blocked = false;
    if (active && !net->weapons_blocked && c->accept.mode == BOAT_NET_MODE_DEATHMATCH) {
        input.gun = IsKeyDown(KEY_SPACE);
        if (IsKeyPressed(KEY_E)) {
            if (++net->grenade_request == 0)
                ++net->grenade_request;
        }
        input.grenade = net->grenade_request;
        if (IsKeyPressed(KEY_Q) && ++net->torpedo_request == 0)
            ++net->torpedo_request;
        input.torpedo = net->torpedo_request;
    }
    // Held boats (grid, countdown, parked) cannot reset; do not ask.
    const BoatFleetSlot *held = boat_net_client_own(c);
    if (reset && !(held && held->held))
        boat_net_client_request_reset(c);
    if (!boat_net_client_service_targets(c, now, input, !active, thrust_target, steering_target)) {
        fail(net, "Disconnected: %s.", boat_net_client_failure(c));
        return false;
    }
#if !defined(__EMSCRIPTEN__)
    boat_net_enet_flush(net->enet);
#endif
    attach(net, session);
    blend_corrections(net, fminf(GetFrameTime(), .1f));
    const BoatFleet *view = boat_net_client_view(c);
    const BoatFleetSlot *own = &view->state.slots[c->slot];
    net->own_visible = own->active;
    if (own->active && own->boat.motion_state == BOAT_CAPSIZED && own->life != net->capsized_life) {
        net->capsized_life = own->life;
        net->capsized_tick = c->fleet.state.tick;
    }
    if (own->active) {
        if (own->life != net->own_life) {
            net->own_life = own->life;
            net->weapons_blocked = true;
            net->grenade_request = 0;
            net->torpedo_request = 0;
            net->respawned_at = now;
            boat_presentation_reset(&session->presentation);
        }
        session->boat = shown(net, c->slot);
        const BoatCombatPlayer *p = &view->state.combat.players[c->slot];
        if (view->state.combat.enabled && p->health <= 0 && p->defeated)
            session->boat.height
                -= fminf(4, (float)(view->state.tick - p->defeated) * BOAT_STEP * 1.5f);
    }
    // Every remote's proximity mode follows the physical predicted hulls.
    double server_tick = boat_net_client_server_tick(c, now);
    float dt = fminf(GetFrameTime(), .1f);
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i) {
        const BoatFleetSlot *slot = &view->state.slots[i];
        net->visible[i] = i != c->slot && slot->active;
        if (!net->visible[i])
            continue;
        float weight = own->active ? boat_remote_proximity_update(&net->proximity[i], &own->boat,
                                         &slot->boat, slot->life, now, dt)
                                   : 0;
        Boat proxy = shown(net, i), past;
        uint32_t life = slot->life;
        BoatRemoteSample sample = boat_remote_history_pose(
            &c->remotes, i, server_tick - BOAT_REMOTE_DELAY_TICKS, &past, &life);
        ++net->samples[sample];
        ++net->frames;
        net->near_frames += weight > 0;
        // A pose of another life than the proxy's is never blended with it.
        if (sample == BOAT_REMOTE_NONE || life != slot->life)
            past = proxy, life = slot->life;
        if (life != net->lives[i]) {
            net->lives[i] = life;
            boat_presentation_reset(&net->presentations[i]);
        }
        net->shown[i] = boat_remote_blend(&past, &proxy, weight);
        const BoatCombatPlayer *p = &view->state.combat.players[i];
        if (view->state.combat.enabled && p->health <= 0 && p->defeated)
            net->shown[i].height
                -= fminf(4, (float)(view->state.tick - p->defeated) * BOAT_STEP * 1.5f);
    }
    uint64_t tick = view->state.tick;
    boat_session_set_tick(session, tick);
    BoatWorld world = session->world;
    for (unsigned steps = 0; net->presented_tick < tick && steps < 12; ++steps) {
        ++net->presented_tick;
        double time = boat_tick_seconds(net->presented_tick);
        if (net->own_visible)
            boat_presentation_step(&session->presentation, &session->boat, &world, time);
        for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
            if (net->visible[i])
                boat_presentation_step(&net->presentations[i], &net->shown[i], &world, time);
    }
    net->presented_tick = tick;
    return true;
}

unsigned wake_room_skin(unsigned slot) { return slot % BOAT_SKIN_COUNTRIES; }

void wake_room_rivals(const WakeRoom *net, double time, BoatRivals *rivals)
{
    rivals->count = 0;
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS && rivals->count < WATERFRONT_RIVALS; ++i) {
        if (!net->visible[i])
            continue;
        BoatRival *r = &rivals->boats[rivals->count++];
        *r = (BoatRival) { .view = { .boat = net->shown[i], .time = time },
            .presentation = &net->presentations[i] };
        r->view.skin = wake_room_skin(i);
    }
}

// The newest feed entry reporting the own boat's capsize on LIFE, or NULL.
static const BoatNetFeedEntry *own_capsize(const BoatNetClient *c, uint32_t life)
{
    for (uint64_t n = c->feed_count; n > 0 && c->feed_count - n < BOAT_NET_MATCH_FEED; --n) {
        const BoatNetFeedEntry *e = &c->feed[(n - 1) % BOAT_NET_MATCH_FEED];
        if (e->event.kind == BOAT_MATCH_CAPSIZE && e->event.victim == c->slot
            && e->event.victim_life == life)
            return e;
    }
    return NULL;
}

// "CAPSIZED BY NAME / RESPAWN 2": the authority respawns a capsized boat by itself; a reset request
// skips the rest of the wait after skip_ticks.
static const char *capsize_notice(const WakeRoom *net, const Boat *boat, uint32_t life)
{
    static char text[96];
    const BoatNetClient *c = &net->client;
    if (boat->motion_state != BOAT_CAPSIZED)
        return NULL;
    const BoatNetFeedEntry *e = own_capsize(c, life);
    uint64_t since = e ? e->tick : net->capsized_tick;
    double left = ((double)since + c->match.respawn_ticks
                      - boat_net_client_server_tick(c, boat_net_clock()))
        / BOAT_TICK_HZ;
    double waited = boat_net_client_server_tick(c, boat_net_clock()) - (double)since;
    char who[48] = "CAPSIZED";
    if (e && e->event.attacker != BOAT_MATCH_NOBODY)
        snprintf(who, sizeof(who), "%s BY %s",
            e->event.reason == BOAT_MATCH_DEFEAT_HULL ? "DESTROYED" : "CAPSIZED", e->attacker);
    else if (e)
        snprintf(who, sizeof(who), "CAPSIZED / -1");
    snprintf(text, sizeof(text), "%s / RESPAWN %.0f%s", who, ceil(fmax(0, left)),
        waited >= c->match.skip_ticks ? " / HOLD BACKSPACE" : "");
    return text;
}

// "CAPSIZED / RECOVERY 2 / HOLD BACKSPACE" while a race recovers the own boat by itself.
static const char *race_capsize_notice(const WakeRoom *net, const Boat *boat)
{
    static char text[64];
    const BoatNetClient *c = &net->client;
    if (boat->motion_state != BOAT_CAPSIZED)
        return NULL;
    double waited = boat_net_client_server_tick(c, boat_net_clock()) - (double)net->capsized_tick;
    double left = ((double)c->race.recovery_ticks - waited) / BOAT_TICK_HZ;
    snprintf(text, sizeof(text), "CAPSIZED / RECOVERY %.0f%s", ceil(fmax(0, left)),
        waited >= c->race.skip_ticks ? " / HOLD BACKSPACE" : "");
    return text;
}

const char *wake_room_notice(const WakeRoom *net)
{
    static char text[80];
    double seconds;
    BoatNetResetState reset = boat_net_client_reset_state(&net->client, boat_net_clock(), &seconds);
    if (!net->own_visible && wake_room_race(net) && net->client.race.phase != BOAT_RACE_WAITING)
        return "RACE IN PROGRESS / YOU JOIN THE NEXT GRID";
    if (!net->own_visible)
        return "WAITING FOR A SAFE SPAWN";
    if (wake_room_race(net)) {
        const BoatFleetSlot *own
            = &boat_net_client_view(&net->client)->state.slots[net->client.slot];
        const char *capsized = race_capsize_notice(net, &own->boat);
        if (capsized)
            return capsized;
    }
    if (wake_room_deathmatch(net)) {
        const BoatFleetSlot *own
            = &boat_net_client_view(&net->client)->state.slots[net->client.slot];
        const char *capsized = capsize_notice(net, &own->boat, own->life);
        if (capsized)
            return capsized;
    }
    if (reset == BOAT_NET_RESET_NONE)
        return NULL;
    // A clear spot is normally found within a tick or two; say so only when it is not.
    if (reset == BOAT_NET_RESET_SENT || seconds < .5)
        return "RESETTING";
    snprintf(text, sizeof(text), "RESETTING / WAITING FOR A CLEAR SPOT %.0f s", seconds);
    return text;
}

float wake_room_fade(const WakeRoom *net)
{
    double age = boat_net_clock() - net->respawned_at;
    return net->respawned_at > 0 && age < .35 ? (float)(1 - age / .35) : 0;
}

const char *wake_room_status(const WakeRoom *net)
{
    static char text[160];
    const BoatNetClient *c = &net->client;
    unsigned players = 0;
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
        players += c->roster.slots[i].state != BOAT_NET_ROSTER_EMPTY;
    snprintf(text, sizeof(text), "NET SLOT %u / %u PLAYERS / RTT %.0f ms / %s%s%s%s%s", c->slot + 1,
        players, c->rtt * 1000, phase_text(c->phase), boat_net_client_room(c) ? " / " : "",
        boat_net_client_room(c) ? boat_net_client_room(c)->name : "",
        boat_net_client_stale(c, boat_net_clock()) ? " / STALE" : "",
        c->wake_consistent ? "" : " / WAKES REPAIRING");
    return text;
}

static void upper_copy(char *out, size_t cap, const char *src)
{
    size_t i = 0;
    for (; src && src[i] && i + 1 < cap; ++i)
        out[i] = (char)toupper((unsigned char)src[i]);
    out[i] = '\0';
}

static const BoatColor net_white = { 245, 245, 245, 255 };
static const BoatColor net_lightgray = { 200, 200, 200, 255 };
static const BoatColor net_gray = { 130, 130, 130, 255 };
static const BoatColor net_orange = { 255, 161, 0, 255 };
static const BoatColor net_yellow = { 253, 249, 0, 255 };
static const BoatColor net_back_45 = { 0, 0, 0, 115 };
static const BoatColor net_back_70 = { 0, 0, 0, 179 };

int wake_room_draw_roster_canvas(BoatUiCanvas *canvas, const WakeRoom *net, int right, int top)
{
    if (!canvas || !net)
        return top;
    const BoatNetClient *c = &net->client;
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i) {
        if (c->roster.slots[i].state == BOAT_NET_ROSTER_EMPTY)
            continue;
        char skin_up[32];
        upper_copy(skin_up, sizeof(skin_up), boat_skin_name(wake_room_skin(i)));
        char line[96];
        snprintf(line, sizeof(line), "%s %s%s", c->roster.slots[i].name, skin_up,
            i == c->slot ? " (YOU)" : "");
        int x = right - boat_ui_canvas_text_width(canvas, line, 12);
        boat_ui_canvas_fill_rect_i(canvas, x - 4, top - 2, right - x + 8, 15, net_back_45);
        boat_ui_canvas_text(canvas, line, x, top, 12, i == c->slot ? net_white : net_lightgray);
        top += 14;
    }
    return top;
}

int wake_room_draw_roster(const WakeRoom *net, int right, int top)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(GetScreenWidth(), GetScreenHeight());
    return wake_room_draw_roster_canvas(&canvas, net, right, top);
}

bool wake_room_deathmatch(const WakeRoom *net)
{
    return net->client.accept.mode == BOAT_NET_MODE_DEATHMATCH && net->client.match_valid;
}

static unsigned rank(const BoatNetMatchState *m, unsigned slot)
{
    unsigned place = 1;
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
        place += m->slots[i].present && m->slots[i].row.score > m->slots[slot].row.score;
    return place;
}

static void format_clock(char *out, size_t cap, double seconds)
{
    int whole = (int)ceil(fmax(0, seconds));
    snprintf(out, cap, "%d:%02d", whole / 60, whole % 60);
}

static void backed_text(
    BoatUiCanvas *canvas, const char *text, int x, int y, int size, BoatColor color)
{
    boat_ui_canvas_fill_rect_i(canvas, x - 6, y - 3,
        boat_ui_canvas_text_width(canvas, text, size) + 12, size + 6, net_back_45);
    boat_ui_canvas_text(canvas, text, x, y, size, color);
}

static void format_feed_text(char *out, size_t cap, const BoatNetFeedEntry *e)
{
    const BoatNetMatchEvent *v = &e->event;
    if (v->kind == BOAT_MATCH_ROUND_START) {
        snprintf(out, cap, "ROUND %u START", (unsigned)v->round);
        return;
    }
    if (v->kind == BOAT_MATCH_ROUND_END) {
        snprintf(out, cap, "ROUND %u OVER", (unsigned)v->round);
        return;
    }
    if (v->attacker == BOAT_MATCH_NOBODY) {
        snprintf(out, cap, "%s CAPSIZED  -1", e->victim);
        return;
    }
    snprintf(out, cap, "%s DEFEATED %s  %s", e->attacker, e->victim,
        v->bailout                           ? "BAILOUT"
            : v->cause == BOAT_MATCH_GUN     ? "GUN"
            : v->cause == BOAT_MATCH_CANNON  ? "CANNON"
            : v->cause == BOAT_MATCH_TORPEDO ? "TORPEDO"
            : v->cause == BOAT_MATCH_GRENADE ? "GRENADE"
            : v->cause == BOAT_MATCH_WAKE    ? "WAKE"
                                             : "HIT");
}

static void draw_feed(BoatUiCanvas *canvas, const BoatNetClient *c, int right, int top, double now)
{
    // The four newest entries younger than five seconds, oldest first.
    uint64_t first = c->feed_count > 4 ? c->feed_count - 4 : 0;
    for (uint64_t n = first; n < c->feed_count; ++n) {
        const BoatNetFeedEntry *e = &c->feed[n % BOAT_NET_MATCH_FEED];
        if (now - e->at > 5)
            continue;
        const BoatNetMatchEvent *v = &e->event;
        BoatColor color = v->victim == c->slot ? net_orange
            : v->attacker == c->slot           ? (BoatColor) { 120, 220, 140, 255 }
                                               : net_lightgray;
        char line[128];
        format_feed_text(line, sizeof(line), e);
        int x = right - boat_ui_canvas_text_width(canvas, line, 12);
        boat_ui_canvas_fill_rect_i(canvas, x - 4, top - 2, right - x + 8, 15, net_back_45);
        boat_ui_canvas_text(canvas, line, x, top, 12, color);
        top += 14;
    }
}

static void draw_scoreboard(
    BoatUiCanvas *canvas, const BoatNetClient *c, int width, int height, double server_tick)
{
    const BoatNetMatchState *m = &c->match;
    unsigned order[BOAT_FLEET_SLOTS], count = 0;
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
        if (m->slots[i].present)
            order[count++] = i;
    for (unsigned i = 1; i < count; ++i) // Highest score first; slot order breaks ties.
        for (unsigned j = i;
            j > 0 && m->slots[order[j]].row.score > m->slots[order[j - 1]].row.score; --j) {
            unsigned swap = order[j];
            order[j] = order[j - 1];
            order[j - 1] = swap;
        }
    // Column starts in font sizes; the widest heading, CAPSIZED, is about nine.
    static const int columns[] = { 0, 2, 11, 17, 25, 36 };
    int font = width >= 42 * 20 && height >= 500 ? 20 : 10, line = font + font / 2;
    int panel = 42 * font, x = (width - panel) / 2 + font;
    int y = (height - (int)(count + 3) * line) / 2;
    boat_ui_canvas_fill_rect_i(
        canvas, x - font, y - font, panel, (int)(count + 3) * line + font, net_back_70);
    char title[96];
    if (m->phase == BOAT_MATCH_INTERMISSION) {
        char clk[16];
        format_clock(clk, sizeof(clk), ((double)m->phase_end - server_tick) / BOAT_TICK_HZ);
        snprintf(title, sizeof(title), "ROUND %u RESULT / NEXT IN %s", (unsigned)m->round, clk);
    } else if (m->phase == BOAT_MATCH_PLAYING) {
        snprintf(title, sizeof(title), "ROUND %u", (unsigned)m->round);
    } else {
        snprintf(title, sizeof(title), "WARMUP");
    }
    boat_ui_canvas_text(canvas, title, x, y, font, net_white);
    y += line + line / 2;
    const char *headings[] = { "#", "PLAYER", "SCORE", "KILLS", "DEATHS", "SELF" };
    for (unsigned k = 0; k < 6; ++k)
        boat_ui_canvas_text(canvas, headings[k], x + columns[k] * font, y, font, net_gray);
    y += line;
    for (unsigned n = 0; n < count; ++n, y += line) {
        unsigned i = order[n];
        const BoatMatchRow *row = &m->slots[i].row;
        BoatColor color = i == c->slot ? net_white : net_lightgray;
        char cells[6][32];
        snprintf(cells[0], sizeof(cells[0]), "%u", rank(m, i));
        snprintf(cells[1], sizeof(cells[1]), "%s%s", c->roster.slots[i].name,
            i == c->slot ? " (YOU)" : "");
        snprintf(cells[2], sizeof(cells[2]), "%d", (int)row->score);
        snprintf(cells[3], sizeof(cells[3]), "%u", (unsigned)row->caused);
        snprintf(cells[4], sizeof(cells[4]), "%u", (unsigned)row->capsized);
        snprintf(cells[5], sizeof(cells[5]), "%u", (unsigned)row->self);
        for (unsigned k = 0; k < 6; ++k)
            boat_ui_canvas_text(canvas, cells[k], x + columns[k] * font, y, font, color);
    }
}

void wake_room_draw_match_canvas(BoatUiCanvas *canvas, const WakeRoom *net, int width, int height,
    int header_top, int feed_top, bool scoreboard)
{
    if (!canvas || !net || !wake_room_deathmatch(net))
        return;
    const BoatNetClient *c = &net->client;
    const BoatNetMatchState *m = &c->match;
    double now = boat_net_clock();
    double server_tick = boat_net_client_server_tick(c, now);
    double left = ((double)m->phase_end - server_tick) / BOAT_TICK_HZ;
    char top[128], clk[16];
    format_clock(clk, sizeof(clk), left);
    if (m->phase == BOAT_MATCH_PLAYING)
        snprintf(top, sizeof(top), "ROUND %u  %s   SCORE %d  #%u", (unsigned)m->round, clk,
            (int)m->slots[c->slot].row.score, rank(m, c->slot));
    else if (m->phase == BOAT_MATCH_INTERMISSION)
        snprintf(top, sizeof(top), "ROUND %u OVER / NEXT IN %s", (unsigned)m->round, clk);
    else
        snprintf(top, sizeof(top), "WARMUP / WAITING FOR ANOTHER PLAYER");
    backed_text(canvas, top, (width - boat_ui_canvas_text_width(canvas, top, 20)) / 2, header_top,
        20, m->phase == BOAT_MATCH_PLAYING && left < 30 ? net_orange : net_white);
    draw_feed(canvas, c, width - 12, feed_top, now);
    if (scoreboard || m->phase == BOAT_MATCH_INTERMISSION)
        draw_scoreboard(canvas, c, width, height, server_tick);
}

void wake_room_draw_match(
    const WakeRoom *net, int width, int height, int header_top, int feed_top, bool scoreboard)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(width, height);
    wake_room_draw_match_canvas(&canvas, net, width, height, header_top, feed_top, scoreboard);
}

bool wake_room_race(const WakeRoom *net)
{
    return net->client.accept.mode == BOAT_NET_MODE_RACE && net->client.race_valid;
}

void wake_room_race_view(const WakeRoom *net, BoatViewState *view)
{
    if (!wake_room_race(net))
        return;
    const BoatRoomDefinition *room = boat_net_client_room(&net->client);
    if (!room)
        return;
    const BoatNetRaceRow *row = &net->client.race.slots[net->client.slot];
    view->race.enabled = true;
    view->race.course = &room->course;
    view->race.next_gate = row->current ? row->gates : 0;
}

void wake_room_marks_view(const WakeRoom *net, BoatViewState *view)
{
    const BoatRoomDefinition *room = boat_net_client_room(&net->client);
    view->marks = room && room->marks.count ? &room->marks : NULL;
}

int wake_room_draw_objective_canvas(BoatUiCanvas *canvas, const WakeRoom *net, int right, int top)
{
    if (!canvas || !net)
        return top;
    const BoatNetClient *c = &net->client;
    if (!c->objective_valid)
        return top;
    const BoatNetObjectiveState *o = &c->objective;
    // Labels in a left column and values right-aligned, so "CREW 1" and 1 never read as "CREW 11".
    char label[BOAT_NET_OBJECTIVE_ROWS + 1][BOAT_NET_OBJECTIVE_TEXT];
    char value[BOAT_NET_OBJECTIVE_ROWS + 1][24];
    unsigned count = 0;
    if (o->suspended) {
        snprintf(label[count], sizeof(label[count]), "OBJECTIVE SUSPENDED");
        value[count++][0] = 0;
    }
    for (unsigned i = 0; i < o->row_count && i < BOAT_NET_OBJECTIVE_ROWS; ++i, ++count) {
        snprintf(label[count], sizeof(label[count]), "%s", o->rows[i].label);
        snprintf(value[count], sizeof(value[count]), "%lld", (long long)o->rows[i].value);
    }
    if (!count)
        return top;
    int label_width = 0, value_width = 0;
    for (unsigned i = 0; i < count; ++i) {
        int w = boat_ui_canvas_text_width(canvas, label[i], 12);
        int v = boat_ui_canvas_text_width(canvas, value[i], 12);
        label_width = w > label_width ? w : label_width;
        value_width = v > value_width ? v : value_width;
    }
    int width = label_width + (value_width ? 14 + value_width : 0) + 14;
    int height = (int)count * 16 + 8;
    boat_ui_canvas_fill_rect_i(canvas, right - width, top, width, height, net_back_45);
    for (unsigned i = 0; i < count; ++i) {
        BoatColor color = o->suspended && i == 0 ? net_orange : net_white;
        boat_ui_canvas_text(canvas, label[i], right - width + 7, top + 5 + (int)i * 16, 12, color);
        if (value[i][0])
            boat_ui_canvas_text(canvas, value[i],
                right - 7 - boat_ui_canvas_text_width(canvas, value[i], 12), top + 5 + (int)i * 16,
                12, color);
    }
    return top + height;
}

int wake_room_draw_objective(const WakeRoom *net, int right, int top)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(GetScreenWidth(), GetScreenHeight());
    return wake_room_draw_objective_canvas(&canvas, net, right, top);
}

static const char *ordinal(unsigned place)
{
    static const char *const names[] = { "-", "1ST", "2ND", "3RD", "4TH" };
    return names[place <= BOAT_FLEET_SLOTS ? place : 0];
}

static void format_race_time(char *out, size_t cap, uint64_t subticks)
{
    long hundredths = lround((double)subticks / BOAT_RACE_SUBTICKS / BOAT_TICK_HZ * 100);
    snprintf(
        out, cap, "%02ld:%02ld.%02ld", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
}

// The authority's rows as a local race over the drawn fleet, for provisional positions.
static void local_race(const BoatNetClient *c, BoatRace *race, unsigned *entrants)
{
    const BoatRoomDefinition *room = boat_net_client_room(c);
    *race = (BoatRace) { .course = room ? room->course : (BoatRaceCourse) { 0 },
        .phase = (BoatRacePhase)c->race.phase,
        .placed = c->race.placed };
    *entrants = 0;
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i) {
        const BoatNetRaceRow *row = &c->race.slots[i];
        if (!row->entrant)
            continue;
        ++*entrants;
        race->entrants[i] = (BoatRaceEntrant) { .identity = 1,
            .finish = row->finish,
            .recoveries = row->recoveries,
            .status = row->status,
            .place = row->place,
            .gates = row->gates };
    }
}

static void draw_race_feed(
    BoatUiCanvas *canvas, const BoatNetClient *c, int right, int top, double now)
{
    // Finishes, retirements and abandoned rounds of the last five seconds, oldest first.
    uint64_t first
        = c->race_feed_count > BOAT_NET_MATCH_FEED ? c->race_feed_count - BOAT_NET_MATCH_FEED : 0;
    for (uint64_t n = first; n < c->race_feed_count; ++n) {
        const BoatNetRaceFeedEntry *e = &c->race_feed[n % BOAT_NET_MATCH_FEED];
        const BoatNetRaceEvent *v = &e->event;
        if (now - e->at > 5)
            continue;
        char line[128];
        if (v->kind == BOAT_RACE_FINISH) {
            char rt[24];
            format_race_time(rt, sizeof(rt), v->time);
            snprintf(line, sizeof(line), "%s FINISHED %s  %s", e->name, ordinal(v->value), rt);
        } else if (v->kind == BOAT_RACE_OUT) {
            snprintf(line, sizeof(line), "%s DID NOT FINISH", e->name);
        } else if (v->kind == BOAT_RACE_ABANDON) {
            snprintf(line, sizeof(line), "RACE ABANDONED");
        } else {
            continue;
        }
        BoatColor color = v->slot == c->slot ? net_white : net_lightgray;
        int x = right - boat_ui_canvas_text_width(canvas, line, 12);
        boat_ui_canvas_fill_rect_i(canvas, x - 4, top - 2, right - x + 8, 15, net_back_45);
        boat_ui_canvas_text(canvas, line, x, top, 12, color);
        top += 14;
    }
}

static void draw_race_board(BoatUiCanvas *canvas, const WakeRoom *net, const BoatRace *race,
    int width, int height, double server_tick)
{
    const BoatNetClient *c = &net->client;
    const BoatNetRaceState *s = &c->race;
    const BoatFleet *fleet = boat_net_client_view(c);
    unsigned order[BOAT_FLEET_SLOTS], positions[BOAT_FLEET_SLOTS], count = 0;
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i)
        if (s->slots[i].entrant) {
            positions[i] = boat_race_position(race, fleet, i);
            order[count++] = i;
        }
    for (unsigned i = 1; i < count; ++i) // Position order; slot order breaks ties.
        for (unsigned j = i; j > 0 && positions[order[j]] < positions[order[j - 1]]; --j) {
            unsigned swap = order[j];
            order[j] = order[j - 1];
            order[j - 1] = swap;
        }
    static const int columns[] = { 0, 3, 21, 31 };
    int font = width >= 40 * 20 && height >= 500 ? 20 : 10, line = font + font / 2;
    int panel = 40 * font, x = (width - panel) / 2 + font;
    int y = (height - (int)(count + 3) * line) / 2;
    boat_ui_canvas_fill_rect_i(
        canvas, x - font, y - font, panel, (int)(count + 3) * line + font, net_back_70);
    char title[96];
    if (s->phase == BOAT_RACE_RESULTS) {
        char clk[16];
        format_clock(clk, sizeof(clk), ((double)s->phase_end - server_tick) / BOAT_TICK_HZ);
        snprintf(title, sizeof(title), "RACE %u RESULTS / NEXT IN %s", (unsigned)s->round, clk);
    } else {
        snprintf(title, sizeof(title), "RACE %u STANDINGS", (unsigned)s->round);
    }
    boat_ui_canvas_text(canvas, title, x, y, font, net_white);
    y += line + line / 2;
    const char *headings[] = { "#", "PLAYER", "TIME", "STATUS" };
    for (unsigned k = 0; k < 4; ++k)
        boat_ui_canvas_text(canvas, headings[k], x + columns[k] * font, y, font, net_gray);
    y += line;
    for (unsigned n = 0; n < count; ++n, y += line) {
        unsigned i = order[n];
        const BoatNetRaceRow *row = &s->slots[i];
        BoatColor color = i == c->slot ? net_white : net_lightgray;
        char cells[4][40];
        snprintf(cells[0], sizeof(cells[0]), "%u", positions[i]);
        snprintf(cells[1], sizeof(cells[1]), "%s%s%s", c->roster.slots[i].name,
            i == c->slot ? " (YOU)" : "", row->current ? "" : " (LEFT)");
        if (row->status == BOAT_RACE_FINISHED)
            format_race_time(cells[2], sizeof(cells[2]), row->finish);
        else
            snprintf(cells[2], sizeof(cells[2]), "--:--.--");
        if (row->status == BOAT_RACE_FINISHED)
            snprintf(cells[3], sizeof(cells[3]), "%s", ordinal(row->place));
        else if (row->status == BOAT_RACE_DNF)
            snprintf(cells[3], sizeof(cells[3]), "DNF");
        else
            snprintf(
                cells[3], sizeof(cells[3]), "%u/%u LINES", row->gates, race->course.gate_count);
        for (unsigned k = 0; k < 4; ++k)
            boat_ui_canvas_text(canvas, cells[k], x + columns[k] * font, y, font, color);
    }
}

void wake_room_draw_race_canvas(
    BoatUiCanvas *canvas, const WakeRoom *net, int width, int height, int feed_top, bool board)
{
    if (!canvas || !net || !wake_room_race(net))
        return;
    const BoatNetClient *c = &net->client;
    const BoatNetRaceState *s = &c->race;
    const BoatNetRaceRow *own = &s->slots[c->slot];
    double now = boat_net_clock();
    double server_tick = boat_net_client_server_tick(c, now);
    double to_go = ((double)s->go_tick - server_tick) / BOAT_TICK_HZ;
    static BoatRace race; // Large; drawing is single-threaded.
    unsigned entrants;
    local_race(c, &race, &entrants);
    char top[160];
    BoatColor color = net_white;
    if (s->phase == BOAT_RACE_WAITING) {
        snprintf(top, sizeof(top), "RACE / WAITING FOR ANOTHER PLAYER");
    } else if (!own->current) {
        if (s->phase == BOAT_RACE_RESULTS)
            snprintf(top, sizeof(top), "RACE %u RESULTS", (unsigned)s->round);
        else
            snprintf(top, sizeof(top), "RACE %u IN PROGRESS / YOU JOIN THE NEXT GRID",
                (unsigned)s->round);
    } else if (s->phase == BOAT_RACE_GRID || s->phase == BOAT_RACE_COUNTDOWN) {
        snprintf(top, sizeof(top), "RACE %u / %u BOATS / SET YOUR THROTTLE", (unsigned)s->round,
            entrants);
    } else if (own->status == BOAT_RACE_FINISHED) {
        char rt[24];
        format_race_time(rt, sizeof(rt), own->finish);
        snprintf(top, sizeof(top), "FINISHED - %s / %s", ordinal(own->place), rt);
        color = (BoatColor) { 120, 220, 140, 255 };
    } else if (own->status == BOAT_RACE_DNF) {
        snprintf(top, sizeof(top), "DID NOT FINISH");
        color = net_orange;
    } else {
        unsigned position = boat_race_position(&race, boat_net_client_view(c), c->slot);
        double elapsed = fmax(0, server_tick - (double)s->go_tick) / BOAT_TICK_HZ;
        long hundredths = lround(elapsed * 100);
        char next[32];
        if (own->gates + 1u == race.course.gate_count)
            snprintf(next, sizeof(next), "FINISH NEXT");
        else
            snprintf(next, sizeof(next), "GATE %u/%u", own->gates + 1u, race.course.gate_count - 1);
        snprintf(top, sizeof(top), "%02ld:%02ld.%02ld   POS %u/%u   %s", hundredths / 6000,
            hundredths / 100 % 60, hundredths % 100, position, entrants, next);
    }
    // After the first finish the round closes at its deadline.
    if (s->phase == BOAT_RACE_RACING && s->placed && own->status == BOAT_RACE_RUNNING) {
        double left = ((double)s->deadline - server_tick) / BOAT_TICK_HZ;
        size_t len = strlen(top);
        snprintf(top + len, sizeof(top) - len, "   CLOSES IN %.0f", ceil(fmax(0, left)));
        color = left < 5 ? net_orange : color;
    }
    backed_text(
        canvas, top, (width - boat_ui_canvas_text_width(canvas, top, 20)) / 2, 12, 20, color);
    // Countdown: 3, 2, 1 before GO, then GO! for a second.
    if (own->current && s->phase != BOAT_RACE_WAITING && to_go > -1 && to_go <= 3) {
        char big[16];
        if (to_go > 0)
            snprintf(big, sizeof(big), "%.0f", ceil(to_go));
        else
            snprintf(big, sizeof(big), "GO!");
        int size = height / 5;
        boat_ui_canvas_text(canvas, big, (width - boat_ui_canvas_text_width(canvas, big, size)) / 2,
            height / 3 - size / 2, size, to_go > 0 ? net_white : (BoatColor) { 255, 216, 93, 255 });
    }
    draw_race_feed(canvas, c, width - 12, feed_top, now);
    if (s->round && (board || s->phase == BOAT_RACE_RESULTS))
        draw_race_board(canvas, net, &race, width, height, server_tick);
}

void wake_room_draw_race(const WakeRoom *net, int width, int height, int feed_top, bool board)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(width, height);
    wake_room_draw_race_canvas(&canvas, net, width, height, feed_top, board);
}

void wake_room_close(WakeRoom *net)
{
    if (!net->transport_open)
        return;
    const BoatPredictionStats *p = &net->client.prediction.stats;
    if (p->corrections)
        fprintf(stdout,
            "prediction: %llu corrections replaying %.1f ticks (max %u); own error mean %.3f m "
            "max %.3f m; remote mean %.3f m max %.3f m; %llu snaps; %llu held ticks; wakes "
            "vanished %llu (%llu visible), carried %llu, incomplete %llu\n",
            (unsigned long long)p->corrections, (double)p->replayed_ticks / (double)p->corrections,
            p->max_replay, p->total_error / (double)p->corrections, p->max_error,
            p->remote_errors ? p->total_remote_error / (double)p->remote_errors : 0,
            p->max_remote_error, (unsigned long long)p->snaps, (unsigned long long)p->held_ticks,
            (unsigned long long)p->wakes_vanished, (unsigned long long)p->visible_vanished,
            (unsigned long long)p->carried, (unsigned long long)p->incomplete_corrections);
    const BoatNetClientStats *s = &net->client.stats;
    fprintf(stdout,
        "network: %llu snapshots, %llu stale, %llu resyncs (%llu stall), %llu decode errors\n",
        (unsigned long long)s->snapshots, (unsigned long long)s->stale_snapshots,
        (unsigned long long)s->resyncs, (unsigned long long)s->snapshot_resyncs,
        (unsigned long long)s->decode_errors);
    if (net->frames)
        fprintf(stdout,
            "other boat: %llu frames, %.1f%% interpolated, %.1f%% extrapolated, %.1f%% held, "
            "%.1f%% in proximity mode\n",
            (unsigned long long)net->frames,
            100.0 * (double)net->samples[BOAT_REMOTE_INTERPOLATED] / (double)net->frames,
            100.0 * (double)net->samples[BOAT_REMOTE_EXTRAPOLATED] / (double)net->frames,
            100.0 * (double)net->samples[BOAT_REMOTE_HELD] / (double)net->frames,
            100.0 * (double)net->near_frames / (double)net->frames);
    const BoatNetClientStats *n = &net->client.stats;
    if (n->resets || n->resets_dropped)
        fprintf(stdout, "resets: %llu completed, longest %.0f ms; %llu dropped\n",
            (unsigned long long)n->resets, n->max_reset * 1000,
            (unsigned long long)n->resets_dropped);
    boat_net_client_leave(&net->client);
#if defined(__EMSCRIPTEN__)
    boat_net_web_close();
#else
    boat_net_enet_close(net->enet, 1);
    net->enet = NULL;
    boat_net_enet_cleanup();
#endif
    net->transport_open = false;
}

void wake_room_combat_hud_canvas(BoatUiCanvas *canvas, const WakeRoom *net, int width, int height,
    const BoatViewState *view, const BoatPresentation *presentation, const BoatWorld *world,
    BoatCamera camera)
{
    if (!canvas || !net)
        return;
    const BoatNetClient *c = &net->client;
    if (c->accept.mode != BOAT_NET_MODE_DEATHMATCH)
        return;
    const BoatFleet *f = boat_net_client_view(c);
    const BoatCombatPlayer *p = &f->state.combat.players[c->slot];
    boat_hud_combat_draw_canvas(canvas,
        (BoatHudCombat) { .hull = 100 * p->health / f->state.combat.rules.health,
            .heat = p->heat,
            .pressure = p->pressure,
            .overheated = p->overheated,
            .grenade_seconds
            = (float)(p->next_grenade > f->state.tick ? p->next_grenade - f->state.tick : 0)
                / BOAT_TICK_HZ,
            .torpedo_seconds
            = (float)(p->next_torpedo > f->state.tick ? p->next_torpedo - f->state.tick : 0)
                / BOAT_TICK_HZ,
            .torpedoes = p->ammo },
        width, height);
    // Confirmed damage only: prediction corrections cannot invent hit numbers.
    const BoatCombatPlayer *confirmed = &c->fleet.state.combat.players[c->slot];
    for (unsigned i = 0; i < BOAT_FLEET_SLOTS; ++i) {
        const BoatFleetSlot *target = &c->fleet.state.slots[i];
        if (i == c->slot || !target->active || !confirmed->damage_tick[i]
            || c->fleet.state.tick < confirmed->damage_tick[i]
            || c->fleet.state.tick - confirmed->damage_tick[i] >= 120
            || confirmed->damage_life[i] != target->life
            || confirmed->damage_generation[i] != c->fleet.state.combat.players[i].generation)
            continue;
        Boat pose = shown(net, i);
        float age = (float)(c->fleet.state.tick - confirmed->damage_tick[i]) / BOAT_TICK_HZ;
        BoatVec2 screen;
        if (boat_view_project(view, presentation, world, camera,
                (BoatVec3) { -pose.position.x, pose.height + 2 + age, pose.position.y }, width,
                height, &screen)) {
            char text[24];
            snprintf(text, sizeof(text), "%.0f", confirmed->damage[i]);
            boat_ui_canvas_text(canvas, text,
                (int)screen.x - boat_ui_canvas_text_width(canvas, text, 10) / 2, (int)screen.y, 10,
                net_yellow);
        }
    }
    if (confirmed->hit_tick && c->fleet.state.tick >= confirmed->hit_tick
        && c->fleet.state.tick - confirmed->hit_tick < 18)
        boat_ui_canvas_text(canvas, "+", width / 2 - 3, 70, 10, (BoatColor) { 164, 228, 239, 255 });
}

void wake_room_combat_hud(const WakeRoom *net, int width, int height, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, BoatCamera camera)
{
    BoatUiCanvas canvas = boat_ui_canvas_rl_current(width, height);
    wake_room_combat_hud_canvas(&canvas, net, width, height, view, presentation, world, camera);
}

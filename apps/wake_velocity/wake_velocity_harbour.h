#ifndef WAKE_VELOCITY_HARBOUR_H
#define WAKE_VELOCITY_HARBOUR_H

#include "core/saltvik.h"
#include "render/boat_ui_canvas.h"

typedef struct {
    SaltvikConfig config;
    unsigned seconds, options;
    bool trace, inspect;
    bool enabled;
    Saltvik sim;
    unsigned selected; // Event ID. Zero follows the latest decision.
} WakeHarbour;

typedef struct {
    const char *status, *routine;
    bool window_lit;
    unsigned skipped, hour, minute;
} WakeHarbourState;

bool wake_harbour_option(WakeHarbour *h, const char *flag, const char *value);
bool wake_harbour_trace(const WakeHarbour *h, const BoatSceneDefinition *scene);

// Native pack only. A compatible service runs even while the inspector is hidden.
bool wake_harbour_start(WakeHarbour *h, const BoatSceneDefinition *scene);
const Saltvik *wake_harbour_view(WakeHarbour *h, double time);
const SaltvikEvent *wake_harbour_last(const Saltvik *sim, SaltvikActor actor);
WakeHarbourState wake_harbour_state(const Saltvik *sim);
void wake_harbour_report(const Saltvik *sim);
void wake_harbour_input(WakeHarbour *h);
void wake_harbour_draw_canvas(BoatUiCanvas *canvas, const WakeHarbour *h, int scale, float rate);
void wake_harbour_draw(const WakeHarbour *h, int scale, float rate);

#endif

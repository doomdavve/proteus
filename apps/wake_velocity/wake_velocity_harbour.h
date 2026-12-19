#ifndef WAKE_VELOCITY_HARBOUR_H
#define WAKE_VELOCITY_HARBOUR_H

#include "core/saltvik.h"

typedef struct {
    SaltvikConfig config;
    unsigned seconds, options;
    bool trace;
} WakeHarbour;

bool wake_harbour_option(WakeHarbour *h, const char *flag, const char *value);
bool wake_harbour_trace(const WakeHarbour *h, const BoatSceneDefinition *scene);

#endif

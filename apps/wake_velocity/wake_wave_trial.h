#ifndef WAKE_WAVE_TRIAL_H
#define WAKE_WAVE_TRIAL_H

#include "wake_velocity/wake_velocity_local.h"
#include "wake_velocity/wake_village_boat.h"

#include "wake_velocity/wake_velocity_options.h"

typedef struct {
    BoatLocalScript script;
    WakeWaveTrial trial;
    uint64_t start_tick;
    uint64_t ticks, airborne, last_crest, first_crest, landing, recovery;
    unsigned crests, landings;
    float previous_height, previous_vy, peak_roll, landing_speed;
    bool rising, recovering;
} WakeWaveLog;

BoatWater wake_wave_water(WakeWaveTrial trial);
void wake_wave_boat(WakeVillageBoat *village, BoatSession *session, WakeWaveTrial trial);
void wake_wave_begin(
    WakeWaveLog *log, WakeLocal *local, WakeLaunchOptions *options, BoatSession *session);
void wake_wave_report(const WakeWaveLog *log, const BoatSession *session, WakeWaveTrial trial);

#endif

#ifndef PROTEUS_MUSIC_AM1_RENDER_H
#define PROTEUS_MUSIC_AM1_RENDER_H

// Standalone AM1 audition backend. No audio device, package file acquisition or gameplay state.
#include "plugins/boat_music_package.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    unsigned sample_rate;
    size_t program_frames, tail_frames;
    double peak, rms, program_rms, tail_peak, tail_end_peak;
    unsigned note_on_count, note_off_count;
} BoatMusicRenderStats;

// Render one validated mood for REPEATS complete phrases, then preserve its release tail.
// The caller frees *SAMPLES. Output is stereo interleaved float at 48 kHz, with conservative
// engine headroom; the audition frontend may apply matched gain afterwards. All outputs are
// unchanged on failure. Calls must be serial: each call owns the SDK's global instance.
// This opt-in native backend currently supports macOS/Linux only.
bool boat_music_render(const BoatMusicPackage *package, unsigned mood, unsigned repeats,
    const char *sdk_library, float **samples, size_t *frames, BoatMusicRenderStats *stats,
    char *error, size_t error_capacity);

#endif

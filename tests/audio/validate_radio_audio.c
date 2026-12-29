#include "audio/boat_radio_audio.h"
#include "audio/boat_radio_dsp.h"
#include "session/boat_radio_log.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Flite's own test of whether a word can be said. It spells out the others.
int us_aswd(const char *word);

// Every name that settle.c gives a place.
static bool said(void)
{
    static const char *const names[] = { "SALTVIKA", "HAVNHOLMEN", "KIRKEVIK", "NORDVÅG",
        "GRYTHOLMEN", "SKJÆRVIK", "GJESTEHAVN", "BÅTVIK", "SEILHAVN", "LUNVIK", "ROSHAVN",
        "KALVHAVN", "FISKEVÆR", "SILDVIK", "LANGHAVN", "BADEHUS", "NOTHUS", "STRANDHUS", "BOTVIK",
        "KLINTHUS", "SJØBOD", "NAUST", "VIKA", "HOLMEN", "BRYGGA", "SKAGET", "LILLEVIK", "STORVIK",
        "ROSVIK", "ALHOLMEN", "KALVSUND", "SNEKKEVIK", "HAVNVIK", "BERGSHAVN", "BÅTHUS" };
    bool all = !us_aswd("Gjestehavn");
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i) {
        char word[64];
        boat_radio_speak(word, sizeof(word), names[i]);
        if (!us_aswd(word)) {
            fprintf(stderr, "The voice spells out %s (%s)\n", names[i], word);
            all = false;
        }
    }
    return all;
}

int main(void)
{
    if (!said())
        return 1;
    const char *line = "Saltvik harbour.";
    BoatRadioClip vhf = boat_radio_synthesize(line, false);
    BoatRadioClip pa = boat_radio_synthesize(line, true);
    BoatRadioClip again = boat_radio_synthesize(line, false);
    float level = 1.f;
    if (!vhf.samples || !pa.samples || !again.samples || vhf.frames < RADIO_RATE / 2
        || vhf.frames != again.frames || vhf.frames == pa.frames
        || memcmp(vhf.samples, again.samples, sizeof(float) * vhf.frames)
        || boat_radio_synthesize("", false).samples
        || boat_radio_audio_open(&(ProteusSdlAudio) { 0 })
        || boat_radio_audio_update(NULL, &level) != 0 || level != 0)
        return 1;

    float peak = 0.f;
    for (int i = 0; i < vhf.frames; ++i) {
        float rms = vhf.levels[i / RADIO_LEVEL_FRAMES];
        if (!isfinite(vhf.samples[i]) || fabsf(vhf.samples[i]) > 1.5f || !isfinite(rms) || rms < 0.f
            || rms > 1.f)
            return 1;
        peak = fmaxf(peak, rms);
    }
    printf("VHF %d frames, PA %d frames, peak envelope %.3f\n", vhf.frames, pa.frames, peak);
    free(vhf.samples);
    free(pa.samples);
    free(again.samples);

    // Hold the device paused to verify replacement and cancellation independently
    // of callback scheduling. CTest supplies the dummy driver and a failure deadline.
    ProteusSdlAudio device;
    if (!proteus_sdl_audio_open(&device))
        return 1;
    BoatRadioAudio *a = boat_radio_audio_open(&device);
    boat_radio_audio_pause(a, true);
    boat_radio_audio_play(a, "Replacing this call.", true);
    boat_radio_audio_play(a, line, false);
    float remaining;
    do {
        remaining = boat_radio_audio_update(a, &level);
    } while (remaining < 0);
    bool ok = remaining == (float)vhf.frames / RADIO_RATE;
    boat_radio_audio_pause(a, false);
    boat_radio_audio_stop(a);
    ok = ok && boat_radio_audio_update(a, &level) == 0;
    boat_radio_audio_play(a, line, false);
    boat_radio_audio_close(a);
    proteus_sdl_audio_close(&device);
    return ok && peak > .5f ? 0 : 1;
}

#include "music/boat_music_sunvox_graph.h"
#include "music/boat_music_voice.h"

#include <emscripten.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

EM_JS(int, web_sv_available, (void),
    { return (globalThis.BoatMusicBridge && globalThis.BoatMusicBridge.available()) ? 1 : 0; })

EM_JS(unsigned, web_sv_init, (void), {
    if (!globalThis.BoatMusicBridge)
        return 0;
    return globalThis.BoatMusicBridge.init() >>> 0;
})

EM_JS(void, web_sv_reset, (void), {
    if (globalThis.BoatMusicBridge)
        globalThis.BoatMusicBridge.reset();
})

EM_JS(int, web_sv_open_slot, (int slot),
    { return (globalThis.BoatMusicBridge && globalThis.BoatMusicBridge.openSlot(slot)) ? 1 : 0; })

EM_JS(int, web_sv_close_slot, (int slot),
    { return (globalThis.BoatMusicBridge && globalThis.BoatMusicBridge.closeSlot(slot)) ? 1 : 0; })

EM_JS(int, web_sv_set_ref_wave, (unsigned index, const unsigned char *bytes, unsigned size), {
    if (!globalThis.BoatMusicBridge)
        return 0;
    return globalThis.BoatMusicBridge.setReferenceWave(
               index >>> 0, HEAPU8.subarray(bytes, bytes + (size >>> 0)))
        ? 1
        : 0;
})

EM_JS(int, web_sv_has_ref_wave, (unsigned index), {
    return (globalThis.BoatMusicBridge && globalThis.BoatMusicBridge.hasReferenceWave(index >>> 0))
        ? 1
        : 0;
})

EM_JS(int, web_sv_prepare_slot, (int slot, const char *spec_json), {
    if (!globalThis.BoatMusicBridge)
        return 0;
    return globalThis.BoatMusicBridge.prepareSlot(slot, UTF8ToString(spec_json)) ? 1 : 0;
})

EM_JS(int, web_sv_send_note,
    (int slot, unsigned part, unsigned track, unsigned note, unsigned velocity, int on), {
        if (!globalThis.BoatMusicBridge)
            return 0;
        return globalThis.BoatMusicBridge.sendNote(
                   slot, part >>> 0, track >>> 0, note >>> 0, velocity >>> 0, !!on)
            ? 1
            : 0;
    })

EM_JS(int, web_sv_set_part_control, (int slot, unsigned part, int gain, int cutoff), {
    if (!globalThis.BoatMusicBridge)
        return 0;
    return globalThis.BoatMusicBridge.setPartControl(slot, part >>> 0, gain, cutoff) ? 1 : 0;
})

EM_JS(int, web_sv_set_slot_gain, (int slot, int fine), {
    if (!globalThis.BoatMusicBridge)
        return 0;
    return globalThis.BoatMusicBridge.setSlotGain(slot, fine) ? 1 : 0;
})

EM_JS(int, web_sv_render, (float *stereo_out, unsigned frames, unsigned sv_ticks), {
    if (!globalThis.BoatMusicBridge)
        return 0;
    const samples = globalThis.BoatMusicBridge.pullPcm(frames >>> 0, sv_ticks >>> 0);
    if (!samples || samples.length < (frames >>> 0) * 2)
        return 0;
    HEAPF32.set(samples.subarray(0, (frames >>> 0) * 2), stereo_out >> 2);
    return 1;
})

static bool fail_msg(char *error, size_t capacity, const char *message)
{
    if (error && capacity)
        snprintf(error, capacity, "%s", message);
    return false;
}

bool boat_music_sunvox_available(void) { return web_sv_available() != 0; }

bool boat_music_sunvox_load(const char *sdk_library, uint32_t init_flags,
    uint32_t *out_ticks_per_second, char *error, size_t error_capacity)
{
    (void)sdk_library;
    (void)init_flags;
    unsigned ticks = web_sv_init();
    if (!ticks)
        return fail_msg(error, error_capacity, "SunVox browser bridge is unavailable");
    if (out_ticks_per_second)
        *out_ticks_per_second = ticks;
    return true;
}

bool boat_music_sunvox_load_mode(const char *sdk_library, BoatMusicSunvoxMode mode,
    uint32_t *out_ticks_per_second, char *error, size_t error_capacity)
{
    (void)mode;
    return boat_music_sunvox_load(sdk_library, 0, out_ticks_per_second, error, error_capacity);
}

void boat_music_sunvox_unload(void) { web_sv_reset(); }

bool boat_music_sunvox_open_slot(int slot) { return web_sv_open_slot(slot) != 0; }

bool boat_music_sunvox_close_slot(int slot) { return web_sv_close_slot(slot) != 0; }

bool boat_music_sunvox_render(float *stereo_out, unsigned frames, uint32_t sv_ticks)
{
    if (!frames)
        return true;
    if (!stereo_out)
        return false;
    return web_sv_render(stereo_out, frames, sv_ticks) != 0;
}

bool boat_music_sunvox_prepare_slot(int slot, const BoatMusicPackage *package, unsigned mood,
    bool with_master_amp, const BoatMusicSunvoxRefCache *cache, BoatMusicSunvoxSlotGraph *out_graph)
{
    if (!package || mood >= package->mood_count || !out_graph)
        return false;
    BoatMusicSunvoxSlotGraph graph = { 0 };
    graph.part_count = package->part_count;
    graph.master_amp = with_master_amp ? 0 : -1;
    graph.chorus_in = -1;
    const BoatMusicMood *selection = &package->moods[mood];

    char spec[2048];
    int n = snprintf(spec, sizeof(spec), "{\"master\":%d,\"parts\":[", with_master_amp ? 1 : 0);
    if (n < 0 || (size_t)n >= sizeof(spec))
        return false;
    size_t at = (size_t)n;

    for (unsigned part = 0; part < package->part_count; ++part) {
        const BoatMusicVoice *voice = &package->voices[package->parts[part].voice];
        const BoatMusicControl *control = &selection->controls[part];
        bool reference = boat_music_wave_is_boating_ref(voice->wave);
        if (!boat_music_wave_is_valid(voice->wave)
            || (!reference && (unsigned)voice->wave > (unsigned)BOAT_MUSIC_SQUARE))
            return false;
        int ref_idx = reference ? (int)(voice->wave - BOAT_MUSIC_BOATING_KEYS) : -1;
        if (reference) {
            if (ref_idx < 0 || ref_idx >= 3)
                return false;
            if (!web_sv_has_ref_wave((unsigned)ref_idx)) {
                unsigned char *owned = NULL;
                const unsigned char *wav = NULL;
                size_t size = 0;
                if (cache && cache->wav[ref_idx] && cache->size[ref_idx]) {
                    wav = cache->wav[ref_idx];
                    size = cache->size[ref_idx];
                } else if (boat_music_reference_wave(voice->wave, &owned, &size)) {
                    wav = owned;
                } else {
                    return false;
                }
                bool uploaded = web_sv_set_ref_wave((unsigned)ref_idx, wav, (unsigned)size) != 0;
                free(owned);
                if (!uploaded)
                    return false;
            }
        }
        unsigned attack = boat_music_sunvox_envelope_ticks(voice->attack_ms);
        unsigned release = boat_music_sunvox_envelope_ticks(voice->release_ms);
        int gain = boat_music_sunvox_gain_ctl(control->gain);
        int cutoff = boat_music_sunvox_cutoff_ctl(reference, control->brightness);

        graph.generators[part] = (int)part;
        graph.filters[part] = (int)part;
        graph.polyphony[part] = voice->polyphony;
        graph.release_frames[part]
            = ((uint64_t)release * BOAT_MUSIC_SUNVOX_SAMPLE_RATE + 255u) / 256u;
        graph.base_vol[part] = 128u;
        graph.wide_cutoff[part] = reference;
        graph.last_gain_ctl[part] = gain;
        graph.last_cutoff_ctl[part] = cutoff;

        n = snprintf(spec + at, sizeof(spec) - at,
            "%s{\"wave\":%d,\"ref\":%d,\"att\":%u,\"rel\":%u,\"poly\":%u,\"gain\":%d,\"cut\":%d}",
            part ? "," : "", (int)voice->wave, ref_idx, attack, release, voice->polyphony, gain,
            cutoff);
        if (n < 0 || (size_t)n >= sizeof(spec) - at)
            return false;
        at += (size_t)n;
    }
    n = snprintf(spec + at, sizeof(spec) - at, "]}");
    if (n < 0 || (size_t)n >= sizeof(spec) - at)
        return false;

    if (!web_sv_prepare_slot(slot, spec))
        return false;
    *out_graph = graph;
    return true;
}

bool boat_music_sunvox_send_note(int slot, const BoatMusicSunvoxSlotGraph *graph, unsigned part,
    unsigned track, unsigned note, unsigned velocity, bool on)
{
    if (!graph || part >= graph->part_count || track >= graph->polyphony[part])
        return false;
    return web_sv_send_note(slot, part, track, note, velocity, on ? 1 : 0) != 0;
}

bool boat_music_sunvox_set_part_control(int slot, BoatMusicSunvoxSlotGraph *graph, unsigned part,
    uint16_t gain_q16, uint16_t brightness_q16)
{
    if (!graph || part >= graph->part_count)
        return false;
    int gain = boat_music_sunvox_gain_ctl_base(graph->base_vol[part], gain_q16);
    int cutoff = boat_music_sunvox_cutoff_ctl(graph->wide_cutoff[part], brightness_q16);
    if (gain == graph->last_gain_ctl[part] && cutoff == graph->last_cutoff_ctl[part])
        return true;
    if (!web_sv_set_part_control(slot, part, gain, cutoff))
        return false;
    graph->last_gain_ctl[part] = gain;
    graph->last_cutoff_ctl[part] = cutoff;
    return true;
}

bool boat_music_sunvox_set_slot_gain(
    int slot, const BoatMusicSunvoxSlotGraph *graph, uint16_t gain_q16)
{
    if (!graph || graph->master_amp < 0)
        return false;
    int fine = (int)(((uint32_t)gain_q16 * 32768u + 32767u) / 65535u);
    return web_sv_set_slot_gain(slot, fine) != 0;
}

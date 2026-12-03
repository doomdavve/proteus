#include "music/boat_music_sunvox_graph.h"
#include "music/boat_music_voice.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// SunVox's loader needs MessageBoxA, so NOUSER cannot hide the Win32 declarations.
// Keep their names from colliding with raylib types/functions in the package headers.
#define NOGDI
#define CloseWindow Win32CloseWindow
#define ShowCursor Win32ShowCursor
#include <windows.h>
#undef CloseWindow
#undef ShowCursor
#else
#include <dlfcn.h>
#endif

#define SUNVOX_MAIN
#include <sunvox.h>

static bool fail_msg(char *error, size_t capacity, const char *message)
{
    if (error && capacity)
        snprintf(error, capacity, "%s", message);
    return false;
}

static bool is_absolute_library_path(const char *path)
{
    if (!path || !path[0])
        return false;
#ifdef _WIN32
    if (((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) && path[1] == ':'
        && (path[2] == '\\' || path[2] == '/'))
        return true;
    return path[0] == '\\' && path[1] == '\\';
#else
    return path[0] == '/';
#endif
}

static bool apply_ctls(int slot, int mod, const BoatMusicSunvoxCtl *ctls, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        if (sv_set_module_ctl_value(slot, mod, ctls[i].ctl, ctls[i].val, 0) != 0)
            return false;
    }
    return true;
}

static bool load_reference_sampler(
    int slot, int generator, BoatMusicWave wave, int ref_idx, const BoatMusicSunvoxRefCache *cache)
{
    unsigned char *owned_wav = NULL;
    const unsigned char *wav = NULL;
    size_t size = 0;
    if (cache && ref_idx >= 0 && ref_idx < 3 && cache->wav[ref_idx] && cache->size[ref_idx]) {
        wav = cache->wav[ref_idx];
        size = cache->size[ref_idx];
    } else if (boat_music_reference_wave(wave, &owned_wav, &size)) {
        wav = owned_wav;
    } else {
        return false;
    }
    bool ok
        = sv_sampler_load_from_memory(slot, generator, (void *)(uintptr_t)wav, (uint32_t)size, -1)
        == 0;
    free(owned_wav);
    if (!ok)
        return false;
    int relative = sv_sampler_par(slot, generator, 0, 7, 0, 0);
    sv_sampler_par(slot, generator, 0, 7, relative + 12, 1);
    sv_sampler_par(slot, generator, 0, 4, 56, 1);
    return true;
}

static bool create_chorus_bus(int slot, int sink, int *out_chorus_in)
{
    BoatMusicSunvoxChorusSpec chorus;
    boat_music_sunvox_chorus_spec(&chorus);
    int mods[BOAT_MUSIC_SUNVOX_CHORUS_MODULES] = { -1, -1, -1 };
    for (unsigned i = 0; i < BOAT_MUSIC_SUNVOX_CHORUS_MODULES; ++i) {
        const BoatMusicSunvoxChorusModule *m = &chorus.modules[i];
        mods[i] = sv_new_module(slot, m->module_type, m->name, 0, 0, 0);
        if (mods[i] < 0 || !apply_ctls(slot, mods[i], m->ctls, m->ctl_count))
            return false;
    }
    for (unsigned i = 0; i < BOAT_MUSIC_SUNVOX_CHORUS_MODULES; ++i) {
        const BoatMusicSunvoxChorusModule *m = &chorus.modules[i];
        if (m->connect_sink && sv_connect_module(slot, mods[i], sink) != 0)
            return false;
        if (m->next_module >= 0) {
            if ((unsigned)m->next_module >= BOAT_MUSIC_SUNVOX_CHORUS_MODULES
                || sv_connect_module(slot, mods[i], mods[m->next_module]) != 0)
                return false;
        }
    }
    *out_chorus_in = mods[0];
    return true;
}

bool boat_music_sunvox_available(void) { return true; }

bool boat_music_sunvox_load(const char *sdk_library, uint32_t init_flags,
    uint32_t *out_ticks_per_second, char *error, size_t error_capacity)
{
    if (!is_absolute_library_path(sdk_library))
        return fail_msg(error, error_capacity, "invalid SunVox SDK library path");
    if (sv_load_dll2(sdk_library) != 0) {
        sv_unload_dll();
        return fail_msg(error, error_capacity, "cannot load the SunVox SDK library");
    }
    int version = sv_init(NULL, BOAT_MUSIC_SUNVOX_SAMPLE_RATE, 2, init_flags);
    if (version < 0 || version != BOAT_MUSIC_SUNVOX_VERSION
        || sv_get_sample_rate() != BOAT_MUSIC_SUNVOX_SAMPLE_RATE) {
        if (version >= 0)
            sv_deinit();
        sv_unload_dll();
        return fail_msg(
            error, error_capacity, "SunVox SDK version/rate mismatch or initialisation failed");
    }
    uint32_t tick_rate = sv_get_ticks_per_second();
    if (!tick_rate) {
        sv_deinit();
        sv_unload_dll();
        return fail_msg(error, error_capacity, "SunVox tick rate unavailable");
    }
    if (out_ticks_per_second)
        *out_ticks_per_second = tick_rate;
    return true;
}

bool boat_music_sunvox_load_mode(const char *sdk_library, BoatMusicSunvoxMode mode,
    uint32_t *out_ticks_per_second, char *error, size_t error_capacity)
{
    uint32_t flags
        = SV_INIT_FLAG_AUDIO_FLOAT32 | SV_INIT_FLAG_ONE_THREAD | SV_INIT_FLAG_NO_DEBUG_OUTPUT;
    flags |= mode == BOAT_MUSIC_SUNVOX_MODE_REALTIME ? SV_INIT_FLAG_USER_AUDIO_CALLBACK
                                                     : SV_INIT_FLAG_OFFLINE;
    return boat_music_sunvox_load(sdk_library, flags, out_ticks_per_second, error, error_capacity);
}

void boat_music_sunvox_unload(void)
{
    sv_deinit();
    sv_unload_dll();
}

bool boat_music_sunvox_open_slot(int slot) { return sv_open_slot(slot) == 0; }

bool boat_music_sunvox_close_slot(int slot) { return sv_close_slot(slot) == 0; }

bool boat_music_sunvox_render(float *stereo_out, unsigned frames, uint32_t sv_ticks)
{
    if (!frames)
        return true;
    if (!stereo_out)
        return false;
    return sv_audio_callback(stereo_out, (int)frames, 0, sv_ticks) >= 0;
}

bool boat_music_sunvox_prepare_slot(int slot, const BoatMusicPackage *package, unsigned mood,
    bool with_master_amp, const BoatMusicSunvoxRefCache *cache, BoatMusicSunvoxSlotGraph *out_graph)
{
    if (!package || !package->part_count || package->part_count > BOAT_MUSIC_PARTS_MAX
        || mood >= package->mood_count || !out_graph)
        return false;
    BoatMusicSunvoxSlotGraph graph = { 0 };
    graph.part_count = package->part_count;
    graph.master_amp = -1;
    graph.chorus_in = -1;
    const BoatMusicMood *selection = &package->moods[mood];

    if (sv_lock_slot(slot) != 0)
        return false;
    bool ok = sv_set_event_t(slot, 1, 0) == 0;
    int sink = 0;
    if (ok && with_master_amp) {
        graph.master_amp = sv_new_module(slot, "Amplifier", "slot_master", 0, 0, 0);
        ok = graph.master_amp >= 0 && sv_connect_module(slot, graph.master_amp, 0) == 0
            && sv_set_module_ctl_value(slot, graph.master_amp, 0, 8, 0) == 0
            && sv_set_module_ctl_value(slot, graph.master_amp, 6, 32768, 0) == 0;
        sink = graph.master_amp;
    }
    for (unsigned part = 0; ok && part < package->part_count; ++part) {
        if (package->parts[part].voice >= package->voice_count) {
            ok = false;
            break;
        }
        const BoatMusicVoice *voice = &package->voices[package->parts[part].voice];
        const BoatMusicControl *control = &selection->controls[part];
        BoatMusicSunvoxVoiceSpec spec;
        if (!boat_music_sunvox_build_voice_spec(voice, &spec)) {
            ok = false;
            break;
        }
        if (spec.use_chorus && graph.chorus_in < 0
            && !create_chorus_bus(slot, sink, &graph.chorus_in)) {
            ok = false;
            break;
        }
        int generator = sv_new_module(slot, spec.module_type, package->parts[part].id, 0, 0, 0);
        int filter = sv_new_module(slot, "Filter", package->parts[part].id, 0, 0, 0);
        graph.generators[part] = generator;
        graph.filters[part] = filter;
        graph.polyphony[part] = voice->polyphony;
        unsigned release = boat_music_sunvox_envelope_ticks(voice->release_ms);
        graph.release_frames[part]
            = ((uint64_t)release * BOAT_MUSIC_SUNVOX_SAMPLE_RATE + 255u) / 256u;
        graph.base_vol[part] = spec.base_vol;
        graph.wide_cutoff[part] = spec.wide_cutoff;
        int gain = boat_music_sunvox_gain_ctl_base(spec.base_vol, control->gain);
        int cutoff = boat_music_sunvox_cutoff_ctl(spec.wide_cutoff, control->brightness);
        graph.last_gain_ctl[part] = gain;
        graph.last_cutoff_ctl[part] = cutoff;
        ok = generator >= 0 && filter >= 0;
        if (ok && spec.relnote != 0)
            ok = sv_set_module_relnote(slot, generator, spec.relnote) == 0;
        if (ok && spec.ref_index >= 0) {
            ok = load_reference_sampler(slot, generator, voice->wave, spec.ref_index, cache);
        }
        if (ok) {
            ok = sv_set_module_ctl_value(slot, generator, 0, gain, 0) == 0
                && apply_ctls(slot, generator, spec.ctls, spec.ctl_count);
        }
        if (ok) {
            int part_sink = spec.use_chorus ? graph.chorus_in : sink;
            const BoatMusicSunvoxCtl filter_ctls[]
                = { { 1, cutoff }, { 2, 0 }, { 3, 0 }, { 6, 0 }, { 9, 0 } };
            ok = sv_connect_module(slot, generator, filter) == 0
                && sv_connect_module(slot, filter, part_sink) == 0
                && apply_ctls(slot, filter, filter_ctls,
                    (unsigned)(sizeof(filter_ctls) / sizeof(filter_ctls[0])));
        }
    }
    bool unlocked = sv_unlock_slot(slot) == 0;
    if (ok && unlocked)
        sv_volume(slot, with_master_amp ? 256 : 8);
    if (ok && unlocked)
        *out_graph = graph;
    return ok && unlocked;
}

bool boat_music_sunvox_send_note(int slot, const BoatMusicSunvoxSlotGraph *graph, unsigned part,
    unsigned track, unsigned note, unsigned velocity, bool on)
{
    if (!graph || part >= graph->part_count || track >= graph->polyphony[part])
        return false;
    unsigned sv_track = part * BOAT_MUSIC_SUNVOX_TRACKS_PER_PART + track;
    return sv_set_event_t(slot, 1, 0) == 0
        && sv_send_event(slot, (int)sv_track, on ? (int)note - 11 : NOTECMD_NOTE_OFF,
               on ? (int)((velocity * 128u + 63u) / 127u + 1u) : 0, graph->generators[part] + 1, 0,
               0)
        == 0;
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
    if (sv_set_event_t(slot, 1, 0) != 0)
        return false;
    if (gain != graph->last_gain_ctl[part]) {
        if (sv_set_module_ctl_value(slot, graph->generators[part], 0, gain, 0) != 0)
            return false;
        graph->last_gain_ctl[part] = gain;
    }
    if (cutoff != graph->last_cutoff_ctl[part]) {
        if (sv_set_module_ctl_value(slot, graph->filters[part], 1, cutoff, 0) != 0)
            return false;
        graph->last_cutoff_ctl[part] = cutoff;
    }
    return true;
}

bool boat_music_sunvox_set_slot_gain(
    int slot, const BoatMusicSunvoxSlotGraph *graph, uint16_t gain_q16)
{
    if (!graph || graph->master_amp < 0)
        return false;
    int fine = (int)(((uint32_t)gain_q16 * 32768u + 32767u) / 65535u);
    return sv_set_event_t(slot, 1, 0) == 0
        && sv_set_module_ctl_value(slot, graph->master_amp, 6, fine, 0) == 0;
}

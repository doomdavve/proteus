#include "tools/music_am1_render.h"
#include "tools/music_am1_voice.h"

#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SUNVOX_MAIN
#include <sunvox.h>

enum { RATE = 48000, TAIL = RATE * 5 / 2, BLOCK = 512, TRACKS_PER_PART = 4 };

typedef struct {
    uint64_t frame;
    unsigned index, part, note, velocity;
    bool on;
} Event;

typedef struct {
    int generators[BOAT_MUSIC_PARTS_MAX];
    unsigned tracks[BOAT_MUSIC_PARTS_MAX][TRACKS_PER_PART];
    uint64_t available[BOAT_MUSIC_PARTS_MAX][TRACKS_PER_PART];
    uint64_t release_frames[BOAT_MUSIC_PARTS_MAX];
    unsigned polyphony[BOAT_MUSIC_PARTS_MAX];
    unsigned *note_tracks;
} RenderState;

static bool fail(char *error, size_t capacity, const char *message)
{
    if (error && capacity)
        snprintf(error, capacity, "%s", message);
    return false;
}

static uint64_t tick_frame(const BoatMusicPackage *package, uint64_t tick)
{
    uint64_t denominator = (uint64_t)package->tempo_milli_bpm * package->ticks_per_quarter;
    return (tick * RATE * 60000 + denominator / 2) / denominator;
}

static unsigned envelope(unsigned milliseconds)
{
    unsigned raw = (milliseconds * 256 + 500) / 1000;
    return raw ? raw : 1;
}

static int compare_events(const void *left, const void *right)
{
    const Event *a = left, *b = right;
    if (a->frame != b->frame)
        return a->frame < b->frame ? -1 : 1;
    if (a->on != b->on)
        return a->on ? 1 : -1; // Note-offs execute before same-frame note-ons.
    if (a->part != b->part)
        return a->part < b->part ? -1 : 1;
    if (a->note != b->note)
        return a->note < b->note ? -1 : 1;
    return a->index < b->index ? -1 : a->index != b->index;
}

static bool check_package(const BoatMusicPackage *package, unsigned mood, unsigned repeats)
{
    if (!package || package->mood_count < 2 || package->mood_count > BOAT_MUSIC_MOODS_MAX
        || mood >= package->mood_count || !repeats || repeats > 8 || !package->part_count
        || package->part_count > BOAT_MUSIC_PARTS_MAX || !package->voice_count
        || package->voice_count > BOAT_MUSIC_PARTS_MAX || package->tempo_milli_bpm < 40000
        || package->tempo_milli_bpm > 200000 || package->ticks_per_quarter != 96
        || !package->phrase_ticks || package->phrase_ticks > BOAT_MUSIC_PHRASE_TICKS_MAX
        || package->phrase_ticks % 384)
        return false;
    const BoatMusicMood *selection = &package->moods[mood];
    if (selection->first_note > package->note_count || !selection->note_count
        || selection->note_count > package->note_count - selection->first_note
        || package->note_count > BOAT_MUSIC_NOTES_MAX)
        return false;
    unsigned total_voices = 0;
    for (unsigned part = 0; part < package->part_count; ++part) {
        unsigned voice_index = package->parts[part].voice;
        if (voice_index >= package->voice_count)
            return false;
        const BoatMusicVoice *voice = &package->voices[voice_index];
        if (voice->wave < BOAT_MUSIC_SINE || voice->wave > BOAT_MUSIC_BOATING_BASS
            || !voice->polyphony || voice->polyphony > 4 || voice->attack_ms < 4
            || voice->attack_ms > 500 || voice->release_ms < 10 || voice->release_ms > 2000)
            return false;
        if (voice->wave >= BOAT_MUSIC_BOATING_KEYS
            && (voice->attack_ms != (voice->wave == BOAT_MUSIC_BOATING_HUM ? 75u : 12u)
                || voice->release_ms != 10))
            return false;
        total_voices += voice->polyphony;
        for (unsigned previous = 0; previous < part; ++previous)
            if (package->parts[previous].voice == voice_index)
                return false;
    }
    if (total_voices > 32)
        return false;
    for (unsigned n = 0; n < selection->note_count; ++n) {
        const BoatMusicNote *note = &package->notes[selection->first_note + n];
        if (note->part >= package->part_count || note->tick >= package->phrase_ticks
            || !note->duration || note->duration > package->phrase_ticks - note->tick
            || note->note < 12 || note->note > 127 || !note->velocity || note->velocity > 127)
            return false;
    }
    return true;
}

static bool prepare(const BoatMusicPackage *package, unsigned mood, RenderState *state)
{
    static const int waveform[] = { 5, 0, 1, 2 };
    const BoatMusicMood *selection = &package->moods[mood];
    if (sv_lock_slot(0) != 0)
        return false;
    bool ok = sv_set_event_t(0, 1, 0) == 0;
    for (unsigned part = 0; ok && part < package->part_count; ++part) {
        const BoatMusicVoice *voice = &package->voices[package->parts[part].voice];
        const BoatMusicControl *control = &selection->controls[part];
        bool reference = voice->wave >= BOAT_MUSIC_BOATING_KEYS;
        int generator = sv_new_module(
            0, reference ? "Sampler" : "Generator", package->parts[part].id, 0, 0, 0);
        int filter = sv_new_module(0, "Filter", package->parts[part].id, 0, 0, 0);
        state->generators[part] = generator;
        state->polyphony[part] = voice->polyphony;
        unsigned release = envelope(voice->release_ms);
        state->release_frames[part] = ((uint64_t)release * RATE + 255) / 256;
        int gain = (control->gain * 128u + 32767) / 65535;
        int cutoff
            = (int)lround(400 * pow(reference ? 35 : 20, (double)control->brightness / 65535));
        ok = generator >= 0 && filter >= 0;
        if (ok && reference) {
            unsigned char *wav = NULL;
            size_t size = 0;
            ok = boat_music_reference_wave(voice->wave, &wav, &size)
                && sv_sampler_load_from_memory(0, generator, wav, (uint32_t)size, -1) == 0;
            free(wav);
            if (ok) {
                int relative = sv_sampler_par(0, generator, 0, 7, 0, 0);
                sv_sampler_par(0, generator, 0, 7, relative + 12, 1);
                sv_sampler_par(0, generator, 0, 4, 56, 1);
                ok = sv_set_module_ctl_value(0, generator, 0, gain, 0) == 0
                    && sv_set_module_ctl_value(0, generator, 4, voice->polyphony, 0) == 0
                    && sv_set_module_ctl_value(0, generator, 10, 0, 0) == 0;
            }
        } else if (ok) {
            ok = sv_set_module_ctl_value(0, generator, 0, gain, 0) == 0
                && sv_set_module_ctl_value(0, generator, 1, waveform[voice->wave], 0) == 0
                && sv_set_module_ctl_value(0, generator, 3, envelope(voice->attack_ms), 0) == 0
                && sv_set_module_ctl_value(0, generator, 4, release, 0) == 0
                && sv_set_module_ctl_value(0, generator, 5, voice->polyphony, 0) == 0
                && sv_set_module_ctl_value(0, generator, 7, 1, 0) == 0
                && sv_set_module_ctl_value(0, generator, 8, 0, 0) == 0;
        }
        if (ok)
            ok = sv_connect_module(0, generator, filter) == 0
                && sv_connect_module(0, filter, 0) == 0
                && sv_set_module_ctl_value(0, filter, 1, cutoff, 0) == 0
                && sv_set_module_ctl_value(0, filter, 2, 0, 0) == 0
                && sv_set_module_ctl_value(0, filter, 3, 0, 0) == 0
                && sv_set_module_ctl_value(0, filter, 6, 0, 0) == 0
                && sv_set_module_ctl_value(0, filter, 9, 0, 0) == 0;
        for (unsigned track = 0; track < voice->polyphony; ++track)
            state->tracks[part][track] = part * TRACKS_PER_PART + track;
    }
    bool unlocked = sv_unlock_slot(0) == 0;
    if (ok && unlocked)
        sv_volume(0, 8); // 32 half-amplitude voices sum below one before frontend gain.
    return ok && unlocked;
}

static bool apply(const Event *event, RenderState *state)
{
    unsigned track;
    if (event->on) {
        unsigned voice = 0;
        while (voice < state->polyphony[event->part]
            && state->available[event->part][voice] > event->frame)
            ++voice;
        if (voice == state->polyphony[event->part])
            return false;
        track = state->tracks[event->part][voice];
        state->note_tracks[event->index] = track;
        state->available[event->part][voice] = UINT64_MAX;
    } else {
        track = state->note_tracks[event->index];
        unsigned voice = track % TRACKS_PER_PART;
        if (voice >= state->polyphony[event->part])
            return false;
        state->available[event->part][voice] = event->frame + state->release_frames[event->part];
    }
    return sv_send_event(0, (int)track, event->on ? (int)event->note - 11 : NOTECMD_NOTE_OFF,
               event->on ? (int)((event->velocity * 128u + 63) / 127 + 1) : 0,
               state->generators[event->part] + 1, 0, 0)
        == 0;
}

static bool render_frames(float *samples, uint64_t start, uint64_t end, uint32_t tick_rate)
{
    while (start < end) {
        unsigned count = end - start < BLOCK ? (unsigned)(end - start) : BLOCK;
        if (sv_audio_callback(
                samples + start * 2, (int)count, 0, (uint32_t)(start * tick_rate / RATE))
            < 0)
            return false;
        start += count;
    }
    return true;
}

bool boat_music_render(const BoatMusicPackage *package, unsigned mood, unsigned repeats,
    const char *sdk_library, float **samples, size_t *frames, BoatMusicRenderStats *stats,
    char *error, size_t error_capacity)
{
    if (!samples || !frames || !stats || !sdk_library || sdk_library[0] != '/'
        || !check_package(package, mood, repeats))
        return fail(error, error_capacity, "invalid renderer arguments or unvalidated music data");
    const BoatMusicMood *selection = &package->moods[mood];
    size_t note_count = (size_t)selection->note_count * repeats;
    Event *events = calloc(note_count * 2, sizeof(*events));
    RenderState state = { 0 };
    state.note_tracks = calloc(note_count, sizeof(*state.note_tracks));
    uint64_t program = tick_frame(package, (uint64_t)package->phrase_ticks * repeats);
    uint64_t total = program + TAIL;
    float *output = calloc((size_t)total * 2, sizeof(*output));
    if (!events || !state.note_tracks || !output) {
        free(events);
        free(state.note_tracks);
        free(output);
        return fail(error, error_capacity, "cannot allocate audition render buffers");
    }
    for (unsigned repeat = 0; repeat < repeats; ++repeat)
        for (unsigned n = 0; n < selection->note_count; ++n) {
            const BoatMusicNote *note = &package->notes[selection->first_note + n];
            unsigned index = repeat * selection->note_count + n;
            uint64_t tick = (uint64_t)repeat * package->phrase_ticks + note->tick;
            events[index * 2] = (Event) { .frame = tick_frame(package, tick),
                .index = index,
                .part = note->part,
                .note = note->note,
                .velocity = note->velocity,
                .on = true };
            events[index * 2 + 1] = (Event) { .frame = tick_frame(package, tick + note->duration),
                .index = index,
                .part = note->part,
                .note = note->note,
                .on = false };
        }
    qsort(events, note_count * 2, sizeof(*events), compare_events);
    bool loaded = sv_load_dll2(sdk_library) == 0;
    bool initialised = false, opened = false, ok = loaded;
    const char *reason = "cannot load the SunVox SDK library";
    if (ok) {
        int version = sv_init(NULL, RATE, 2,
            SV_INIT_FLAG_OFFLINE | SV_INIT_FLAG_AUDIO_FLOAT32 | SV_INIT_FLAG_ONE_THREAD
                | SV_INIT_FLAG_NO_DEBUG_OUTPUT);
        initialised = version >= 0;
        ok = initialised && version == 0x020104 && sv_get_sample_rate() == RATE;
        reason = "SunVox SDK version/rate mismatch or initialisation failed";
    }
    uint32_t tick_rate = ok ? sv_get_ticks_per_second() : 0;
    if (ok) {
        opened = sv_open_slot(0) == 0;
        ok = opened && tick_rate && prepare(package, mood, &state);
        reason = "cannot prepare the bounded instrument bank";
    }
    uint64_t position = 0;
    for (size_t event = 0; ok && event < note_count * 2; ++event) {
        ok = render_frames(output, position, events[event].frame, tick_rate);
        position = events[event].frame;
        if (ok)
            ok = sv_set_event_t(0, 1, 0) == 0 && apply(&events[event], &state);
        reason = "invalid polyphony schedule or SunVox event/render failure";
    }
    if (ok) {
        ok = render_frames(output, position, total, tick_rate);
        reason = "SunVox tail render failed";
    }
    BoatMusicRenderStats measured = { .sample_rate = RATE,
        .program_frames = (size_t)program,
        .tail_frames = TAIL,
        .note_on_count = (unsigned)note_count,
        .note_off_count = (unsigned)note_count };
    double square = 0, program_square = 0;
    if (ok) {
        for (uint64_t i = 0; i < total * 2; ++i) {
            if (!isfinite(output[i])) {
                ok = false;
                reason = "SunVox rendered a nonfinite sample";
                break;
            }
            double absolute = fabsf(output[i]);
            measured.peak = fmax(measured.peak, absolute);
            square += (double)output[i] * output[i];
            if (i < program * 2)
                program_square += (double)output[i] * output[i];
            else
                measured.tail_peak = fmax(measured.tail_peak, absolute);
            if (i >= (total - RATE / 10) * 2)
                measured.tail_end_peak = fmax(measured.tail_end_peak, absolute);
        }
        measured.rms = sqrt(square / (total * 2));
        measured.program_rms = sqrt(program_square / (program * 2));
        if (ok
            && (measured.peak >= 1 || measured.peak < .000001
                || measured.tail_end_peak >= .00001)) {
            ok = false;
            reason = "audition is clipped, silent or has an unretired tail";
        }
    }
    if (opened && sv_close_slot(0) != 0) {
        ok = false;
        reason = "SunVox slot cleanup failed";
    }
    if (initialised && sv_deinit() != 0) {
        ok = false;
        reason = "SunVox engine cleanup failed";
    }
    // The SDK loader may retain a handle even when an expected export is missing.
    sv_unload_dll();
    free(events);
    free(state.note_tracks);
    if (!ok) {
        free(output);
        return fail(error, error_capacity, reason);
    }
    *samples = output;
    *frames = (size_t)total;
    *stats = measured;
    if (error && error_capacity)
        error[0] = '\0';
    return true;
}

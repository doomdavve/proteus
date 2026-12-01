#include "tools/music_am1_render.h"
#include "tools/music_sunvox_graph.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sunvox.h>

enum {
    RATE = BOAT_MUSIC_SUNVOX_SAMPLE_RATE,
    TAIL = RATE * 5 / 2,
    BLOCK = 512,
    TRACKS_PER_PART = BOAT_MUSIC_SUNVOX_TRACKS_PER_PART
};

typedef struct {
    uint64_t frame;
    unsigned index, part, note, velocity;
    bool on;
} Event;

typedef struct {
    BoatMusicSunvoxSlotGraph graph;
    uint64_t available[BOAT_MUSIC_PARTS_MAX][TRACKS_PER_PART];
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

static bool apply(const Event *event, RenderState *state)
{
    unsigned track;
    if (event->on) {
        unsigned voice = 0;
        while (voice < state->graph.polyphony[event->part]
            && state->available[event->part][voice] > event->frame)
            ++voice;
        if (voice == state->graph.polyphony[event->part])
            return false;
        track = voice;
        state->note_tracks[event->index] = track;
        state->available[event->part][voice] = UINT64_MAX;
    } else {
        track = state->note_tracks[event->index];
        if (track >= state->graph.polyphony[event->part])
            return false;
        state->available[event->part][track]
            = event->frame + state->graph.release_frames[event->part];
    }
    return boat_music_sunvox_send_note(
        0, &state->graph, event->part, track, event->note, event->velocity, event->on);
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
    uint32_t tick_rate = 0;
    bool loaded = boat_music_sunvox_load(sdk_library,
        SV_INIT_FLAG_OFFLINE | SV_INIT_FLAG_AUDIO_FLOAT32 | SV_INIT_FLAG_ONE_THREAD
            | SV_INIT_FLAG_NO_DEBUG_OUTPUT,
        &tick_rate, error, error_capacity);
    bool opened = false, ok = loaded;
    const char *reason = error && error[0] ? error : "cannot load the SunVox SDK library";
    if (ok) {
        opened = sv_open_slot(0) == 0;
        ok = opened && boat_music_sunvox_prepare_slot(0, package, mood, false, NULL, &state.graph);
        reason = "cannot prepare the bounded instrument bank";
    }
    uint64_t position = 0;
    for (size_t event = 0; ok && event < note_count * 2; ++event) {
        ok = render_frames(output, position, events[event].frame, tick_rate);
        position = events[event].frame;
        if (ok)
            ok = apply(&events[event], &state);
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
    if (loaded)
        boat_music_sunvox_unload();
    free(events);
    free(state.note_tracks);
    if (!ok) {
        free(output);
        return loaded ? fail(error, error_capacity, reason) : false;
    }
    *samples = output;
    *frames = (size_t)total;
    *stats = measured;
    if (error && error_capacity)
        error[0] = '\0';
    return true;
}

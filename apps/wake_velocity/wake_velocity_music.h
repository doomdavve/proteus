#ifndef PROTEUS_WAKE_VELOCITY_MUSIC_H
#define PROTEUS_WAKE_VELOCITY_MUSIC_H

// Game-side soundtrack player: live adaptive SunVox music as a source on the session's playback
// device.
#include "core/boat_location.h"
#include "platform/sdl_audio.h"
#include "plugins/boat_music_context.h"
#include "plugins/boat_music_data.h"
#include "wake_velocity/boat_music_select.h"
#include "wake_velocity/wake_velocity_music_controller.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    WakeMusicController controller;
    bool initialized;
    bool no_audio;
    unsigned reported_failures; // Of controller.load_failures.
    const ProteusSdlAudio *device;
    ProteusSdlAudioSource adaptive; // Added when a cue first plays.
    bool adaptive_failed;
} WakeMusic;

// DEVICE may be closed (silence) and must outlive MUSIC, which must stay at one address.
void wake_music_init(
    WakeMusic *music, const ProteusSdlAudio *device, unsigned user_choice, bool no_audio);
void wake_music_close(WakeMusic *music);

// The bundled cue for when neither a session nor a room has one, or the chosen fixed track; set it
// after those.
void wake_music_set_default_music(WakeMusic *music, const BoatPluginMusic *default_music);
void wake_music_set_session_music(
    WakeMusic *music, const BoatPluginMusic *session_music, uint64_t owner_epoch, bool is_undo);
// Room-owned cue hook (ready for AM3.4 room music metadata). Room music overrides session music
// when non-NULL and falls back cleanly when removed (NULL).
void wake_music_set_room_music(WakeMusic *music, const BoatPluginMusic *room_music);
void wake_music_note_reload_failure(WakeMusic *music);
bool wake_music_consume_objective(
    WakeMusic *music, const BoatPluginObjective *objective, unsigned owner_revision);

BoatMusicSelectDecision wake_music_update(
    WakeMusic *music, const BoatMusicContext *context, double dt_seconds);

BoatMusicContext wake_music_build_context(BoatLocationId location_id, BoatVec2 boat_pos,
    float water_speed, float planing, float wave_spray, float engine_response, bool voyage_exposed,
    bool work_mode, bool course_mode, bool course_racing, bool room_race, bool room_racing,
    bool room_deathmatch, bool paused, bool focused);

#endif

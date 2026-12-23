#include "wake_velocity/wake_velocity_xm.h"

#include "audio/xm_audio.h"
#include "platform/boat_assets.h"
#include "wake_velocity/boat_music.h"

#include "raylib.h"

static struct {
    Music stream;
    bool ready, paused, failed; // Failed: warned once, then silent until closed.
    unsigned track;
} xm;

static void stop(void)
{
    if (xm.ready) {
        StopMusicStream(xm.stream);
        UnloadMusicStream(xm.stream);
    }
    xm.stream = (Music) { 0 };
    xm.ready = xm.paused = false;
}

static bool start(unsigned id, bool verbose)
{
    const BoatMusic *track = boat_music(id);
    char path[4096];
    if (!track->asset || !boat_asset_path(path, sizeof(path), track->asset)) {
        TraceLog(LOG_WARNING, "Boating background music asset could not be located");
        return false;
    }
    if (!IsAudioDeviceReady()) {
        SetTraceLogLevel(verbose ? LOG_INFO : LOG_WARNING);
        InitAudioDevice(); // Warns itself.
        if (!IsAudioDeviceReady())
            return false;
    }
    xm.stream = LoadMusicStream(path);
    xm.ready = IsMusicValid(xm.stream);
    if (!xm.ready || !xm_music_start_at(&xm.stream, path, 0)) {
        TraceLog(LOG_WARNING, "Boating background music could not be loaded");
        stop();
        return false;
    }
    xm.stream.looping = true;
    xm.track = id;
    SetMusicVolume(xm.stream, track->volume);
    PlayMusicStream(xm.stream);
    return true;
}

void wake_xm_play(unsigned track, bool verbose)
{
    if (xm.failed)
        return;
    if (!xm.ready || xm.track != track) {
        stop();
        if (!start(track, verbose)) {
            xm.failed = true;
            return;
        }
    }
    if (xm.paused)
        ResumeMusicStream(xm.stream);
    xm.paused = false;
    UpdateMusicStream(xm.stream);
}

void wake_xm_pause(void)
{
    if (xm.ready && !xm.paused)
        PauseMusicStream(xm.stream);
    xm.paused = xm.ready;
}

void wake_xm_close(void)
{
    stop();
    if (IsAudioDeviceReady())
        CloseAudioDevice();
    xm.failed = false;
}

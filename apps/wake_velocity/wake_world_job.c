#include "wake_velocity/wake_world_job.h"

#include "scenery/boat_world_write.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

enum { SHOTS = 128, STACK = 8 << 20 }; // As much stack as the main thread has.

struct WakeWorldJob {
    WorldStyle style;
    uint32_t seed;
    SDL_Thread *thread;
    SDL_AtomicInt stop, done;
    SDL_Mutex *lock; // Of the shots.
    WakeShot *shots[SHOTS];
    unsigned first, count;
    // The thread's until it is done.
    WakeWorldResult result;
    unsigned char *bytes;
    size_t size;
};

static bool progress(void *context, WorldMakeStep step, double done)
{
    WakeWorldJob *job = context;
    (void)step;
    (void)done;
    return !SDL_GetAtomicInt(&job->stop);
}

static void watch(void *context, const WorldGlimpse *glimpse)
{
    WakeWorldJob *job = context;
    WakeShot *shot = wake_shot_take(glimpse);
    if (!shot)
        return;
    SDL_LockMutex(job->lock);
    if (job->count < SHOTS) {
        job->shots[(job->first + job->count++) % SHOTS] = shot;
        shot = NULL;
    }
    SDL_UnlockMutex(job->lock);
    wake_shot_free(shot);
}

static WorldInspection inspect(void *context, const MadeWorld *made)
{
    WakeWorldJob *job = context;
    BoatWorldPackFailure failure;
    job->bytes = boat_world_write_checked(made, &job->size, &failure);
    return job->bytes                             ? INSPECT_KEEP
        : failure.stage == BOAT_WORLD_PACK_MEMORY ? INSPECT_NO_MEMORY
                                                  : INSPECT_REFUSE;
}

static int SDLCALL work(void *context)
{
    WakeWorldJob *job = context;
    const WorldOrder order = { .style = &job->style,
        .seed = job->seed,
        .progress = progress,
        .inspect = inspect,
        .watch = watch,
        .context = job };
    MadeWorld *made = NULL;
    const WorldMakeStatus status = world_make(&order, &made);
    world_made_free(made);
    job->result = status == MAKE_DONE ? WAKE_WORLD_MADE
        : status == MAKE_STOPPED      ? WAKE_WORLD_STOPPED
        : status == MAKE_NO_WORLD     ? WAKE_WORLD_NONE
                                      : WAKE_WORLD_FAILED;
    SDL_SetAtomicInt(&job->done, 1);
    return 0;
}

bool wake_world_job_available(void) { return true; }

WakeWorldJob *wake_world_job_start(uint32_t seed, StyleMountains mountains, StyleVillages villages)
{
    WakeWorldJob *job = calloc(1, sizeof(*job));
    if (!job)
        return NULL;
    job->seed = seed;
    job->style = world_style_choose(&world_style_lofoten, mountains, villages);
    job->lock = SDL_CreateMutex();
    SDL_PropertiesID options = SDL_CreateProperties();
    const SDL_ThreadFunction function = work;
    void *entry; // ISO C has no cast between the two.
    memcpy(&entry, &function, sizeof(entry));
    if (job->lock && options) {
        SDL_SetPointerProperty(options, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, entry);
        SDL_SetStringProperty(options, SDL_PROP_THREAD_CREATE_NAME_STRING, "World");
        SDL_SetPointerProperty(options, SDL_PROP_THREAD_CREATE_USERDATA_POINTER, job);
        SDL_SetNumberProperty(options, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, STACK);
        job->thread = SDL_CreateThreadWithProperties(options);
    }
    SDL_DestroyProperties(options);
    if (!job->thread) {
        wake_world_job_close(job);
        return NULL;
    }
    return job;
}

WakeShot *wake_world_job_shot(WakeWorldJob *job)
{
    WakeShot *shot = NULL;
    SDL_LockMutex(job->lock);
    if (job->count) {
        shot = job->shots[job->first];
        job->first = (job->first + 1) % SHOTS;
        --job->count;
    }
    SDL_UnlockMutex(job->lock);
    return shot;
}

bool wake_world_job_done(WakeWorldJob *job) { return SDL_GetAtomicInt(&job->done) != 0; }

void wake_world_job_wait(WakeWorldJob *job)
{
    SDL_WaitThread(job->thread, NULL);
    job->thread = NULL;
}

void wake_world_job_stop(WakeWorldJob *job) { SDL_SetAtomicInt(&job->stop, 1); }

WakeWorldResult wake_world_job_result(WakeWorldJob *job, const void **bytes, size_t *size)
{
    *bytes = job->result == WAKE_WORLD_MADE ? job->bytes : NULL;
    *size = *bytes ? job->size : 0;
    return job->result;
}

void wake_world_job_close(WakeWorldJob *job)
{
    if (!job)
        return;
    wake_world_job_stop(job);
    if (job->thread)
        wake_world_job_wait(job);
    while (job->count)
        wake_shot_free(wake_world_job_shot(job));
    SDL_DestroyMutex(job->lock);
    free(job->bytes);
    free(job);
}

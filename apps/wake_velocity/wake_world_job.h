#ifndef WAKE_WORLD_JOB_H
#define WAKE_WORLD_JOB_H

// Makes a world on a thread of its own while the title goes on drawing. Nothing may open or leave
// a world until the job is finished: its last step tries the new one on the core's own tables.
#include "wake_velocity/wake_world_film.h"
#include "worldgen/world_style.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct WakeWorldJob WakeWorldJob;
typedef enum {
    WAKE_WORLD_MADE,
    WAKE_WORLD_STOPPED,
    WAKE_WORLD_NONE, // No candidate of this seed gave a world.
    WAKE_WORLD_FAILED // Out of memory.
} WakeWorldResult;

bool wake_world_job_available(void); // False in the browser, which has no threads.
WakeWorldJob *wake_world_job_start(
    uint32_t seed, StyleMountains mountains, StyleVillages villages); // NULL on failure.
WakeShot *wake_world_job_shot(WakeWorldJob *job); // The next one, now the caller's, or NULL.
bool wake_world_job_done(WakeWorldJob *job);
void wake_world_job_wait(WakeWorldJob *job); // Until it is done, for captures and tests.
void wake_world_job_stop(WakeWorldJob *job); // Asks. It ends with its current step.
// Of a job that is done. The pack's BYTES stay the job's and are NULL unless it was made.
WakeWorldResult wake_world_job_result(WakeWorldJob *job, const void **bytes, size_t *size);
void wake_world_job_close(WakeWorldJob *job); // Stops it and waits. Accepts NULL.

#endif

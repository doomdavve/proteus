#include "wake_velocity/wake_world_job.h"

// The page is built without threads, and making a world would freeze it for many seconds.
bool wake_world_job_available(void) { return false; }

WakeWorldJob *wake_world_job_start(uint32_t seed, StyleMountains mountains, StyleVillages villages)
{
    (void)seed;
    (void)mountains;
    (void)villages;
    return NULL;
}

WakeShot *wake_world_job_shot(WakeWorldJob *job)
{
    (void)job;
    return NULL;
}
bool wake_world_job_done(WakeWorldJob *job)
{
    (void)job;
    return true;
}
void wake_world_job_wait(WakeWorldJob *job) { (void)job; }
void wake_world_job_stop(WakeWorldJob *job) { (void)job; }
WakeWorldResult wake_world_job_result(WakeWorldJob *job, const void **bytes, size_t *size)
{
    (void)job;
    *bytes = NULL;
    *size = 0;
    return WAKE_WORLD_FAILED;
}
void wake_world_job_close(WakeWorldJob *job) { (void)job; }

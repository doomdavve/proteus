#include "wake_velocity/wake_cpu_mirror.h"

bool wake_cpu_mirror_update(WakeCpuMirror *mirror, const BoatViewState *view,
    const BoatPresentation *presentation, const BoatWorld *world, const BoatRivals *rivals)
{
    GpuSdlRearviewKey key = {
        .location = world->definition,
        .generation = boat_map_generation(world->definition->map),
        .daylight = mirror->view.daylight,
        .hour = mirror->view.hour,
        .hour_set = mirror->view.hour_set,
        .time = view->time,
    };
    if (!gpu_sdl_rearview_should_update(&mirror->cache, &key))
        return true;
    BoatCamera camera = { .rear_view = true };
    if (!boat_draw_scene(&mirror->renderer, &mirror->view, mirror->pixels, GPU_SDL_REARVIEW_WIDTH,
            GPU_SDL_REARVIEW_HEIGHT, view, presentation, world, camera, rivals, NULL, NULL, 0))
        return false;
    gpu_sdl_rearview_record_sample(&mirror->cache, &key);
    return true;
}

BoatImage wake_cpu_mirror_image(WakeCpuMirror *mirror)
{
    return (BoatImage) {
        .width = GPU_SDL_REARVIEW_WIDTH,
        .height = GPU_SDL_REARVIEW_HEIGHT,
        .pixels = (uint8_t *)mirror->pixels,
    };
}

void wake_cpu_mirror_destroy(WakeCpuMirror *mirror)
{
    boat_cpu_view_destroy(&mirror->view);
    renderer3d_destroy(&mirror->renderer);
    *mirror = (WakeCpuMirror) { 0 };
}

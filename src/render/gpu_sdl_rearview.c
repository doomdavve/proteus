#include "render/gpu_sdl_rearview.h"

#include "core/boat_generated_world.h"
#include "render/boat_archipelago_view.h"
#include "render/boat_cast_view.h"
#include "render/gpu_sdl_internal.h"
#include "render/waterfront_lighting.h"

#include <stdlib.h>

struct GpuSdlRearview {
    GpuSdlDevice *device;
    SDL_GPUTexture *color_tex;
    SDL_GPUTexture *depth_tex;
    SDL_GPUTexture *scene_depth_tex;
    GpuSdlTexture color_view;
    GpuSdlRearviewCache cache;
};

bool gpu_sdl_rearview_should_update(const GpuSdlRearviewCache *cache, const GpuSdlRearviewKey *key)
{
    if (!cache || !key) {
        return false;
    }
    if (!cache->sampled) {
        return true;
    }
    if (cache->location != key->location || cache->generation != key->generation
        || cache->daylight != key->daylight || cache->hour != key->hour
        || cache->hour_set != key->hour_set) {
        return true;
    }
    if (key->time < cache->sampled_time) {
        return true;
    }
    return !(key->time - cache->sampled_time + 1e-9 < 1.0 / (double)GPU_SDL_REARVIEW_HZ);
}

void gpu_sdl_rearview_record_sample(GpuSdlRearviewCache *cache, const GpuSdlRearviewKey *key)
{
    if (!cache || !key) {
        return;
    }
    cache->sampled = true;
    cache->location = key->location;
    cache->generation = key->generation;
    cache->daylight = key->daylight;
    cache->hour = key->hour;
    cache->hour_set = key->hour_set;
    cache->sampled_time = key->time;
}

GpuSdlRearview *gpu_sdl_rearview_create(GpuSdlDevice *device)
{
    if (!device || !device->gpu) {
        return NULL;
    }
    GpuSdlRearview *rv = calloc(1, sizeof(*rv));
    if (!rv) {
        return NULL;
    }
    rv->device = device;

    SDL_GPUTextureCreateInfo col_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = device->color_format,
        .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
        .width = GPU_SDL_REARVIEW_WIDTH,
        .height = GPU_SDL_REARVIEW_HEIGHT,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    rv->color_tex = SDL_CreateGPUTexture(device->gpu, &col_info);
    if (!rv->color_tex) {
        gpu_sdl_device_set_error(device, "create rearview color target");
        gpu_sdl_rearview_destroy(rv);
        return NULL;
    }

    SDL_GPUTextureUsageFlags dep_usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    if (device->scene_depth_supported) {
        dep_usage |= SDL_GPU_TEXTUREUSAGE_SAMPLER;
    }
    SDL_GPUTextureCreateInfo dep_info = {
        .type = SDL_GPU_TEXTURETYPE_2D,
        .format = device->depth_format,
        .usage = dep_usage,
        .width = GPU_SDL_REARVIEW_WIDTH,
        .height = GPU_SDL_REARVIEW_HEIGHT,
        .layer_count_or_depth = 1,
        .num_levels = 1,
        .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    rv->depth_tex = SDL_CreateGPUTexture(device->gpu, &dep_info);
    if (!rv->depth_tex) {
        gpu_sdl_device_set_error(device, "create rearview depth target");
        gpu_sdl_rearview_destroy(rv);
        return NULL;
    }

    if (device->scene_depth_supported) {
        SDL_GPUTextureCreateInfo sd_info = {
            .type = SDL_GPU_TEXTURETYPE_2D,
            .format = device->depth_format,
            .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
            .width = GPU_SDL_REARVIEW_WIDTH,
            .height = GPU_SDL_REARVIEW_HEIGHT,
            .layer_count_or_depth = 1,
            .num_levels = 1,
            .sample_count = SDL_GPU_SAMPLECOUNT_1,
        };
        rv->scene_depth_tex = SDL_CreateGPUTexture(device->gpu, &sd_info);
        if (!rv->scene_depth_tex) {
            gpu_sdl_device_set_error(device, "create rearview scene depth target");
            gpu_sdl_rearview_destroy(rv);
            return NULL;
        }
    }

    rv->color_view = (GpuSdlTexture) {
        .texture = rv->color_tex,
        .width = GPU_SDL_REARVIEW_WIDTH,
        .height = GPU_SDL_REARVIEW_HEIGHT,
        .repeat = false,
        .rgba32f = false,
    };
    return rv;
}

void gpu_sdl_rearview_destroy(GpuSdlRearview *rearview)
{
    if (!rearview) {
        return;
    }
    GpuSdlDevice *dev = rearview->device;
    if (dev && dev->gpu) {
        if (rearview->scene_depth_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, rearview->scene_depth_tex);
        }
        if (rearview->depth_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, rearview->depth_tex);
        }
        if (rearview->color_tex) {
            SDL_ReleaseGPUTexture(dev->gpu, rearview->color_tex);
        }
    }
    free(rearview);
}

void gpu_sdl_rearview_invalidate(GpuSdlRearview *rearview)
{
    if (rearview) {
        rearview->cache = (GpuSdlRearviewCache) { 0 };
    }
}

bool gpu_sdl_rearview_sampled(const GpuSdlRearview *rearview)
{
    return rearview != NULL && rearview->cache.sampled;
}

const GpuSdlTexture *gpu_sdl_rearview_texture(const GpuSdlRearview *rearview)
{
    if (!rearview || !rearview->cache.sampled || !rearview->color_tex) {
        return NULL;
    }
    return &rearview->color_view;
}

bool gpu_sdl_rearview_render_frame(GpuSdlRearview *rearview, GpuSdlScene *scene,
    const WaterfrontSceneFrame *rear_frame, const Mesh3D *water_mesh, const GpuSdlRearviewKey *key,
    bool *out_rendered)
{
    if (out_rendered) {
        *out_rendered = false;
    }
    if (!rearview || !scene || !rear_frame || !key || !rearview->color_tex
        || !rearview->depth_tex) {
        return false;
    }
    if (!gpu_sdl_rearview_should_update(&rearview->cache, key)) {
        return true;
    }
    // Rearview always renders 112x40 RGBA8 directly: supersampled=0, hdr=0, emissive_hdr=0.
    GpuSdlRenderTarget target = {
        .color_tex = rearview->color_tex,
        .depth_tex = rearview->depth_tex,
        .scene_depth_tex = rearview->scene_depth_tex,
        .width = GPU_SDL_REARVIEW_WIDTH,
        .height = GPU_SDL_REARVIEW_HEIGHT,
        .is_hdr = false,
        .emissive_hdr = false,
        .detail_scale = 1.0f,
    };
    if (!gpu_sdl_scene_render_target(scene, rear_frame, water_mesh, &target, NULL)) {
        return false;
    }
    gpu_sdl_rearview_record_sample(&rearview->cache, key);
    if (out_rendered) {
        *out_rendered = true;
    }
    return true;
}

bool gpu_sdl_rearview_update(GpuSdlRearview *rearview, GpuSdlScene *scene,
    const BoatViewState *view, const BoatPresentation *presentation, const BoatWorld *world,
    const BoatRivals *rivals, const Mesh3D *water_mesh, float daylight, float hour, bool hour_set,
    bool *out_rendered)
{
    if (out_rendered) {
        *out_rendered = false;
    }
    if (!rearview || !scene || !view || !presentation || !world || !world->definition) {
        return false;
    }
    GpuSdlRearviewKey key = {
        .location = world->definition,
        .generation = boat_map_generation(world->definition->map),
        .daylight = daylight,
        .hour = hour,
        .hour_set = hour_set,
        .time = view->time,
    };
    if (!gpu_sdl_rearview_should_update(&rearview->cache, &key)) {
        return true;
    }

    static WaterfrontSceneFrame rear_frame;
    BoatCamera camera = { .rear_view = true };
    boat_scene_frame(view, presentation, world, camera, &rear_frame);

    float clock_hour = 0.0f;
    double glitter_seconds = 0.0;
    bool cycle_hour = !hour_set && boat_view_lighting_clock(view, &clock_hour, &glitter_seconds);
    if (cycle_hour) {
        rear_frame.glitter_time = glitter_seconds;
        rear_frame.glitter_time_set = true;
    }
    if (hour_set && waterfront_lighting_hour(hour, &rear_frame.lighting)) {
        // Explicit hour applied.
    } else if (cycle_hour && waterfront_lighting_hour(clock_hour, &rear_frame.lighting)) {
        // Simulation lighting clock applied.
    } else {
        rear_frame.lighting = waterfront_lighting(daylight);
    }
    const BoatGeneratedWorld *generated = boat_generated_world(world->definition->map);
    if (generated) {
        boat_archipelago_lanterns_evaluate(generated, view->time, &rear_frame);
        boat_archipelago_windows_evaluate(generated, &rear_frame);
        boat_archipelago_rorbu_windows_evaluate(generated, &rear_frame);
    }
    boat_cast_glow(&rear_frame);
    boat_scene_rivals(rivals, world, view->time, &rear_frame);
    return gpu_sdl_rearview_render_frame(
        rearview, scene, &rear_frame, water_mesh, &key, out_rendered);
}

bool gpu_sdl_rearview_readback(GpuSdlRearview *rearview, BoatImage *out_image)
{
    if (!rearview || !rearview->device || !rearview->color_tex || !out_image) {
        return false;
    }
    return gpu_sdl_device_readback_texture(rearview->device, rearview->color_tex,
        GPU_SDL_REARVIEW_WIDTH, GPU_SDL_REARVIEW_HEIGHT, out_image);
}

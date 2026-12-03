#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#define SOKOL_IMPL
#include "sokol_log.h"
#include "tools/raylib_exit_probe/probe.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#import <QuartzCore/CAMetalLayer.h>
#endif

static SDL_Window *window;
static sg_environment environment;
#ifndef __EMSCRIPTEN__
static CAMetalLayer *layer;
#endif
static bool finished;

static void fail(void)
{
    fprintf(stderr, "SDL proof setup failed: %s\n", SDL_GetError());
    exit(EXIT_FAILURE);
}
static void frame(void)
{
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT && !finished)
            exit(EXIT_FAILURE);
    }
    sg_swapchain sc = { .color_format = environment.defaults.color_format,
        .depth_format = SG_PIXELFORMAT_NONE,
        .sample_count = 1 };
    if (!SDL_GetWindowSizeInPixels(window, &sc.width, &sc.height))
        fail();
#ifndef __EMSCRIPTEN__
    id<CAMetalDrawable> drawable = [layer nextDrawable];
    if (!drawable)
        fail();
    sc.width = (int)drawable.texture.width;
    sc.height = (int)drawable.texture.height;
    sc.metal.current_drawable = (__bridge const void *)drawable;
#endif
    finished = probe_frame(sc);
#ifdef __EMSCRIPTEN__
    if (!SDL_GL_SwapWindow(window))
        fail();
    if (finished)
        emscripten_cancel_main_loop();
#endif
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!SDL_Init(SDL_INIT_VIDEO))
        fail();
    environment.defaults.depth_format = SG_PIXELFORMAT_NONE;
    environment.defaults.sample_count = 1;
#ifdef __EMSCRIPTEN__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    window = SDL_CreateWindow("RE1.3 SDL3", WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_OPENGL);
    if (!window || !SDL_GL_CreateContext(window))
        fail();
    environment.defaults.color_format = SG_PIXELFORMAT_RGBA8;
    probe_init(environment);
    emscripten_set_main_loop(frame, 0, true);
#else
    @autoreleasepool {
        window = SDL_CreateWindow("RE1.3 SDL3", WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_METAL);
        if (!window)
            fail();
        SDL_MetalView view = SDL_Metal_CreateView(window);
        if (!view)
            fail();
        layer = (__bridge CAMetalLayer *)SDL_Metal_GetLayer(view);
        layer.device = MTLCreateSystemDefaultDevice();
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        environment.metal.device = (__bridge const void *)layer.device;
        environment.defaults.color_format = SG_PIXELFORMAT_BGRA8;
        probe_init(environment);
        while (!finished) {
            @autoreleasepool {
                frame();
            }
        }
        sg_shutdown();
        layer = nil;
        SDL_Metal_DestroyView(view);
        SDL_DestroyWindow(window);
        SDL_Quit();
    }
#endif
    return 0;
}

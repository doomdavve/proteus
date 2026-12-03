#include "probe.h"
#include "probe.glsl.h"
#include "sokol_log.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#include <emscripten.h>
#else
#import <Metal/Metal.h>
#endif

enum { SCENE_W = 16, SCENE_H = 8, CAP_W = 64, CAP_H = 32, STRIDE = 4 * CAP_W };
typedef struct {
    sg_image image;
    sg_view attachment, texture;
} Target;
typedef struct {
    sg_view source;
    sg_sampler nearest;
    sg_buffer uploaded_quad, rendered_quad, halves, whole;
    sg_shader textured, resolve;
    Target scene[2], capture;
    sg_pipeline instance_pipeline[2], resolve_pipeline, presentation;
    bool hdr;
    int mode;
} Proof;
static Proof proof;

static void fail(const char *message)
{
    fprintf(stderr, "RE13 FAIL %s %s\n", PROBE_HOST, message);
    exit(EXIT_FAILURE);
}

static Target target(int width, int height, sg_pixel_format format)
{
    Target t = { 0 };
    t.image = sg_make_image(&(sg_image_desc) { .usage.color_attachment = true,
        .width = width,
        .height = height,
        .pixel_format = format,
        .sample_count = 1 });
    t.texture = sg_make_view(&(sg_view_desc) { .texture.image = t.image });
    t.attachment = sg_make_view(&(sg_view_desc) { .color_attachment.image = t.image });
    return t;
}

static sg_buffer quad(float top_uv)
{
    float bottom_uv = 1.0f - top_uv;
    float vertices[][4] = {
        { -1, 1, 0, top_uv },
        { -1, -1, 0, bottom_uv },
        { 1, 1, 1, top_uv },
        { 1, -1, 1, bottom_uv },
    };
    return sg_make_buffer(&(sg_buffer_desc) { .data = SG_RANGE(vertices) });
}
static sg_pipeline pipeline(sg_shader shader, sg_pixel_format format, bool add)
{
    sg_pipeline_desc desc = { .shader = shader,
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
        .sample_count = 1,
        .depth.pixel_format = SG_PIXELFORMAT_NONE,
        .layout = { .attrs = { [ATTR_textured_position] = { .format = SG_VERTEXFORMAT_FLOAT2 },
                        [ATTR_textured_texcoord] = { .format = SG_VERTEXFORMAT_FLOAT2 },
                        [ATTR_textured_scale_offset]
                        = { .buffer_index = 1, .format = SG_VERTEXFORMAT_FLOAT2 } },
            .buffers[1].step_func = SG_VERTEXSTEP_PER_INSTANCE },
        .colors[0] = { .pixel_format = format,
            .blend = { .enabled = add,
                .src_factor_rgb = SG_BLENDFACTOR_ONE,
                .dst_factor_rgb = SG_BLENDFACTOR_ONE } } };
    sg_pipeline result = sg_make_pipeline(&desc);
    if (sg_query_pipeline_state(result) != SG_RESOURCESTATE_VALID)
        fail("pipeline creation");
    return result;
}

void probe_init(sg_environment environment)
{
    sg_setup(&(sg_desc) { .environment = environment, .logger.func = slog_func });
    sg_backend backend = sg_query_backend();
#ifdef __EMSCRIPTEN__
    if (backend != SG_BACKEND_GLES3)
        fail("expected WebGL2");
    const char *device = emscripten_run_script_string(
        "(()=>{const g=Module.canvas.getContext('webgl2');"
        "const e=g.getExtension('WEBGL_debug_renderer_info');"
        "return g.getParameter(e?e.UNMASKED_RENDERER_WEBGL:g.RENDERER)})()");
    printf("backend=WebGL2 version=%s device=%s\n", (const char *)glGetString(GL_VERSION), device);
#else
    if (backend != SG_BACKEND_METAL_MACOS)
        fail("expected macOS Metal");
    id<MTLDevice> device = (__bridge id<MTLDevice>)sg_mtl_device();
    printf("backend=Metal device=%s\n", device.name.UTF8String);
#endif
    sg_pixelformat_info fp = sg_query_pixelformat(SG_PIXELFORMAT_RGBA16F);
    proof.hdr = fp.sample && fp.render && fp.blend;
    printf("rgba16f sample=%d render=%d blend=%d\n", fp.sample, fp.render, fp.blend);
    static const uint8_t pattern[]
        = { 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255 };
    sg_image image = sg_make_image(&(sg_image_desc) {
        .width = 2, .height = 2, .pixel_format = SG_PIXELFORMAT_RGBA8, .data = SG_RANGE(pattern) });
    proof.source = sg_make_view(&(sg_view_desc) { .texture.image = image });
    proof.nearest = sg_make_sampler(
        &(sg_sampler_desc) { .mag_filter = SG_FILTER_NEAREST, .min_filter = SG_FILTER_NEAREST });
    proof.uploaded_quad = quad(0);
    proof.rendered_quad = quad(sg_query_features().origin_top_left ? 0 : 1);
    const float halves[][2] = { { 0.5f, -0.5f }, { 0.5f, 0.5f } }, whole[] = { 1, 0 };
    proof.halves = sg_make_buffer(&(sg_buffer_desc) { .data = SG_RANGE(halves) });
    proof.whole = sg_make_buffer(&(sg_buffer_desc) { .data = SG_RANGE(whole) });
    proof.textured = sg_make_shader(textured_shader_desc(backend));
    proof.resolve = sg_make_shader(resolve_shader_desc(backend));
    for (int mode = 0; mode < (proof.hdr ? 2 : 1); ++mode) {
        sg_pixel_format format = mode ? SG_PIXELFORMAT_RGBA16F : SG_PIXELFORMAT_RGBA8;
        proof.scene[mode] = target(SCENE_W, SCENE_H, format);
        proof.instance_pipeline[mode] = pipeline(proof.textured, format, true);
    }
    proof.capture = target(CAP_W, CAP_H, SG_PIXELFORMAT_RGBA8);
    proof.resolve_pipeline = pipeline(proof.resolve, SG_PIXELFORMAT_RGBA8, false);
    proof.presentation = pipeline(proof.textured, environment.defaults.color_format, false);
}

static void draw(sg_pipeline pipe, sg_buffer quad_buffer, sg_view texture, bool two_instances)
{
    sg_apply_pipeline(pipe);
    sg_apply_bindings(&(sg_bindings) {
        .vertex_buffers = { quad_buffer, two_instances ? proof.halves : proof.whole },
        .views[VIEW_tex] = texture,
        .samplers[SMP_smp] = proof.nearest });
    sg_draw(0, 4, two_instances ? 2 : 1);
    sg_end_pass();
}
static void read_pixels(uint8_t pixels[CAP_H][STRIDE])
{
#ifdef __EMSCRIPTEN__
    sg_gl_image_info image = sg_gl_query_image_info(proof.capture.image);
    GLint saved_fbo;
    GLuint fbo;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &saved_fbo);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(
        GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, image.tex[image.active_slot], 0);
    if (glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        fail("readback framebuffer");
    uint8_t bottom_up[CAP_H][STRIDE];
    glReadPixels(0, 0, CAP_W, CAP_H, GL_RGBA, GL_UNSIGNED_BYTE, bottom_up);
    if (glGetError() != GL_NO_ERROR)
        fail("glReadPixels");
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)saved_fbo);
    glDeleteFramebuffers(1, &fbo);
    for (int y = 0; y < CAP_H; ++y)
        memcpy(pixels[y], bottom_up[CAP_H - 1 - y], STRIDE);
#else
    sg_mtl_image_info image = sg_mtl_query_image_info(proof.capture.image);
    id<MTLTexture> tex = (__bridge id<MTLTexture>)image.tex[image.active_slot];
    id<MTLCommandQueue> queue = (__bridge id<MTLCommandQueue>)sg_mtl_command_queue();
    id<MTLBuffer> buffer =
        [queue.device newBufferWithLength:CAP_H * STRIDE options:MTLResourceStorageModeShared];
    id<MTLCommandBuffer> command = [queue commandBuffer];
    id<MTLBlitCommandEncoder> blit = [command blitCommandEncoder];
    [blit copyFromTexture:tex
                     sourceSlice:0
                     sourceLevel:0
                    sourceOrigin:MTLOriginMake(0, 0, 0)
                      sourceSize:MTLSizeMake(CAP_W, CAP_H, 1)
                        toBuffer:buffer
               destinationOffset:0
          destinationBytesPerRow:STRIDE
        destinationBytesPerImage:CAP_H * STRIDE];
    [blit endEncoding];
    [command commit];
    [command waitUntilCompleted];
    if (command.status != MTLCommandBufferStatusCompleted || !buffer)
        fail("Metal blit");
    memcpy(pixels, buffer.contents, CAP_H * STRIDE);
#endif
}

static uint32_t verify_capture(void)
{
    uint8_t pixels[CAP_H][STRIDE];
    read_pixels(pixels);
    uint32_t hash = UINT32_C(2166136261);
    // Each half contains the whole 2x2 texture. Check every nearest-filter block,
    // including pixels on both sides of each interior edge, in top-left row order.
    static const int channels[][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 1, 0 } };
    for (int y = 0; y < CAP_H; ++y) {
        for (int x = 0; x < CAP_W; ++x) {
            int tile = (y >= CAP_H / 2 ? 2 : 0) + (x / (CAP_W / 4)) % 2;
            for (int c = 0; c < 4; ++c) {
                int expected = c == 3 ? 255 : channels[tile][c] ? (proof.mode ? 159 : 128) : 32;
                uint8_t value = pixels[y][4 * x + c];
                if (abs((int)value - expected) > (c == 3 ? 0 : 1)) {
                    fprintf(stderr, "pixel (%d,%d) channel %d got %d expected %d\n", x, y, c, value,
                        expected);
                    fail("capture mismatch");
                }
                hash = (hash ^ value) * UINT32_C(16777619);
            }
        }
    }
#ifndef __EMSCRIPTEN__
    const char *directory = getenv("PROBE_CAPTURE_DIR");
    if (directory) {
        char path[1024];
        if (snprintf(path, sizeof path, "%s/%s-%s.ppm", directory, PROBE_HOST,
                proof.mode ? "hdr" : "rgba8")
            >= (int)sizeof path)
            fail("capture path too long");
        FILE *out = fopen(path, "wb");
        if (!out)
            fail("capture file open");
        fprintf(out, "P6\n%d %d\n255\n", CAP_W, CAP_H);
        for (int y = 0; y < CAP_H; ++y)
            for (int x = 0; x < CAP_W; ++x)
                if (fwrite(&pixels[y][4 * x], 1, 3, out) != 3)
                    fail("capture file write");
        if (fclose(out))
            fail("capture file close");
    }
#endif
    return hash;
}

static double monotonic_ms(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return 1000.0 * now.tv_sec + 1e-6 * now.tv_nsec;
}
bool probe_frame(sg_swapchain sc)
{
    if (sc.invalid)
        return false;
    double start = monotonic_ms();
    Target scene = proof.scene[proof.mode];
    sg_begin_pass(&(sg_pass) { .attachments.colors[0] = scene.attachment,
        .action.colors[0]
        = { .load_action = SG_LOADACTION_CLEAR, .clear_value = { 0.25f, 0.25f, 0.25f, 1 } } });
    draw(proof.instance_pipeline[proof.mode], proof.uploaded_quad, proof.source, true);
    sg_begin_pass(&(sg_pass) { .attachments.colors[0] = proof.capture.attachment });
    draw(proof.resolve_pipeline, proof.rendered_quad, scene.texture, false);
    sg_begin_pass(&(sg_pass) { .swapchain = sc });
    int scale_x = sc.width / CAP_W, scale_y = sc.height / CAP_H;
    int scale = scale_x < scale_y ? scale_x : scale_y;
    if (scale < 1)
        fail("drawable too small for integer scaling");
    int w = scale * CAP_W, h = scale * CAP_H;
    sg_apply_viewport((sc.width - w) / 2, (sc.height - h) / 2, w, h, true);
    draw(proof.presentation, proof.rendered_quad, proof.capture.texture, false);
    sg_commit();
    uint32_t hash = verify_capture();
    printf("%s %s scene=%dx%d capture=%dx%d drawable=%dx%d scale=%d rgba_fnv1a=%08" PRIx32
           " cpu_submit_and_readback_ms=%.3f\n",
        PROBE_HOST, proof.mode ? "RGBA16F" : "RGBA8", SCENE_W, SCENE_H, CAP_W, CAP_H, sc.width,
        sc.height, scale, hash, monotonic_ms() - start);
    if (++proof.mode < (proof.hdr ? 2 : 1))
        return false;
    printf("RE13 %s %s\n", proof.hdr ? "PASS" : "FALLBACK_ONLY", PROBE_HOST);
    fflush(stdout);
    return true;
}

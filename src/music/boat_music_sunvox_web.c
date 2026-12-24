// The part of the SunVox SDK that boat_music_sunvox_graph.c uses, passed on to the SDK's own Wasm
// library. The page loads that library (web/shell.js) as Module.sunvox. It has its own memory, so
// strings, samples and sound are copied.
#include <emscripten.h>
#include <sunvox.h>

// clang-format off
EM_JS(int, web_sunvox_ready, (void), { return Module.sunvox ? 1 : 0; })

EM_JS(int, sv_init, (const char *config, int rate, int channels, uint32_t flags), {
    return Module.sunvox._sv_init(0, rate, channels, flags);
})
EM_JS(int, sv_deinit, (void), { return Module.sunvox._sv_deinit(); })
EM_JS(int, sv_get_sample_rate, (void), { return Module.sunvox._sv_get_sample_rate(); })
EM_JS(uint32_t, sv_get_ticks_per_second, (void), {
    return Module.sunvox._sv_get_ticks_per_second();
})
EM_JS(int, sv_open_slot, (int slot), {
    Module.sunvox.transpose = (Module.sunvox.transpose || []);
    Module.sunvox.transpose[slot] = {};
    return Module.sunvox._sv_open_slot(slot);
})
// This library's build leaves sv_set_module_relnote out, so the notes sent are moved instead.
EM_JS(int, sv_set_module_relnote, (int slot, int module, int semitones), {
    Module.sunvox.transpose[slot][module] = semitones;
    return 0;
})
EM_JS(int, sv_close_slot, (int slot), { return Module.sunvox._sv_close_slot(slot); })
EM_JS(int, sv_lock_slot, (int slot), { return Module.sunvox._sv_lock_slot(slot); })
EM_JS(int, sv_unlock_slot, (int slot), { return Module.sunvox._sv_unlock_slot(slot); })
EM_JS(int, sv_volume, (int slot, int volume), { return Module.sunvox._sv_volume(slot, volume); })
EM_JS(int, sv_set_event_t, (int slot, int set, int t), {
    return Module.sunvox._sv_set_event_t(slot, set, t);
})
EM_JS(int, sv_send_event, (int slot, int track, int note, int velocity, int module, int ctl,
    int value), {
    const sunvox = Module.sunvox;
    if (note > 0 && note < 128) // Not a command. The event counts modules from 1.
        note = Math.min(Math.max(note + (sunvox.transpose[slot][module - 1] || 0), 1), 127);
    return sunvox._sv_send_event(slot, track, note, velocity, module, ctl, value);
})
EM_JS(int, sv_connect_module, (int slot, int source, int destination), {
    return Module.sunvox._sv_connect_module(slot, source, destination);
})
EM_JS(int, sv_set_module_ctl_value, (int slot, int module, int ctl, int value, int scaled), {
    return Module.sunvox._sv_set_module_ctl_value(slot, module, ctl, value, scaled);
})
EM_JS(int, sv_sampler_par, (int slot, int module, int sample, int par, int value, int set), {
    return Module.sunvox._sv_sampler_par(slot, module, sample, par, value, set);
})

EM_JS(int, sv_new_module, (int slot, const char *type, const char *name, int x, int y, int z), {
    const sunvox = Module.sunvox;
    const [typeCopy, nameCopy] = [type, name].map(text => {
        const bytes = new TextEncoder().encode(UTF8ToString(text) + "\0");
        const at = sunvox._malloc(bytes.length);
        sunvox.HEAPU8.set(bytes, at);
        return at;
    });
    const module = sunvox._sv_new_module(slot, typeCopy, nameCopy, x, y, z);
    sunvox._free(typeCopy);
    sunvox._free(nameCopy);
    return module;
})

EM_JS(int, sv_sampler_load_from_memory, (int slot, int module, void *data, uint32_t size,
    int sample), {
    const sunvox = Module.sunvox;
    const copy = sunvox._malloc(size);
    sunvox.HEAPU8.set(HEAPU8.subarray(data, data + size), copy);
    const result = sunvox._sv_sampler_load_from_memory(slot, module, copy, size, sample);
    sunvox._free(copy);
    return result;
})

// Stereo float samples, as boat_music_sunvox_load_mode asks for.
EM_JS(int, sv_audio_callback, (void *out, int frames, int latency, uint32_t time), {
    const sunvox = Module.sunvox;
    if (!(sunvox.scratchFrames >= frames)) {
        sunvox._free(sunvox.scratch || 0);
        sunvox.scratch = sunvox._malloc(frames * 8);
        sunvox.scratchFrames = frames;
    }
    const from = sunvox.scratch >> 2;
    const result = sunvox._sv_audio_callback(sunvox.scratch, frames, latency, time);
    HEAPF32.set(sunvox.HEAPF32.subarray(from, from + frames * 2), out >> 2);
    return result;
})
// clang-format on

int sv_load_dll2(const char *path)
{
    (void)path;
    return web_sunvox_ready() ? 0 : -1;
}

int sv_unload_dll(void) { return 0; }

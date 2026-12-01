'use strict';
const assert = require('node:assert/strict');
const {createMusicBridge, OFFLINE_FLAGS} = require('../../web/music_bridge.js');

async function run() {
  // 1. Missing SunVox SDK falls back gracefully with zero errors.
  const absent = createMusicBridge({svlib: null, sunvoxFactory: null, module: null});
  assert.equal(absent.available(), false);
  assert.equal(absent.init(), 0);
  assert.equal(absent.prepareSlot(0, {master: 1, parts: [{wave: 1, ref: -1, att: 4, rel: 4, poly: 2, gain: 64, cut: 2000}]}), false);
  assert.equal(absent.pullPcm(512, 0), null);
  absent.reset();
  absent.unload();

  // 2. Failed svlib promise resolves cleanly to unavailable without unhandled rejection.
  const rejected = createMusicBridge({svlib: Promise.reject(new Error('404')), module: null});
  assert.equal(await rejected.whenSettled(), false);
  assert.equal(rejected.available(), false);

  // 3. Mock SunVox Wasm verifies OFFLINE | FLOAT32, slot graph, Sampler par, notes, pull, reset, unload.
  const allocs = new Set();
  let nextPtr = 64;
  const calls = [];
  const mem = new ArrayBuffer(1024 * 1024);
  const mockSv = {
    HEAPU8: new Uint8Array(mem),
    HEAPF32: new Float32Array(mem),
    _malloc(bytes) {
      const ptr = nextPtr;
      nextPtr = (nextPtr + bytes + 15) & ~15;
      allocs.add(ptr);
      return ptr;
    },
    _free(ptr) {
      if (ptr) allocs.delete(ptr);
    },
    _sv_init(cfg, freq, ch, flags) {
      calls.push(['init', freq, ch, flags]);
      return 0x020104;
    },
    _sv_deinit() { calls.push(['deinit']); },
    _sv_get_sample_rate() { return 48000; },
    _sv_get_ticks_per_second() { return 1000; },
    _sv_open_slot(s) { calls.push(['open', s]); return 0; },
    _sv_close_slot(s) { calls.push(['close', s]); return 0; },
    _sv_lock_slot(s) { return 0; },
    _sv_unlock_slot(s) { return 0; },
    _sv_volume(s, v) { calls.push(['vol', s, v]); },
    _sv_new_module(s, t, n) { calls.push(['new', s]); return calls.length; },
    _sv_connect_module(s, a, b) { return 0; },
    _sv_set_module_ctl_value(s, m, c, v) { calls.push(['ctl', s, m, c, v]); return 0; },
    _sv_sampler_load_from_memory(s, m, p, sz) { calls.push(['sampler_load', sz]); return 0; },
    _sv_sampler_par(s, m, ss, par, val, set) { calls.push(['sampler_par', par, val, set]); return 60; },
    _sv_set_event_t(s, set, t) { return 0; },
    _sv_send_event(s, tr, note, vel, mod) { calls.push(['note', s, tr, note, vel, mod]); return 0; },
    _sv_audio_callback(ptr, frames, lat, t) {
      const start = ptr >> 2;
      for (let i = 0; i < frames * 2; ++i) mockSv.HEAPF32[start + i] = 0.05;
      return 0;
    },
  };

  let deps = 0;
  globalThis.addRunDependency = () => ++deps;
  globalThis.removeRunDependency = () => --deps;
  const emModule = {preRun: []};
  let resolveSv;
  const bridge = createMusicBridge({
    svlib: new Promise(r => { resolveSv = r; }),
    module: emModule,
  });
  assert.equal(emModule.preRun.length, 1);
  emModule.preRun[0]();
  assert.equal(deps, 1);

  resolveSv(mockSv);
  assert.equal(await bridge.whenSettled(), true);
  assert.equal(deps, 0);
  delete globalThis.addRunDependency;
  delete globalThis.removeRunDependency;

  assert.equal(bridge.available(), true);
  assert.equal(bridge.init(), 1000);
  assert.deepEqual(calls[0], ['init', 48000, 2, OFFLINE_FLAGS]);

  assert.equal(bridge.setReferenceWave(0, new Uint8Array([1, 2, 3, 4])), true);
  assert.equal(bridge.hasReferenceWave(0), true);
  assert.equal(bridge.prepareSlot(0, JSON.stringify({
    master: 1,
    parts: [
      {wave: 4, ref: 0, att: 3, rel: 3, poly: 4, gain: 128, cut: 14000},
      {wave: 1, ref: -1, att: 4, rel: 64, poly: 4, gain: 90, cut: 4000},
    ],
  })), true);
  assert.equal(bridge.sendNote(0, 0, 1, 60, 80, true), true);
  assert.equal(bridge.setPartControl(0, 1, 100, 6000), true);
  assert.equal(bridge.setSlotGain(0, 16384), true);

  const pcm = bridge.pullPcm(256, 10);
  assert.ok(pcm instanceof Float32Array && pcm.length === 512);
  assert.ok(Math.abs(pcm[0] - 0.05) < 1e-6);

  bridge.reset();
  assert.ok(calls.some(c => c[0] === 'close' && c[1] === 0));
  bridge.unload();
  assert.equal(bridge.available(), false);
  assert.equal(allocs.size, 0);
  console.log('web_music_bridge=ok');
}

run().catch(err => {
  console.error(err);
  process.exit(1);
});

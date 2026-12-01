'use strict';
const assert = require('node:assert/strict');
const {createMusicBridge, OFFLINE_FLAGS} = require('../../web/music_bridge.js');

const CHORUS_SPEC = [
  {mod: 'Amplifier', name: 'chorus_in', sink: true, next: 1, ctls: [[0, 256]]},
  {
    mod: 'Flanger',
    name: 'chorus_fl',
    sink: false,
    next: 2,
    ctls: [[0, 0], [1, 90], [2, 0], [3, 180], [4, 4], [5, 10], [6, 64], [7, 0], [8, 0], [9, 0]],
  },
  {
    mod: 'Delay',
    name: 'chorus_dl',
    sink: true,
    next: -1,
    ctls: [[0, 256], [1, 512], [2, 0], [3, 0], [4, 0], [5, 256], [7, 1], [8, 1]],
  },
];

function createMockSv({withRelnoteApi = false} = {}) {
  const allocs = new Set();
  let nextPtr = 64;
  let nextModId = 1;
  const calls = [];
  const modules = [];
  const connections = [];
  const ctls = [];
  const notes = [];
  const relnotes = [];
  const mem = new ArrayBuffer(1024 * 1024);
  const decoder = new TextDecoder();

  function readCString(ptr) {
    let end = ptr;
    while (mockSv.HEAPU8[end] !== 0) ++end;
    return decoder.decode(mockSv.HEAPU8.subarray(ptr, end));
  }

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
    _sv_open_slot(s) {
      nextModId = 1;
      calls.push(['open', s]);
      return 0;
    },
    _sv_close_slot(s) { calls.push(['close', s]); return 0; },
    _sv_lock_slot(s) { return 0; },
    _sv_unlock_slot(s) { return 0; },
    _sv_volume(s, v) { calls.push(['vol', s, v]); },
    _sv_new_module(s, tPtr, nPtr) {
      const id = nextModId++;
      const mod = {id, slot: s, type: readCString(tPtr), name: readCString(nPtr)};
      modules.push(mod);
      calls.push(['new', s, mod.type, mod.name, id]);
      return id;
    },
    _sv_connect_module(s, a, b) {
      connections.push([s, a, b]);
      return 0;
    },
    _sv_set_module_ctl_value(s, m, c, v) {
      ctls.push([s, m, c, v]);
      calls.push(['ctl', s, m, c, v]);
      return 0;
    },
    _sv_sampler_load_from_memory(s, m, p, sz) { calls.push(['sampler_load', s, m, sz]); return 0; },
    _sv_sampler_par(s, m, ss, par, val, set) {
      calls.push(['sampler_par', s, m, par, val, set]);
      return 60;
    },
    _sv_set_event_t(s, set, t) { return 0; },
    _sv_send_event(s, tr, note, vel, mod) {
      notes.push([s, tr, note, vel, mod]);
      calls.push(['note', s, tr, note, vel, mod]);
      return 0;
    },
    _sv_audio_callback(ptr, frames) {
      const start = ptr >> 2;
      for (let i = 0; i < frames * 2; ++i) mockSv.HEAPF32[start + i] = 0.05;
      return 0;
    },
  };

  if (withRelnoteApi) {
    mockSv._sv_set_module_relnote = (s, m, rel) => {
      relnotes.push([s, m, rel]);
      return 0;
    };
  }

  return {mockSv, allocs, calls, modules, connections, ctls, notes, relnotes};
}

function modCtls(ctls, slot, modId) {
  return ctls.filter(c => c[0] === slot && c[1] === modId).map(c => [c[2], c[3]]);
}

async function run() {
  // 1. Missing SunVox SDK falls back gracefully with zero errors.
  const absent = createMusicBridge({svlib: null, sunvoxFactory: null, module: null});
  assert.equal(absent.available(), false);
  assert.equal(absent.init(), 0);
  assert.equal(absent.prepareSlot(0, {
    master: 1,
    parts: [{mod: 'Generator', relnote: 0, ref: -1, poly: 2, gain: 64, cut: 2000, chorus: false, ctls: [[1, 0]]}],
  }), false);
  assert.equal(absent.pullPcm(512, 0), null);
  absent.reset();
  absent.unload();

  // 2. Failed svlib promise resolves cleanly to unavailable without unhandled rejection.
  const rejected = createMusicBridge({svlib: Promise.reject(new Error('404')), module: null});
  assert.equal(await rejected.whenSettled(), false);
  assert.equal(rejected.available(), false);

  // 3. Legacy Generator + Sampler (boating-keys), no chorus, plus minimal legacy fallback.
  {
    const {mockSv, allocs, calls, modules, connections, ctls, notes} = createMockSv();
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
        {mod: 'Sampler', relnote: 0, ref: 0, poly: 4, gain: 128, cut: 14000, chorus: false, ctls: [[4, 4], [10, 0]]},
        {mod: 'Generator', relnote: 0, ref: -1, poly: 4, gain: 90, cut: 4000, chorus: false, ctls: [[1, 0], [3, 4], [4, 64], [5, 4], [7, 1], [8, 0]]},
      ],
    })), true);

    assert.equal(modules.some(m => m.name.startsWith('chorus_')), false);
    const masterMod = modules.find(m => m.name === 'slot_master');
    const samplerMod = modules.find(m => m.type === 'Sampler');
    const genMod = modules.find(m => m.type === 'Generator');
    assert.ok(masterMod && samplerMod && genMod);
    assert.ok(calls.some(c => c[0] === 'sampler_load' && c[2] === samplerMod.id && c[3] === 4));
    assert.ok(calls.some(c => c[0] === 'sampler_par' && c[2] === samplerMod.id && c[3] === 7 && c[4] === 72 && c[5] === 1));
    assert.ok(calls.some(c => c[0] === 'sampler_par' && c[2] === samplerMod.id && c[3] === 4 && c[4] === 56 && c[5] === 1));
    assert.deepEqual(modCtls(ctls, 0, samplerMod.id), [[0, 128], [4, 4], [10, 0]]);
    assert.deepEqual(modCtls(ctls, 0, genMod.id), [[0, 90], [1, 0], [3, 4], [4, 64], [5, 4], [7, 1], [8, 0]]);
    assert.ok(connections.some(c => c[1] === masterMod.id && c[2] === 0));

    assert.equal(bridge.sendNote(0, 0, 1, 60, 80, true), true);
    assert.deepEqual(notes[notes.length - 1], [0, 1, 49, 82, samplerMod.id + 1]);
    assert.equal(bridge.setPartControl(0, 1, 100, 6000), true);
    assert.equal(bridge.setSlotGain(0, 16384), true);

    const pcm = bridge.pullPcm(256, 10);
    assert.ok(pcm instanceof Float32Array && pcm.length === 512);
    assert.ok(Math.abs(pcm[0] - 0.05) < 1e-6);

    // Minimal legacy spec fallback on slot 1.
    assert.equal(bridge.prepareSlot(1, {
      master: 0,
      parts: [{wave: 1, ref: -1, att: 4, rel: 8, poly: 2, gain: 72, cut: 3200}],
    }), true);
    assert.ok(calls.some(c => c[0] === 'vol' && c[1] === 1 && c[2] === 8));

    bridge.reset();
    assert.ok(calls.some(c => c[0] === 'close' && c[1] === 0));
    assert.ok(calls.some(c => c[0] === 'close' && c[1] === 1));
    assert.equal(bridge.sendNote(0, 0, 0, 60, 80, true), false);
    bridge.unload();
    assert.equal(bridge.available(), false);
    assert.equal(allocs.size, 0);
  }

  // 4. Sound-bank recipes (Analog generator, FM, DrumSynth, Kicker), lazy 3-module chorus, relnote fallback.
  {
    const {mockSv, allocs, calls, modules, connections, ctls, notes} = createMockSv({withRelnoteApi: false});
    const bridge = createMusicBridge({svlib: mockSv, module: null});
    assert.equal(bridge.available(), true);

    const bankSpec = {
      master: 1,
      parts: [
        {
          mod: 'Analog generator',
          relnote: -12,
          ref: -1,
          poly: 4,
          gain: 84,
          cut: 1621,
          chorus: true,
          ctls: [[1, 1], [3, 175], [4, 237], [5, 1], [6, 1], [8, 1007], [9, 5], [10, 2600],
            [11, 220], [12, 0], [13, 188], [14, 237], [15, 2], [16, 4], [17, 0], [19, 26000], [20, 0]],
        },
        {
          mod: 'Analog generator',
          relnote: 0,
          ref: -1,
          poly: 2,
          gain: 76,
          cut: 2400,
          chorus: false,
          ctls: [[1, 2], [3, 25], [4, 237], [5, 1], [6, 1], [7, 410], [8, 232], [9, 5], [10, 5500],
            [11, 760], [12, 1], [13, 1], [14, 226], [15, 1], [16, 2], [17, 0], [19, 24000], [20, 0]],
        },
        {
          mod: 'FM',
          relnote: 12,
          ref: -1,
          poly: 4,
          gain: 144,
          cut: 4200,
          chorus: true,
          ctls: [[1, 110], [3, 1], [4, 2], [5, 24], [6, 1], [7, 128], [8, 48], [9, 240],
            [10, 1], [11, 32], [12, 12], [13, 32], [14, 1], [15, 4], [16, 0]],
        },
        {
          mod: 'DrumSynth',
          relnote: 0,
          ref: -1,
          poly: 4,
          gain: 240,
          cut: 14000,
          chorus: false,
          ctls: [[2, 4], [3, 170], [4, 224], [5, 56], [6, 72], [7, 235], [8, 48], [9, 165], [10, 128], [11, 72]],
        },
        {
          mod: 'Kicker',
          relnote: 0,
          ref: -1,
          poly: 4,
          gain: 192,
          cut: 14000,
          chorus: false,
          ctls: [[1, 2], [3, 2], [4, 52], [5, 280], [6, 360], [7, 4], [8, 1]],
        },
      ],
      chorus: CHORUS_SPEC,
    };

    assert.equal(bridge.prepareSlot(0, JSON.stringify(bankSpec)), true);

    const masterMod = modules.find(m => m.name === 'slot_master');
    const chorusIn = modules.filter(m => m.name === 'chorus_in');
    const chorusFl = modules.filter(m => m.name === 'chorus_fl');
    const chorusDl = modules.filter(m => m.name === 'chorus_dl');
    // Lazy chorus bus created exactly once even with 2 chorus parts.
    assert.equal(chorusIn.length, 1);
    assert.equal(chorusFl.length, 1);
    assert.equal(chorusDl.length, 1);
    assert.equal(chorusIn[0].type, 'Amplifier');
    assert.equal(chorusFl[0].type, 'Flanger');
    assert.equal(chorusDl[0].type, 'Delay');

    // Exact chorus routing: chorus_in -> sink, chorus_in -> chorus_fl -> chorus_dl -> sink.
    assert.ok(connections.some(c => c[1] === chorusIn[0].id && c[2] === masterMod.id));
    assert.ok(connections.some(c => c[1] === chorusIn[0].id && c[2] === chorusFl[0].id));
    assert.ok(connections.some(c => c[1] === chorusFl[0].id && c[2] === chorusDl[0].id));
    assert.ok(connections.some(c => c[1] === chorusDl[0].id && c[2] === masterMod.id));

    // Exact chorus controller calls.
    assert.deepEqual(modCtls(ctls, 0, chorusIn[0].id), CHORUS_SPEC[0].ctls);
    assert.deepEqual(modCtls(ctls, 0, chorusFl[0].id), CHORUS_SPEC[1].ctls);
    assert.deepEqual(modCtls(ctls, 0, chorusDl[0].id), CHORUS_SPEC[2].ctls);

    // Part module types and routing (chorus parts -> chorus_in, dry parts -> slot_master).
    const partFilters = modules.filter(m => m.type === 'Filter');
    assert.equal(partFilters.length, 5);
    assert.ok(connections.some(c => c[1] === partFilters[0].id && c[2] === chorusIn[0].id));
    assert.ok(connections.some(c => c[1] === partFilters[1].id && c[2] === masterMod.id));
    assert.ok(connections.some(c => c[1] === partFilters[2].id && c[2] === chorusIn[0].id));
    assert.ok(connections.some(c => c[1] === partFilters[3].id && c[2] === masterMod.id));
    assert.ok(connections.some(c => c[1] === partFilters[4].id && c[2] === masterMod.id));

    const gens = modules.filter(m =>
      m.type === 'Analog generator' || m.type === 'FM' || m.type === 'DrumSynth' || m.type === 'Kicker');
    assert.deepEqual(gens.map(m => m.type),
      ['Analog generator', 'Analog generator', 'FM', 'DrumSynth', 'Kicker']);
    assert.deepEqual(modCtls(ctls, 0, gens[0].id), [[0, 84], ...bankSpec.parts[0].ctls]);
    assert.deepEqual(modCtls(ctls, 0, gens[2].id), [[0, 144], ...bankSpec.parts[2].ctls]);
    assert.deepEqual(modCtls(ctls, 0, gens[3].id), [[0, 240], ...bankSpec.parts[3].ctls]);
    assert.deepEqual(modCtls(ctls, 0, gens[4].id), [[0, 192], ...bankSpec.parts[4].ctls]);

    // Relnote fallback in sendNote + clamping [1..127], and NOTE_OFF = 128 untouched.
    assert.equal(bridge.sendNote(0, 0, 0, 60, 100, true), true); // -12 relnote => 60 - 11 - 12 = 37
    assert.equal(bridge.sendNote(0, 0, 1, 12, 100, true), true); // clamped to 1
    assert.equal(bridge.sendNote(0, 2, 0, 60, 100, true), true); // +12 relnote => 60 - 11 + 12 = 61
    assert.equal(bridge.sendNote(0, 2, 1, 127, 100, true), true); // clamped to 127
    assert.equal(bridge.sendNote(0, 0, 0, 60, 0, false), true); // NOTE_OFF = 128
    assert.deepEqual(notes.map(n => [n[1], n[2], n[4]]), [
      [0, 37, gens[0].id + 1],
      [1, 1, gens[0].id + 1],
      [8, 61, gens[2].id + 1],
      [9, 127, gens[2].id + 1],
      [0, 128, gens[0].id + 1],
    ]);

    // Live setPartControl updates generator ctl 0 and filter ctl 1.
    const ctlStart = ctls.length;
    assert.equal(bridge.setPartControl(0, 2, 111, 7777), true);
    assert.deepEqual(ctls.slice(ctlStart), [
      [0, gens[2].id, 0, 111],
      [0, partFilters[2].id, 1, 7777],
    ]);

    // Missing chorus spec when a part requests chorus fails cleanly and closes the slot.
    assert.equal(bridge.prepareSlot(1, {
      master: 0,
      parts: [{mod: 'FM', relnote: 12, ref: -1, poly: 2, gain: 120, cut: 4000, chorus: true, ctls: [[1, 110]]}],
    }), false);
    assert.ok(calls.some(c => c[0] === 'close' && c[1] === 1));

    // Close slot cleans up and rejects subsequent control/note calls.
    assert.equal(bridge.closeSlot(0), true);
    assert.equal(bridge.setPartControl(0, 0, 50, 1000), false);
    assert.equal(bridge.sendNote(0, 0, 0, 60, 100, true), false);

    bridge.unload();
    assert.equal(allocs.size, 0);
  }

  // 5. When _sv_set_module_relnote IS exported, use it directly without shifting sendNote.
  {
    const {mockSv, allocs, modules, notes, relnotes} = createMockSv({withRelnoteApi: true});
    const bridge = createMusicBridge({svlib: mockSv, module: null});
    assert.equal(bridge.prepareSlot(0, {
      master: 0,
      parts: [
        {mod: 'Analog generator', relnote: -12, ref: -1, poly: 2, gain: 84, cut: 1621, chorus: true, ctls: [[1, 1]]},
        {mod: 'Kicker', relnote: 0, ref: -1, poly: 2, gain: 192, cut: 14000, chorus: false, ctls: [[1, 2]]},
      ],
      chorus: CHORUS_SPEC,
    }), true);
    const agMod = modules.find(m => m.type === 'Analog generator');
    assert.deepEqual(relnotes, [[0, agMod.id, -12]]);
    assert.equal(bridge.sendNote(0, 0, 0, 60, 100, true), true);
    assert.deepEqual(notes[0], [0, 0, 49, 102, agMod.id + 1]);
    bridge.unload();
    assert.equal(allocs.size, 0);
  }

  console.log('web_music_bridge=ok');
}

run().catch(err => {
  console.error(err);
  process.exit(1);
});

// Browser-side SunVox Wasm pull bridge (OFFLINE | FLOAT32, zero extra AudioContext).
// Gracefully degrades to available() === false when sunvox_lib_loader.js / sunvox.wasm are
// not bundled or fail to load, allowing wake_velocity to fall back cleanly to fixed XM playback.
(function(root) {
  'use strict';

  const SAMPLE_RATE = 48000;
  const MAX_SLOTS = 3;
  const MAX_PARTS = 8;
  const TRACKS_PER_PART = 4;
  const PCM_CAPACITY_FRAMES = 4096;
  const STR_SCRATCH_BYTES = 256;
  const NOTECMD_NOTE_OFF = 128;

  const SV_INIT_FLAG_NO_DEBUG_OUTPUT = 1 << 0;
  const SV_INIT_FLAG_OFFLINE = 1 << 1;
  const SV_INIT_FLAG_AUDIO_FLOAT32 = 1 << 3;
  const SV_INIT_FLAG_ONE_THREAD = 1 << 4;
  const OFFLINE_FLAGS = SV_INIT_FLAG_NO_DEBUG_OUTPUT | SV_INIT_FLAG_OFFLINE
    | SV_INIT_FLAG_AUDIO_FLOAT32 | SV_INIT_FLAG_ONE_THREAD;

  const WAVEFORMS = [5, 0, 1, 2]; // BOAT_MUSIC_SINE, TRIANGLE, SAW, SQUARE.
  const encoder = typeof TextEncoder === 'function' ? new TextEncoder() : null;

  function utf8Bytes(text) {
    if (encoder) return encoder.encode(text + '\0');
    const out = new Uint8Array(text.length + 1);
    for (let i = 0; i < text.length; ++i) out[i] = text.charCodeAt(i) & 0x7f;
    out[text.length] = 0;
    return out;
  }

  function createMusicBridge(options = {}) {
    const mod = options.module !== undefined ? options.module : root.Module;
    const state = {
      sv: null,
      initialized: false,
      ready: false,
      failed: false,
      settled: false,
      ticksPerSecond: 0,
      pcmPtr: 0,
      strPtr: 0,
      strInUse: false,
      refWavs: [null, null, null],
      slots: Array.from({length: MAX_SLOTS},
        () => ({opened: false, masterAmp: -1, chorusIn: -1, parts: []})),
      settleWaiters: [],
    };

    function markSettled() {
      state.settled = true;
      const waiters = state.settleWaiters.splice(0, state.settleWaiters.length);
      for (const fn of waiters) {
        try { fn(); } catch (_) {}
      }
    }

    function freeScratch() {
      if (!state.sv) return;
      if (state.pcmPtr) {
        state.sv._free(state.pcmPtr);
        state.pcmPtr = 0;
      }
      if (state.strPtr) {
        state.sv._free(state.strPtr);
        state.strPtr = 0;
      }
    }

    function initializeModule(sv) {
      if (!sv || typeof sv._sv_init !== 'function') {
        state.failed = true;
        return false;
      }
      if (state.initialized && state.sv === sv) return state.ready;
      state.sv = sv;
      const version = sv._sv_init(0, SAMPLE_RATE, 2, OFFLINE_FLAGS);
      if (version < 0 || sv._sv_get_sample_rate() !== SAMPLE_RATE) {
        if (version >= 0) sv._sv_deinit();
        state.failed = true;
        return false;
      }
      const ticks = sv._sv_get_ticks_per_second() >>> 0;
      if (!ticks) {
        sv._sv_deinit();
        state.failed = true;
        return false;
      }
      const pcmPtr = sv._malloc(PCM_CAPACITY_FRAMES * 2 * 4);
      const strPtr = sv._malloc(STR_SCRATCH_BYTES);
      if (!pcmPtr || !strPtr) {
        if (pcmPtr) sv._free(pcmPtr);
        if (strPtr) sv._free(strPtr);
        sv._sv_deinit();
        state.failed = true;
        return false;
      }
      state.pcmPtr = pcmPtr;
      state.strPtr = strPtr;
      state.ticksPerSecond = ticks;
      state.initialized = true;
      state.ready = true;
      state.failed = false;
      return true;
    }

    function withCString(text, fn) {
      const sv = state.sv;
      const bytes = utf8Bytes(text);
      if (!state.strInUse && bytes.length <= STR_SCRATCH_BYTES && state.strPtr) {
        state.strInUse = true;
        try {
          sv.HEAPU8.set(bytes, state.strPtr);
          return fn(state.strPtr);
        } finally {
          state.strInUse = false;
        }
      }
      const ptr = sv._malloc(bytes.length);
      if (!ptr) return -1;
      try {
        sv.HEAPU8.set(bytes, ptr);
        return fn(ptr);
      } finally {
        sv._free(ptr);
      }
    }

    function newModule(slot, type, name) {
      return withCString(type, typePtr => withCString(name, namePtr =>
        state.sv._sv_new_module(slot, typePtr, namePtr, 0, 0, 0)));
    }

    function available() {
      return !!(state.ready && state.initialized && state.sv && !state.failed);
    }

    function init() {
      if (available()) return state.ticksPerSecond;
      return 0;
    }

    function setReferenceWave(index, bytes) {
      if (index < 0 || index >= 3 || !(bytes instanceof Uint8Array) || !bytes.length)
        return false;
      state.refWavs[index] = new Uint8Array(bytes);
      return true;
    }

    function hasReferenceWave(index) {
      return index >= 0 && index < 3 && state.refWavs[index] instanceof Uint8Array
        && state.refWavs[index].length > 0;
    }

    function applyCtls(slot, mod, ctls) {
      if (!Array.isArray(ctls)) return false;
      const sv = state.sv;
      for (let i = 0; i < ctls.length; ++i) {
        const pair = ctls[i];
        if (!Array.isArray(pair) || pair.length < 2) return false;
        if (sv._sv_set_module_ctl_value(slot, mod, pair[0] | 0, pair[1] | 0, 0) !== 0)
          return false;
      }
      return true;
    }

    function loadReferenceSampler(slot, gen, refIdx) {
      if (refIdx < 0 || refIdx >= 3) return false;
      const sv = state.sv;
      const wav = state.refWavs[refIdx];
      const samplerPar = sv._sv_sampler_par || sv._sv_sampler_set;
      if (!wav || typeof samplerPar !== 'function') return false;
      const ptr = sv._malloc(wav.byteLength);
      if (!ptr) return false;
      let ok = false;
      try {
        sv.HEAPU8.set(wav, ptr);
        ok = sv._sv_sampler_load_from_memory(slot, gen, ptr, wav.byteLength, -1) === 0;
      } finally {
        sv._free(ptr);
      }
      if (!ok) return false;
      const rel = samplerPar(slot, gen, 0, 7, 0, 0);
      samplerPar(slot, gen, 0, 7, rel + 12, 1);
      samplerPar(slot, gen, 0, 4, 56, 1);
      return true;
    }

    function buildChorusBus(slot, sink, chorusSpec) {
      if (!Array.isArray(chorusSpec) || chorusSpec.length < 1) return -1;
      const sv = state.sv;
      const mods = [];
      for (let i = 0; i < chorusSpec.length; ++i) {
        const m = chorusSpec[i];
        if (!m || typeof m.mod !== 'string' || !m.mod || typeof m.name !== 'string' || !m.name)
          return -1;
        const id = newModule(slot, m.mod, m.name);
        if (id < 0 || !applyCtls(slot, id, m.ctls)) return -1;
        mods.push(id);
      }
      for (let i = 0; i < chorusSpec.length; ++i) {
        const m = chorusSpec[i];
        if (m.sink && sv._sv_connect_module(slot, mods[i], sink) !== 0) return -1;
        const next = (m.next === undefined || m.next === null) ? -1 : (m.next | 0);
        if (next >= 0) {
          if (next >= mods.length || sv._sv_connect_module(slot, mods[i], mods[next]) !== 0)
            return -1;
        }
      }
      return mods[0];
    }

    function resolvePartRecipe(p) {
      if (!p || typeof p !== 'object') return null;
      const poly = p.poly | 0;
      if (poly < 1 || poly > TRACKS_PER_PART) return null;
      const ref = p.ref === undefined ? -1 : (p.ref | 0);
      if (typeof p.mod === 'string' && p.mod.length > 0) {
        if (!Array.isArray(p.ctls)) return null;
        return {
          mod: p.mod,
          relnote: p.relnote | 0,
          ref,
          poly,
          gain: p.gain | 0,
          cut: p.cut | 0,
          chorus: !!p.chorus,
          ctls: p.ctls,
        };
      }
      // Minimal legacy spec fallback ({wave, ref, att, rel, poly, gain, cut}).
      const isRef = ref >= 0;
      const ctls = isRef
        ? [[4, poly], [10, 0]]
        : [[1, WAVEFORMS[p.wave | 0]], [3, p.att | 0], [4, p.rel | 0], [5, poly], [7, 1], [8, 0]];
      if (!isRef && ctls[0][1] === undefined) return null;
      return {
        mod: isRef ? 'Sampler' : 'Generator',
        relnote: p.relnote | 0,
        ref,
        poly,
        gain: p.gain | 0,
        cut: p.cut | 0,
        chorus: !!p.chorus,
        ctls,
      };
    }

    function closeSlot(slot) {
      if (slot < 0 || slot >= MAX_SLOTS) return false;
      const s = state.slots[slot];
      let ok = true;
      if (state.sv && state.initialized && s.opened)
        ok = state.sv._sv_close_slot(slot) === 0;
      state.slots[slot] = {opened: false, masterAmp: -1, chorusIn: -1, parts: []};
      return ok;
    }

    function openSlot(slot) {
      if (!available() || slot < 0 || slot >= MAX_SLOTS) return false;
      if (state.slots[slot].opened) closeSlot(slot);
      if (state.sv._sv_open_slot(slot) !== 0) return false;
      state.slots[slot] = {opened: true, masterAmp: -1, chorusIn: -1, parts: []};
      return true;
    }

    function prepareSlot(slot, specOrJson) {
      if (!available() || slot < 0 || slot >= MAX_SLOTS) return false;
      let spec = specOrJson;
      if (typeof spec === 'string') {
        try { spec = JSON.parse(spec); } catch (_) { return false; }
      }
      if (!spec || !Array.isArray(spec.parts) || spec.parts.length < 1
          || spec.parts.length > MAX_PARTS)
        return false;

      if (!state.slots[slot].opened && !openSlot(slot)) return false;

      const sv = state.sv;
      if (sv._sv_lock_slot(slot) !== 0) {
        closeSlot(slot);
        return false;
      }

      let ok = sv._sv_set_event_t(slot, 1, 0) === 0;
      let masterAmp = -1;
      let sink = 0;
      let chorusIn = -1;
      const parts = [];
      try {
        if (ok && spec.master) {
          masterAmp = newModule(slot, 'Amplifier', 'slot_master');
          ok = masterAmp >= 0 && sv._sv_connect_module(slot, masterAmp, 0) === 0
            && sv._sv_set_module_ctl_value(slot, masterAmp, 0, 8, 0) === 0
            && sv._sv_set_module_ctl_value(slot, masterAmp, 6, 32768, 0) === 0;
          sink = masterAmp;
        }
        for (let i = 0; ok && i < spec.parts.length; ++i) {
          const p = resolvePartRecipe(spec.parts[i]);
          if (!p) {
            ok = false;
            break;
          }
          if (p.chorus && chorusIn < 0) {
            chorusIn = buildChorusBus(slot, sink, spec.chorus);
            if (chorusIn < 0) {
              ok = false;
              break;
            }
          }
          const label = 'p' + i;
          const gen = newModule(slot, p.mod, label);
          const filter = newModule(slot, 'Filter', label);
          if (gen < 0 || filter < 0) {
            ok = false;
            break;
          }
          let noteShift = 0;
          if (p.relnote !== 0) {
            if (typeof sv._sv_set_module_relnote === 'function') {
              ok = sv._sv_set_module_relnote(slot, gen, p.relnote) === 0;
            } else {
              // SunVox 2.1.4 sunvox.wasm omits _sv_set_module_relnote, so transpose in sendNote.
              noteShift = p.relnote;
            }
          }
          if (ok && p.ref >= 0) ok = loadReferenceSampler(slot, gen, p.ref);
          if (ok) {
            ok = sv._sv_set_module_ctl_value(slot, gen, 0, p.gain, 0) === 0
              && applyCtls(slot, gen, p.ctls);
          }
          if (ok) {
            const partSink = p.chorus ? chorusIn : sink;
            ok = sv._sv_connect_module(slot, gen, filter) === 0
              && sv._sv_connect_module(slot, filter, partSink) === 0
              && applyCtls(slot, filter, [
                [1, p.cut],
                [2, 0],
                [3, 0],
                [6, 0],
                [9, 0],
              ]);
          }
          parts.push({gen, filter, poly: p.poly, noteShift});
        }
      } finally {
        if (sv._sv_unlock_slot(slot) !== 0) ok = false;
      }
      if (!ok) {
        closeSlot(slot);
        return false;
      }
      sv._sv_volume(slot, spec.master ? 256 : 8);
      state.slots[slot] = {opened: true, masterAmp, chorusIn, parts};
      return true;
    }

    function sendNote(slot, part, track, note, velocity, on) {
      if (!available() || slot < 0 || slot >= MAX_SLOTS) return false;
      const s = state.slots[slot];
      const p = s.opened ? s.parts[part] : null;
      if (!p || track < 0 || track >= p.poly) return false;
      const svTrack = part * TRACKS_PER_PART + track;
      const sv = state.sv;
      let svNote = NOTECMD_NOTE_OFF;
      if (on) {
        const shifted = (note | 0) - 11 + p.noteShift;
        svNote = shifted < 1 ? 1 : (shifted > 127 ? 127 : shifted);
      }
      const svVel = on ? (Math.floor((velocity * 128 + 63) / 127) + 1) : 0;
      return sv._sv_set_event_t(slot, 1, 0) === 0
        && sv._sv_send_event(slot, svTrack, svNote, svVel, p.gen + 1, 0, 0) === 0;
    }

    function setPartControl(slot, part, gain, cutoff) {
      if (!available() || slot < 0 || slot >= MAX_SLOTS) return false;
      const s = state.slots[slot];
      const p = s.opened ? s.parts[part] : null;
      if (!p) return false;
      const sv = state.sv;
      return sv._sv_set_event_t(slot, 1, 0) === 0
        && sv._sv_set_module_ctl_value(slot, p.gen, 0, gain | 0, 0) === 0
        && sv._sv_set_module_ctl_value(slot, p.filter, 1, cutoff | 0, 0) === 0;
    }

    function setSlotGain(slot, fine) {
      if (!available() || slot < 0 || slot >= MAX_SLOTS) return false;
      const s = state.slots[slot];
      if (!s.opened || s.masterAmp < 0) return false;
      const sv = state.sv;
      return sv._sv_set_event_t(slot, 1, 0) === 0
        && sv._sv_set_module_ctl_value(slot, s.masterAmp, 6, fine | 0, 0) === 0;
    }

    function pullPcm(frames, svTicks) {
      if (!available() || !frames || frames > PCM_CAPACITY_FRAMES) return null;
      const sv = state.sv;
      if (sv._sv_audio_callback(state.pcmPtr, frames | 0, 0, svTicks >>> 0) < 0)
        return null;
      const start = state.pcmPtr >> 2;
      return sv.HEAPF32.subarray(start, start + frames * 2);
    }

    function reset() {
      for (let slot = 0; slot < MAX_SLOTS; ++slot) closeSlot(slot);
      if (state.sv && state.pcmPtr) {
        const start = state.pcmPtr >> 2;
        state.sv.HEAPF32.fill(0, start, start + PCM_CAPACITY_FRAMES * 2);
      }
    }

    function unload() {
      reset();
      const sv = state.sv;
      freeScratch();
      if (sv && state.initialized && typeof sv._sv_deinit === 'function')
        sv._sv_deinit();
      state.sv = null;
      state.initialized = false;
      state.ready = false;
      state.ticksPerSecond = 0;
    }

    let svPromise = null;
    if (options.svlib !== undefined) {
      svPromise = options.svlib;
    } else if (typeof root.svlib !== 'undefined') {
      svPromise = root.svlib;
    } else {
      const factory = options.sunvoxFactory || root.SunVoxLib;
      if (typeof factory === 'function') {
        try {
          const webFiles = mod && mod.boatWebFiles ? mod.boatWebFiles : null;
          svPromise = factory({
            locateFile: path => (webFiles && webFiles[path]) ? webFiles[path] : path,
          });
        } catch (_) {
          svPromise = null;
        }
      }
    }

    if (svPromise && typeof svPromise.then === 'function') {
      if (mod) {
        mod.preRun = mod.preRun || [];
        mod.preRun.push(() => {
          if (state.settled) return;
          if (typeof root.addRunDependency === 'function') {
            root.addRunDependency('sunvox-music');
            state.settleWaiters.push(() => root.removeRunDependency('sunvox-music'));
          }
        });
      }
      Promise.resolve(svPromise).then(
        sv => {
          initializeModule(sv);
          markSettled();
        },
        () => {
          state.failed = true;
          markSettled();
        });
    } else if (svPromise && typeof svPromise._sv_init === 'function') {
      initializeModule(svPromise);
      markSettled();
    } else {
      markSettled();
    }

    return {
      available,
      init,
      setReferenceWave,
      hasReferenceWave,
      openSlot,
      closeSlot,
      prepareSlot,
      sendNote,
      setPartControl,
      setSlotGain,
      pullPcm,
      reset,
      unload,
      whenSettled: () => state.settled
        ? Promise.resolve(available())
        : new Promise(resolve => state.settleWaiters.push(() => resolve(available()))),
    };
  }

  const bridge = createMusicBridge();
  root.BoatMusicBridge = bridge;
  if (root.Module && typeof root.Module === 'object') root.Module.boatMusicBridge = bridge;
  if (typeof module === 'object') {
    module.exports = {createMusicBridge, OFFLINE_FLAGS, SAMPLE_RATE, MAX_SLOTS};
  }
})(globalThis);

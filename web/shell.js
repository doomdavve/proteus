// The game's page: checks the browser, loads the game and starts it from PLAY.
'use strict';
const play = document.getElementById('play'), status = document.getElementById('status');
const canvas = document.getElementById('canvas');
const NEEDS = 'It needs Chrome or Edge 137, Firefox 153, Safari 27, or newer.';

function stop(message) {
  document.body.classList.remove('playing');
  if (document.fullscreenElement) document.exitFullscreen();
  play.disabled = true;
  play.textContent = 'STOPPED';
  status.textContent = message;
}

// Why this browser cannot run the game, or ''.
async function missing() {
  if (!('Suspending' in WebAssembly)) return `This browser is too old for the game. ${NEEDS}`;
  if (!navigator.gpu) {
    return isSecureContext ? `This browser has no WebGPU, which draws the game. ${NEEDS}`
      : 'WebGPU, which draws the game, needs a page opened over https or from localhost.';
  }
  const adapter = await navigator.gpu.requestAdapter().catch(() => null);
  return adapter ? '' : 'WebGPU found no usable graphics card. Check that the browser\'s hardware '
    + 'acceleration is on and the graphics driver is up to date.';
}

// Browsers may refuse to lock the pointer outside a click, so a click asks again while the game still
// wants it.
let wantsPointer = false;
function retryPointerLock() {
  const request = canvas.requestPointerLock?.bind(canvas);
  if (!request) return;
  canvas.requestPointerLock = () => {
    wantsPointer = true;
    try {
      Promise.resolve(request()).catch(() => {}); // Older Safari returns nothing.
    } catch (_) {}
  };
  canvas.addEventListener('click', () => {
    if (wantsPointer && !document.pointerLockElement) canvas.requestPointerLock();
  });
}

// Esc makes the browser free a locked pointer without telling the page about the key. Pass it on, so
// that it opens the menu as in the native game. The game's own releases go through exitPointerLock.
function passOnEscape() {
  if (!document.exitPointerLock) return; // Phones.
  const release = document.exitPointerLock.bind(document);
  let ours = false, passedAt = -Infinity, seenAt = -Infinity;
  document.exitPointerLock = () => {
    wantsPointer = false;
    ours = document.pointerLockElement !== null;
    release();
  };
  document.addEventListener('pointerlockchange', () => {
    if (document.pointerLockElement) return;
    const lost = !ours;
    ours = false;
    if (!lost || !document.hasFocus() || performance.now() - seenAt < 200) return;
    passedAt = performance.now();
    const key = {key: 'Escape', code: 'Escape', keyCode: 27, bubbles: true};
    canvas.dispatchEvent(new KeyboardEvent('keydown', key));
    canvas.dispatchEvent(new KeyboardEvent('keyup', key));
  });
  // Should a browser report the key as well, it counts once.
  window.addEventListener('keydown', event => {
    if (!event.isTrusted || event.code !== 'Escape') return;
    seenAt = performance.now();
    if (seenAt - passedAt < 200) event.stopImmediatePropagation();
  }, true);
}

// Without any in the address, a phone or tablet gets the layout for fingers.
function launchArguments() {
  const given = new URLSearchParams(location.search).getAll('arg');
  return given.length || !matchMedia('(pointer: coarse)').matches ? given : ['--touch-menu'];
}

var Module = {
  canvas,
  noInitialRun: true,
  arguments: launchArguments(),
  print: text => console.log(text),
  printErr: text => console.warn(text),
  setStatus: text => {
    const part = /\((\d+)\/(\d+)\)/.exec(text);
    if (part && +part[2] > 1000) status.textContent = `${Math.round(100 * part[1] / part[2])}%`;
  },
  onRuntimeInitialized: () => {
    play.disabled = false;
    play.textContent = 'PLAY';
    status.textContent = '';
    play.focus();
  },
  // The title's Exit comes back to PLAY.
  onExit: code => code ? stop('The game stopped with an error. Reload the page to try again.')
    : saves.stored().then(() => location.reload()),
  onAbort: () => stop('The game stopped with an error. Reload the page to try again.'),
};

// The player's settings, times and saves. The game reads and writes them as files in the page's
// memory; they are kept in the browser's database between visits.
const saves = {
  directory: '/home/web_user/.local/share/proteus',
  kept: new Map(), // Path to the modification time that the database has.
  database: null,
  writing: Promise.resolve(),

  // Two tabs writing the same saves would undo each other's progress, so only the first one writes.
  async open() {
    Module.FS.mkdirTree(this.directory);
    try {
      const first = !navigator.locks || await new Promise((resolve, reject) => {
        navigator.locks.request('wake-velocity-saves', {ifAvailable: true}, lock => {
          resolve(lock !== null);
          return lock && new Promise(() => {}); // Held until the tab closes.
        }).catch(reject);
      });
      const database = await new Promise((resolve, reject) => {
        const request = indexedDB.open('wake-velocity', 1);
        request.onupgradeneeded = () => request.result.createObjectStore('files');
        request.onsuccess = () => resolve(request.result);
        request.onerror = () => reject(request.error);
      });
      const files = database.transaction('files').objectStore('files');
      const [paths, contents] = await Promise.all([files.getAllKeys(), files.getAll()].map(request =>
        new Promise((resolve, reject) => {
          request.onsuccess = () => resolve(request.result);
          request.onerror = () => reject(request.error);
        })));
      paths.forEach((path, i) => {
        Module.FS.mkdirTree(path.slice(0, path.lastIndexOf('/')));
        Module.FS.writeFile(path, contents[i]);
        this.kept.set(path, Module.FS.stat(path).mtime.getTime());
      });
      if (first) {
        this.database = database;
        this.watch();
      } else note('The game is open in another tab. This one does not save.', 8000);
    } catch (error) {
      console.log(`No saves: ${error}`);
      note('This browser window keeps no saves.', 8000);
    }
  },

  // Stores once the C code that touches files next waits, which is soon enough for a closing tab.
  watch() {
    let due = false;
    for (const name of ['close', 'rename', 'unlink']) {
      const call = Module.FS[name];
      Module.FS[name] = (...parameters) => {
        if (!due) queueMicrotask(() => { due = false; this.store(); });
        due = true;
        return call(...parameters);
      };
    }
  },

  files(directory) {
    return Module.FS.readdir(directory).filter(name => name !== '.' && name !== '..').flatMap(name => {
      const path = `${directory}/${name}`, stat = Module.FS.stat(path);
      return Module.FS.isDir(stat.mode) ? this.files(path) : [[path, stat.mtime.getTime()]];
    });
  },

  // Stores what the game has changed since the last call, all of it or none.
  store() {
    if (!this.database) return;
    const now = new Map(this.files(this.directory));
    const changed = [...now].filter(([path, time]) => this.kept.get(path) !== time);
    const gone = [...this.kept.keys()].filter(path => !now.has(path));
    if (!changed.length && !gone.length) return;
    this.kept = now;
    this.writing = new Promise(resolve => {
      const failed = error => {
        console.warn(`Saving failed: ${error}`);
        note('The browser could not store your progress.', 8000);
        resolve();
      };
      try {
        const transaction = this.database.transaction('files', 'readwrite', {durability: 'strict'});
        transaction.oncomplete = resolve;
        transaction.onabort = () => failed(transaction.error);
        const files = transaction.objectStore('files');
        for (const [path] of changed) files.put(Module.FS.readFile(path), path);
        for (const path of gone) files.delete(path);
        transaction.commit?.(); // The tab may be closing.
      } catch (error) {
        failed(error);
      }
    });
  },

  stored() {
    this.store();
    return this.writing;
  },
};

let noteTimer = 0;
function note(text, milliseconds) {
  document.getElementById('note').textContent = text;
  clearTimeout(noteTimer);
  if (milliseconds) noteTimer = setTimeout(note, milliseconds, '');
}

// Fetches the listed files under DIRECTORY that the game does not have yet into its assets.
Module.downloadAssets = async directory => {
  const wanted = Object.keys(DOWNLOADS).filter(name => name.startsWith(directory)
    && !Module.FS.analyzePath(`/assets/${name}`).exists);
  const total = wanted.reduce((sum, name) => sum + DOWNLOADS[name], 0);
  let received = 0;
  const show = () => note(`DOWNLOADING THE MAP ${Math.min(99, Math.floor(100 * received / total))}%`);
  try {
    const files = await Promise.all(wanted.map(async name => {
      const response = await fetch(`assets/${name}`);
      if (!response.ok) throw new Error(`${name}: ${response.status}`);
      const bytes = new Uint8Array(DOWNLOADS[name]), reader = response.body.getReader();
      let at = 0;
      for (let part; !(part = await reader.read()).done; show()) {
        bytes.set(part.value, at); // Throws if the file is longer than listed.
        at += part.value.length;
        received += part.value.length;
      }
      if (at !== bytes.length) throw new Error(`${name}: ${at} of ${bytes.length} bytes`);
      return [name, bytes];
    }));
    for (const [name, bytes] of files) {
      Module.FS.mkdirTree(`/assets/${name.slice(0, name.lastIndexOf('/'))}`);
      Module.FS.writeFile(`/assets/${name}`, bytes, {canOwn: true});
    }
  } catch (error) {
    console.log(`Download failed: ${error}`); // The game reports the missing map.
  }
  note('');
};

// SunVox plays the music. Without it the game runs with its other sounds.
async function loadMusic() {
  try {
    await addScript('sunvox.js');
    Module.sunvox = await SunVoxLib();
  } catch (error) {
    console.log(`No music: ${error}`);
  }
}

function addScript(source) {
  return new Promise((resolve, reject) => {
    const script = document.createElement('script');
    script.src = source;
    script.onload = resolve;
    script.onerror = () => reject(new Error(`${source} could not be downloaded`));
    document.body.append(script);
  });
}

// SDL renders sound in blocks on the page's own thread when a script processor asks for one, and a
// slow frame is then heard as a gap. This stands in for that node: it asks early and hands the blocks
// to web/sound_worklet.js. It keeps more ready after each time that was not enough.
const SOUND_AHEAD = {first: 3072, step: 1024, most: 8192}; // In frames; 1024 are 21 ms.
AudioContext.prototype.createScriptProcessor = function (size, inputs, channels) {
  const buffer = this.createBuffer(channels, size, this.sampleRate);
  let node = null, target = null, closed = false, sent = 0, ahead = SOUND_AHEAD.first, shortages = 0;
  const processor = {
    onaudioprocess: null,
    connect(destination) { target = destination; node?.connect(target); },
    disconnect() { closed = true; node?.disconnect(); },
  };
  const fill = ({data: [played, short]}) => {
    if (closed) return;
    if (short > shortages) ahead = Math.min(ahead + SOUND_AHEAD.step, SOUND_AHEAD.most);
    Module.soundShortages = shortages = short;
    // Two at a time: after a stall the game has not rendered much more either.
    for (let blocks = 0; blocks < 2 && sent - played < ahead; ++blocks) {
      processor.onaudioprocess({outputBuffer: buffer});
      const sides = Array.from({length: channels}, (_, i) => buffer.getChannelData(i).slice());
      node.port.postMessage(sides, sides.map(side => side.buffer));
      sent += size;
    }
  };
  this.audioWorklet.addModule('sound_worklet.js').then(() => {
    if (closed) return;
    node = new AudioWorkletNode(this, 'wake-sound', {numberOfInputs: 0, outputChannelCount: [channels]});
    node.port.onmessage = fill;
    if (target) node.connect(target);
  }).catch(error => console.log(`No sound: ${error}`));
  return processor;
};

// The page sizes the canvas, but SDL gives its picture the size the game opened with until the browser
// window is resized. Tell it to look again whenever the two differ.
new MutationObserver(() => {
  const {width, height} = canvas.getBoundingClientRect();
  if (width && (Math.abs(canvas.width - width) > 1 || Math.abs(canvas.height - height) > 1))
    window.dispatchEvent(new UIEvent('resize'));
}).observe(canvas, {attributeFilter: ['width', 'height']});

// Browsers keep sound off until the player does something, and Safari until it is asked for during
// a key press or click.
for (const event of ['keydown', 'pointerup']) {
  window.addEventListener(event, () => {
    const sound = Module.SDL3?.audioContext;
    if (sound?.state === 'suspended') sound.resume().catch(() => {});
  }, true);
}

// The game saves and falls silent when it loses the focus. Say so also when the tab is hidden or
// about to close, which is the last moment at which a save still reaches the database.
const loseFocus = () => window.dispatchEvent(new FocusEvent('blur'));
const regainFocus = () => {
  if (!document.hidden && document.hasFocus()) window.dispatchEvent(new FocusEvent('focus'));
};
document.addEventListener('visibilitychange', () => document.hidden ? loseFocus() : regainFocus());
window.addEventListener('beforeunload', event => {
  event.stopImmediatePropagation(); // SDL would end the game, but the page may stay.
  loseFocus();
  setTimeout(regainFocus, 1000);
}, true);

// Whatever goes wrong before the game runs must not leave the page at LOADING.
function failToStart(error) {
  console.log(`Not started: ${error}`);
  if (!document.body.classList.contains('playing'))
    stop(`The game could not start (${error}). Reload the page to try again.`);
}

play.addEventListener('click', async () => {
  play.disabled = true;
  await Promise.all([saves.open(), music]);
  document.body.classList.add('playing');
  canvas.focus();
  Module.callMain(Module.arguments);
});

const music = Module.arguments.includes('--no-audio') ? null : loadMusic();
(async () => {
  retryPointerLock();
  passOnEscape();
  return missing();
})().then(reason => {
  if (reason) {
    stop(reason);
    play.textContent = 'NOT SUPPORTED';
    return;
  }
  addScript('wake_velocity.js')
    .catch(() => stop('The game could not be downloaded. Reload the page to try again.'));
}).catch(failToStart);

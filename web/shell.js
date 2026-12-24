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

var Module = {
  canvas,
  noInitialRun: true,
  // Sound and music come in BC3 (docs/BROWSER_CLIENT_PLAN.md).
  arguments: ['--no-audio', ...new URLSearchParams(location.search).getAll('arg')],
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
    : location.reload(),
  onAbort: () => stop('The game stopped with an error. Reload the page to try again.'),
};

play.addEventListener('click', () => {
  document.body.classList.add('playing');
  canvas.focus();
  Module.callMain(Module.arguments);
});

retryPointerLock();
passOnEscape();
missing().then(reason => {
  if (reason) {
    stop(reason);
    play.textContent = 'NOT SUPPORTED';
    return;
  }
  const script = document.createElement('script');
  script.src = 'wake_velocity.js';
  script.onerror = () => stop('The game could not be downloaded. Reload the page to try again.');
  document.body.append(script);
});

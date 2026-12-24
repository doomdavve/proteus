#!/usr/bin/env node
// Plays the browser build's page in real browser engines (docs/BROWSER_CLIENT_PLAN.md): PLAY, the
// title, Gothenburg Harbour with keys and mouse steering, the menu, a resize, fullscreen, back to
// the title, and the basin. Fails on any message from the page. Look at the pictures too.
//   node tests/web/play_game.cjs [--build build-web] [--browser chromium,webkit,firefox] [--shots DIR]
'use strict';
const fs = require('fs'), path = require('path');
const {serve, launch} = require('./browser.cjs');

const options = {build: 'build-web', browser: 'chromium,webkit,firefox', shots: 'build-web/shots'};
const args = process.argv.slice(2);
while (args.length) {
  const name = args.shift().replace(/^--/, '');
  if (!(name in options) || !args.length) {
    console.error(`unknown option or missing value: ${name}`);
    process.exit(2);
  }
  options[name] = args.shift();
}

async function play(engine) {
  const server = await serve(options.build), browser = await launch(engine), problems = [];
  const check = (ok, what) => { if (!ok) problems.push(what); };
  try {
    const tab = await browser.newPage({viewport: {width: 1500, height: 800}});
    let ticks = 0; // Of the last session, printed when it ends.
    tab.on('console', message => {
      const text = message.text(), ended = /^Wake objects: (\d+) ticks/.exec(text);
      if (ended) ticks = Number(ended[1]);
      else if (!/^(Plugin .* ACTIVE|Local session:)/.test(text)) problems.push(`message: ${text.slice(0, 300)}`);
    });
    tab.on('pageerror', error => problems.push(`page error: ${String(error).slice(0, 300)}`));
    // Every frame asks the canvas for its texture once.
    await tab.addInitScript(() => {
      window.frames = [];
      const next = window.GPUCanvasContext?.prototype.getCurrentTexture;
      if (next) GPUCanvasContext.prototype.getCurrentTexture = function () {
        window.frames.push(performance.now());
        return next.call(this);
      };
    });
    const shot = name => tab.screenshot({path: path.join(options.shots, `${engine}-${name}.png`)});
    const press = async (key, times = 1) => {
      for (let i = 0; i < times; ++i) await tab.keyboard.press(key, {delay: 60});
    };
    const frames = async (name, seconds) => {
      await tab.evaluate(() => { window.frames = []; });
      await tab.waitForTimeout(seconds * 1000);
      const gaps = await tab.evaluate(() => window.frames.slice(1).map((t, i) => t - window.frames[i]));
      gaps.sort((a, b) => a - b);
      const at = share => gaps[Math.floor(share * (gaps.length - 1))]?.toFixed(1);
      console.log(`${engine} ${browser.version()}: ${name}: ${gaps.length} frames, interval ms `
        + `p50=${at(.5)} p95=${at(.95)} max=${at(1)}`);
      check(gaps.length > 20 * seconds, `${name}: only ${gaps.length} frames in ${seconds} s`);
    };
    const locked = () => tab.evaluate(() => document.pointerLockElement !== null);
    const size = () => tab.evaluate(() => [canvas.width, canvas.height].join('x'));

    // Leaves the session from its menu, where LEAVE is last, and checks that it had been running.
    const leave = async (name, seconds) => {
      ticks = 0;
      await press('Escape');
      await tab.waitForTimeout(300);
      await shot(`${name}-menu`);
      await press('ArrowUp');
      await press('Enter');
      await tab.waitForTimeout(1500);
      console.log(`${engine}: ${name} ran ${ticks} ticks`);
      check(ticks > 120 * seconds, `${name} ran only ${ticks} ticks`);
    };

    await tab.goto(`http://127.0.0.1:${server.address().port}/`);
    await tab.waitForFunction(() => !document.getElementById('play').disabled, null, {timeout: 30000});
    await tab.click('#play');
    await tab.waitForFunction(() => window.frames.length > 30, null, {timeout: 20000});
    await frames('title', 2);
    check(await size() === '1500x800', `the title's canvas is ${await size()}, not the page's 1500x800`);
    await shot('title');
    await press('Enter', 2); // SINGLE PLAYER, then START: Gothenburg Harbour.
    await tab.waitForTimeout(3000);
    await tab.keyboard.down('w');
    await frames('harbour', 5);
    check(await size() === '1500x800', `the harbour's canvas is ${await size()}, not the page's 1500x800`);
    await tab.keyboard.down('d');
    await tab.waitForTimeout(1000);
    await shot('harbour');
    await tab.keyboard.up('d');

    await tab.mouse.move(640, 400);
    await press('m');
    await tab.mouse.click(640, 400);
    await tab.waitForTimeout(500);
    const canLock = await locked();
    console.log(`${engine}: pointer lock ${canLock ? 'held' : 'NOT AVAILABLE in this run'}`);
    if (canLock) {
      for (let x = 640; x <= 760; x += 10) await tab.mouse.move(x, 400);
      await tab.waitForTimeout(500);
      await shot('mouse');
      // What the browser does on Esc: frees the pointer itself.
      await tab.evaluate(() => Document.prototype.exitPointerLock.call(document));
      await tab.waitForTimeout(500);
      await shot('menu-after-lost-lock');
      await press('Escape');
      await tab.waitForTimeout(1500);
    }
    await press('m');
    await tab.waitForTimeout(300);
    check(!await locked(), 'the pointer is still locked after M');
    await tab.keyboard.up('w');

    await tab.setViewportSize({width: 1000, height: 640});
    await tab.waitForTimeout(500);
    check(await size() === '1000x640', `canvas ${await size()} after resizing to 1000x640`);
    await shot('resized');
    await tab.setViewportSize({width: 1500, height: 800});
    await press('F11');
    await tab.waitForTimeout(1500);
    const full = await tab.evaluate(() => document.fullscreenElement !== null);
    console.log(`${engine}: fullscreen ${full ? 'entered' : 'NOT AVAILABLE in this run'}`);
    if (full) {
      await shot('fullscreen');
      await press('F11');
      await tab.waitForTimeout(1000);
      check(await tab.evaluate(() => document.fullscreenElement === null), 'F11 did not leave fullscreen');
    }

    await leave('harbour', 6);
    await shot('title-again');
    await press('Enter');
    await press('ArrowDown', 2); // From START past BACK to PLACE.
    await press('ArrowLeft');
    await tab.waitForTimeout(300);
    await shot('basin-chosen');
    await press('ArrowUp', 2);
    await press('Enter');
    await tab.waitForTimeout(1500);
    await tab.keyboard.down('w');
    await frames('basin', 3);
    await shot('basin');
    await tab.keyboard.up('w');
    await leave('basin', 3);
  } catch (error) {
    problems.push(String(error).slice(0, 500));
  } finally {
    await browser.close();
    server.close();
  }
  for (const problem of new Set(problems)) console.log(`${engine}: ${problem}`);
  console.log(`${problems.length ? 'FAIL' : 'pass'} ${engine} play_game`);
  return !problems.length;
}

(async () => {
  fs.mkdirSync(options.shots, {recursive: true});
  let passed = true;
  // One at a time: they share the graphics card, and the frame intervals are measured.
  for (const engine of options.browser.split(',')) passed = await play(engine) && passed;
  process.exit(passed ? 0 : 1);
})();

#!/usr/bin/env node
// Opens the page as an iPhone would: WebKit with a phone's screen and touch, without the pointer lock
// and fullscreen functions that Safari leaves out there. It taps through the title and drives with two
// fingers, sideways and upright. It does not show that a real phone can draw it.
//   node tests/web/play_phone.cjs [BUILD or URL] [--shots DIR]
'use strict';
const fs = require('fs'), path = require('path');
const playwright = require('playwright-core');
const {serve, launch} = require('./browser.cjs');

const args = process.argv.slice(2), at = args.indexOf('--shots');
const shots = at < 0 ? 'build-web/shots' : args.splice(at, 2)[1], page = args[0] ?? 'build-web';

// Several fingers at once, which Playwright has no function for: SDL reads these events.
const fingers = (tab, type, points) => tab.evaluate(([type, points]) => {
  const canvas = document.getElementById('canvas');
  for (const {id, x, y} of points)
    canvas.dispatchEvent(new PointerEvent(type, {pointerId: id, pointerType: 'touch', button: 0,
      buttons: type === 'pointerdown' ? 1 : 0, clientX: x, clientY: y, bubbles: true, cancelable: true}));
}, [type, points]);

// The colour of a screenshot at a position on the page.
const colour = (tab, png, {x, y}) => tab.evaluate(async ([data, x, y]) => {
  const image = await createImageBitmap(await (await fetch(`data:image/png;base64,${data}`)).blob());
  const canvas = new OffscreenCanvas(image.width, image.height), context = canvas.getContext('2d');
  context.drawImage(image, 0, 0);
  const scale = image.width / innerWidth;
  return [...context.getImageData(x * scale, y * scale, 1, 1).data.slice(0, 3)];
}, [png.toString('base64'), x, y]);
const HELD = [66, 103, 121]; // A pressed button's colour, a little transparent.
const lit = rgb => rgb.every((value, i) => Math.abs(value - HELD[i]) < 24);

async function visit(device, turned) {
  const problems = [], server = /^https?:/.test(page) ? null : await serve(page);
  const browser = await launch('webkit');
  let tab;
  try {
    const context = await browser.newContext(playwright.devices[device]), log = [];
    tab = await context.newPage();
    const shot = name => tab.screenshot({path: path.join(shots, `phone-${turned}-${name}.png`)});
    tab.on('console', message => log.push(message.text()));
    tab.on('pageerror', error => problems.push(`page error: ${error}`));
    await tab.addInitScript(() => {
      for (const name of ['exitPointerLock', 'pointerLockElement', 'exitFullscreen', 'fullscreenElement'])
        delete Document.prototype[name];
      for (const name of ['requestPointerLock', 'requestFullscreen']) delete Element.prototype[name];
    });
    await tab.goto(server ? `http://127.0.0.1:${server.address().port}/` : page);
    await tab.waitForFunction(() => !document.getElementById('play').disabled, null, {timeout: 30000});
    await tab.tap('#play');
    await tab.waitForTimeout(2500);
    await shot('title');
    const {width, height} = tab.viewportSize(), wide = width > height;
    const tap = async (x, y) => { await tab.touchscreen.tap(x, y); await tab.waitForTimeout(800); };
    // The title's rows from the bottom: an eighth of the short side each, with gaps and a margin.
    const unit = wide ? 2 : 1, row = Math.floor(Math.min(width, height) / unit / 8) * unit;
    const gap = Math.floor(row / unit / 5) * unit, margin = Math.floor(row / unit / 2) * unit;
    const up = n => height - margin - row / 2 - n * (row + gap);
    await tap(width / 2, up(3)); // SETUP
    await shot('setup');
    await tap(margin + row / 2, margin + row / 2); // Back
    await tap(width / 2, up(2)); // ROOMS
    await shot('rooms');
    await tap(margin + row / 2, margin + row / 2);
    await tap(width / 2, up(4) - (wide ? 0 : row / 4)); // PLAY
    await tab.waitForTimeout(4000);
    await shot('harbour');
    const side = wide ? 48 : 49, space = 4 * unit, low = height - space - side / 2;
    const forward = {id: 1, x: width - 40, y: low - side - space}, left = {id: 2, x: 40, y: low};
    await fingers(tab, 'pointerdown', [forward, left]);
    await tab.waitForTimeout(3000);
    const driving = await shot('driving');
    await fingers(tab, 'pointerup', [forward, left]);
    await tab.waitForTimeout(500);
    const coasting = await shot('coasting');
    for (const [name, {x, y}] of Object.entries({forward, left})) {
      const corner = {x: x - 12, y: y - 16}; // Beside the label.
      if (!lit(await colour(tab, driving, corner))) problems.push(`${name} did not take its finger`);
      if (lit(await colour(tab, coasting, corner))) problems.push(`${name} stayed down`);
    }
    await tap(24, 24); // MENU
    await shot('menu');
    if (!await tab.evaluate(() => document.body.classList.contains('playing')))
      problems.push(`the game stopped: ${await tab.textContent('#status')}`);
    if (process.env.VERBOSE) console.log(log.join('\n'));
  } catch (error) {
    problems.push(`${String(error).slice(0, 300)}; the page says: ` +
      await tab?.innerText('#start').catch(() => ''));
  } finally {
    await browser.close();
    server?.close();
  }
  problems.forEach(problem => console.error(`${turned}: ${problem}`));
  return problems.length;
}

(async () => {
  fs.mkdirSync(shots, {recursive: true});
  const problems = await visit('iPhone 15 landscape', 'sideways') + await visit('iPhone 15', 'upright');
  console.log(`${problems ? 'FAIL' : 'pass'} play_phone`);
  process.exit(problems ? 1 : 0);
})();

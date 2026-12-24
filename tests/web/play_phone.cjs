#!/usr/bin/env node
// Opens the page as an iPhone would: WebKit with a phone's screen and touch, without the pointer lock
// and fullscreen functions that Safari leaves out there. It does not show that a real phone can draw it.
//   node tests/web/play_phone.cjs [BUILD or URL] [--shots DIR]
'use strict';
const fs = require('fs'), path = require('path');
const playwright = require('playwright-core');
const {serve, launch} = require('./browser.cjs');

const args = process.argv.slice(2), at = args.indexOf('--shots');
const shots = at < 0 ? 'build-web/shots' : args.splice(at, 2)[1], page = args[0] ?? 'build-web';

(async () => {
  fs.mkdirSync(shots, {recursive: true});
  const problems = [], server = /^https?:/.test(page) ? null : await serve(page);
  const browser = await launch('webkit');
  try {
    const context = await browser.newContext(playwright.devices['iPhone 15 landscape']);
    const tab = await context.newPage(), log = [];
    const shot = name => tab.screenshot({path: path.join(shots, `phone-${name}.png`)});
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
    await tab.waitForTimeout(3000);
    await shot('title');
    // SINGLE PLAYER, from the middle of the 320x200 title at its scale.
    const {width, height} = tab.viewportSize();
    await tab.touchscreen.tap(width / 2 - 32, height / 2 + 15);
    await tab.waitForTimeout(1500);
    await shot('tapped');
    if (!await tab.evaluate(() => document.body.classList.contains('playing')))
      problems.push(`the game stopped: ${await tab.textContent('#status')}`);
    if (process.env.VERBOSE) console.log(log.join('\n'));
  } catch (error) {
    problems.push(`${String(error).slice(0, 300)}; the page says: ` +
      await browser.contexts()[0]?.pages()[0]?.innerText('#start').catch(() => ''));
  } finally {
    await browser.close();
    server?.close();
  }
  problems.forEach(problem => console.error(problem));
  console.log(`${problems.length ? 'FAIL' : 'pass'} play_phone`);
  process.exit(problems.length ? 1 : 0);
})();

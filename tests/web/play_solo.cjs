#!/usr/bin/env node
// Checks the browser build's sound, downloads and kept saves in real engines
// (docs/BROWSER_CLIENT_PLAN.md). It records what the page plays into WAV files: listen to them too.
//   node tests/web/play_solo.cjs [--build build-web] [--browser chromium,webkit,firefox] [--out DIR]
'use strict';
const fs = require('fs'), path = require('path');
const {serve, launch} = require('./browser.cjs');

const options = {build: 'build-web', browser: 'chromium,webkit,firefox', out: 'build-web/sound'};
const args = process.argv.slice(2);
while (args.length) {
  const name = args.shift().replace(/^--/, '');
  if (!(name in options) || !args.length) {
    console.error(`unknown option or missing value: ${name}`);
    process.exit(2);
  }
  options[name] = args.shift();
}
const DATA = '/home/web_user/.local/share/proteus';

// Copies what reaches the speakers, gaps included, while window.recording is an array.
function recordSound() {
  const connect = AudioNode.prototype.connect;
  const code = `registerProcessor('tap', class extends AudioWorkletProcessor {
    process([input]) { if (input.length) this.port.postMessage(input.map(side => side.slice())); return true; }
  });`;
  AudioNode.prototype.connect = function (target, ...rest) {
    if (target === this.context.destination) {
      window.soundRate = this.context.sampleRate;
      const url = URL.createObjectURL(new Blob([code], {type: 'text/javascript'}));
      this.context.audioWorklet.addModule(url).then(() => {
        const tap = new AudioWorkletNode(this.context, 'tap');
        tap.port.onmessage = event => window.recording?.push(event.data);
        connect.call(this, tap);
      });
    }
    return connect.call(this, target, ...rest);
  };
}

function wav(rate, left, right) {
  const bytes = Buffer.alloc(44 + left.length * 4);
  bytes.write('RIFF', 0); bytes.writeUInt32LE(36 + left.length * 4, 4); bytes.write('WAVEfmt ', 8);
  bytes.writeUInt32LE(16, 16); bytes.writeUInt16LE(1, 20); bytes.writeUInt16LE(2, 22);
  bytes.writeUInt32LE(rate, 24); bytes.writeUInt32LE(rate * 4, 28);
  bytes.writeUInt16LE(4, 32); bytes.writeUInt16LE(16, 34);
  bytes.write('data', 36); bytes.writeUInt32LE(left.length * 4, 40);
  for (let i = 0; i < left.length; ++i) [left, right].forEach((channel, c) =>
    bytes.writeInt16LE(Math.round(Math.max(-1, Math.min(1, channel[i])) * 32767), 44 + i * 4 + c * 2));
  return bytes;
}

async function check(engine) {
  const server = await serve(options.build), browser = await launch(engine), problems = [];
  const expect = (ok, what) => { if (!ok) problems.push(what); };
  const context = await browser.newContext({viewport: {width: 1280, height: 800}});
  let log = [], leaving = false;
  const allowed = [/^(Plugin .* ACTIVE|Local session:|Wake objects:|Loading world|Generated world|Resumed save|Saved |Save .* is current)/];
  const open = async (query = '') => {
    const tab = await context.newPage();
    tab.on('console', message => {
      log.push(message.text());
      // Firefox may say so of the sound thread's scripts when it takes a page down.
      if (leaving && /^\[JavaScript Warning: "Script terminated by timeout/.test(message.text())) return;
      if (!allowed.some(form => form.test(message.text())))
        problems.push(`message: ${message.text().slice(0, 300)}`);
    });
    tab.on('pageerror', error => problems.push(`page error: ${String(error).slice(0, 300)}`));
    await tab.addInitScript(recordSound);
    await tab.goto(`http://127.0.0.1:${server.address().port}/${query}`);
    return tab;
  };
  const reload = async tab => { leaving = true; await tab.reload(); };
  const close = async (tab, options) => { leaving = true; await tab.close(options); };
  const start = async tab => {
    await tab.waitForFunction(() => !document.getElementById('play').disabled, null, {timeout: 30000});
    leaving = false;
    await tab.click('#play');
    await tab.waitForTimeout(1500);
  };
  const press = async (tab, ...keys) => { for (const key of keys) await tab.keyboard.press(key, {delay: 60}); };
  const said = form => log.map(text => form.exec(text)).find(Boolean);
  const note = tab => tab.evaluate(() => document.getElementById('note').textContent);
  const settings = tab => tab.evaluate(file => Module.FS.analyzePath(file).exists
    && Module.FS.readFile(file, {encoding: 'utf8'}), `${DATA}/title.txt`);

  // Plays for SECONDS and reports the level and the silent gaps. A gap is 2 ms of exact zeros.
  const listen = async (tab, name, seconds) => {
    await tab.evaluate(() => { window.recording = []; });
    await tab.waitForTimeout(seconds * 1000);
    const {rate, blocks} = await tab.evaluate(() => {
      const blocks = window.recording.map(sides => sides.map(side => Array.from(side)));
      window.recording = null;
      return {rate: window.soundRate, blocks};
    });
    const [left, right] = [0, 1].map(side => blocks.flatMap(block => block[side]));
    const shortages = await tab.evaluate(() => Module.soundShortages);
    let power = 0, zeros = 0, gaps = 0;
    left.forEach((l, i) => {
      power += (l * l + right[i] * right[i]) / 2;
      zeros = l || right[i] ? 0 : zeros + 1;
      if (zeros === Math.round(rate * .002)) ++gaps;
    });
    const level = 10 * Math.log10(power / left.length);
    fs.writeFileSync(path.join(options.out, `${engine}-${name}.wav`), wav(rate, left, right));
    console.log(`${engine} ${browser.version()}: ${name}: ${(left.length / rate).toFixed(1)} s at ${rate} Hz, `
      + `${level.toFixed(1)} dBFS, ${gaps} gaps, ${shortages} shortages since the start`);
    return {seconds: left.length / rate, level, gaps};
  };

  try {
    let tab = await open();
    await start(tab);

    // A map that cannot be downloaded is reported on the title, and the next try gets it.
    await tab.route('**/assets/geometry/outer/**', route => route.abort());
    allowed.push(/^(Download failed|Cannot load the outer scenery|Failed to load resource|.*(NetworkError|due to access control|request failed|Web Inspector blocked))/);
    await press(tab, 'Enter', 'Enter');
    await tab.waitForTimeout(1500);
    expect(said(/^Download failed/), 'the blocked download was not noticed');
    await tab.screenshot({path: path.join(options.out, `${engine}-no-map.png`)});
    allowed.pop();
    await tab.unroute('**/assets/geometry/outer/**');

    // Gothenburg Harbour: music and engine.
    await press(tab, 'Enter');
    await tab.waitForTimeout(500);
    if (!await tab.evaluate(() => window.soundRate)) await press(tab, 'Enter');
    await tab.waitForTimeout(3000);
    await tab.keyboard.down('w');
    await tab.waitForTimeout(1000);
    const drive = await listen(tab, 'harbour', 10);
    await tab.keyboard.up('w');
    expect(drive.seconds > 9, `only ${drive.seconds} s of sound in 10 s`);
    expect(drive.level > -45, `the harbour is silent: ${drive.level} dBFS`);
    expect(!drive.gaps, `${drive.gaps} gaps in the harbour's sound`);

    // Back to the title. A changed setting survives closing the tab straight away.
    await press(tab, 'Escape');
    await tab.waitForTimeout(300);
    await press(tab, 'ArrowUp', 'Enter');
    await tab.waitForTimeout(1500);
    await press(tab, 'Enter', 'ArrowDown', 'ArrowDown', 'ArrowLeft'); // PLACE: the basin.
    await tab.waitForTimeout(200);
    await reload(tab);
    await start(tab);
    expect(/^location=basin$/m.test(await settings(tab)), 'the chosen place was lost in a reload');

    // A second tab says that it does not save, and leaves the first one's files alone.
    const second = await open();
    await start(second);
    expect(/another tab/.test(await note(second)), 'the second tab does not say that it cannot save');
    expect(/^location=basin$/m.test(await settings(second)), 'the second tab does not read the settings');
    await close(second);
    await tab.bringToFront();
    await press(tab, 'Enter', 'ArrowDown', 'ArrowDown', 'ArrowRight'); // Back to the harbour.
    await tab.waitForTimeout(200);
    await close(tab, {runBeforeUnload: true});
    await new Promise(done => setTimeout(done, 1000));
    tab = await open();
    await start(tab);
    const place = /^location=(.*)$/m.exec(await settings(tab));
    expect(place && place[1] !== 'basin', 'the chosen place was lost when the tab closed');
    await close(tab);

    // Working Harbour: drive, reload in the middle of it and go on from there.
    log = [];
    tab = await open('?arg=--title-start&arg=outer-working-harbour');
    await start(tab);
    await tab.waitForTimeout(3000);
    await tab.keyboard.down('w');
    await tab.waitForTimeout(5000);
    await tab.screenshot({path: path.join(options.out, `${engine}-work-before.png`)});
    await reload(tab);
    await start(tab);
    await tab.waitForTimeout(3000);
    await tab.screenshot({path: path.join(options.out, `${engine}-work-after.png`)});
    const resumed = said(/^Resumed save .* at tick (\d+)/);
    console.log(`${engine}: Working Harbour resumed at tick ${resumed ? resumed[1] : 'NONE'}`);
    expect(resumed && Number(resumed[1]) > 600, 'Working Harbour lost its progress in a reload');
    await close(tab);

    // The engine alone, so that the music cannot cover a gap in it.
    tab = await open('?arg=--title-start&arg=outer&arg=--soundtrack&arg=off');
    await start(tab);
    await tab.waitForTimeout(2000);
    await tab.keyboard.down('w');
    await tab.waitForTimeout(1500);
    const engineOnly = await listen(tab, 'engine', 6);
    expect(engineOnly.level > -45 && !engineOnly.gaps,
      `engine: ${engineOnly.level} dBFS, ${engineOnly.gaps} gaps`);
    await close(tab);

    // Lofoten has its own download and music.
    tab = await open('?arg=--title-start&arg=lofoten');
    await start(tab);
    await tab.waitForTimeout(4000);
    const lofoten = await listen(tab, 'lofoten', 8);
    expect(lofoten.level > -45 && !lofoten.gaps, `Lofoten: ${lofoten.level} dBFS, ${lofoten.gaps} gaps`);
    await close(tab);
  } catch (error) {
    problems.push(String(error).slice(0, 500));
  } finally {
    await browser.close();
    server.close();
  }
  for (const problem of new Set(problems)) console.log(`${engine}: ${problem}`);
  console.log(`${problems.length ? 'FAIL' : 'pass'} ${engine} play_solo`);
  return !problems.length;
}

(async () => {
  fs.mkdirSync(options.out, {recursive: true});
  let passed = true;
  for (const engine of options.browser.split(',')) passed = await check(engine) && passed; // Shared sound card.
  process.exit(passed ? 0 : 1);
})();

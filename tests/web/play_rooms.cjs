#!/usr/bin/env node
// A browser and native clients in one local room (docs/BROWSER_CLIENT_PLAN.md). Each engine finds no
// room at a wrong address, joins from the server list, drives beside a native bot, stays joined while
// its tab is hidden, leaves, and joins again by address. Then two browsers and two bots fill a
// deathmatch. Needs a build with -DPROTEUS_WEBRTC=ON for the server and the bots.
//   node tests/web/play_rooms.cjs [--build build-web] [--native build-rtc]
//     [--browser chromium,webkit,firefox] [--shots DIR]
'use strict';
const fs = require('fs'), net = require('net'), path = require('path');
const {spawn} = require('child_process');
const {serve, launch} = require('./browser.cjs');

const options = {build: 'build-web', native: 'build-rtc', browser: 'chromium,webkit,firefox',
  shots: 'build-web/shots'};
const args = process.argv.slice(2);
while (args.length) {
  const name = args.shift().replace(/^--/, '');
  if (!(name in options) || !args.length) {
    console.error(`unknown option or missing value: ${name}`);
    process.exit(2);
  }
  options[name] = args.shift();
}

const freePort = () => new Promise(done => {
  const server = net.createServer().listen(0, '127.0.0.1', () => {
    const {port} = server.address();
    server.close(() => done(port));
  });
});

// A native program whose output is kept.
function run(name, ...parameters) {
  const child = spawn(path.join(options.native, name), parameters.map(String));
  const program = {output: '', ended: null, stop: () => { child.kill('SIGINT'); return program.ended; }};
  for (const stream of [child.stdout, child.stderr]) stream.on('data', data => { program.output += data; });
  program.ended = new Promise(done => child.on('close', done));
  return program;
}

async function until(what, test, seconds = 15) {
  for (let i = 0; i < seconds * 20; ++i) {
    if (await test()) return;
    await new Promise(done => setTimeout(done, 50));
  }
  throw new Error(`waited ${seconds} s for ${what}`);
}

async function startRoom(...parameters) {
  const port = await freePort(); // UDP for native clients and TCP for browsers.
  const room = run('boat_server', '--bind', '127.0.0.1', '--port', port, '--rtc-port', port, '--no-lan',
    '--seconds', 240, ...parameters);
  await until('the room', () => /boat_server listening/.test(room.output));
  const [, protocol, physics] = /protocol (\d+), handling (\d+)/.exec(room.output);
  return Object.assign(room, {port, protocol: +protocol, physics: +physics});
}

const bot = (room, name, ...parameters) => run('boat_bot', '--connect', `127.0.0.1:${room.port}`, '--name',
  name, '--predict', '--seconds', 200, ...parameters);
const seats = room => +(/.*players: (\d)/s.exec(room.output)?.[1] ?? 0);

async function openTab(browser, address, engine, listed) {
  const context = await browser.newContext({viewport: {width: 1280, height: 800}});
  const tab = await context.newPage(), log = [];
  tab.on('console', message => log.push(message.text()));
  tab.on('pageerror', error => log.push(`page error: ${error}`));
  if (listed) {
    // The list takes only wss addresses, and this room has no certificate.
    await tab.route('**/servers.json', route => route.fulfill({json: {version: 1, servers: [{name: 'Local',
      description: 'Test room', websocket: 'wss://listed.example/room', ...listed}]}}));
    await tab.addInitScript(port => {
      const Socket = window.WebSocket;
      window.WebSocket = function (url) {
        return new Socket(String(url).startsWith('wss://listed.example') ? `ws://127.0.0.1:${port}` : url);
      };
      window.WebSocket.OPEN = Socket.OPEN;
      const Peer = window.RTCPeerConnection; // Asks no STUN server.
      window.RTCPeerConnection = function (configuration) {
        window.askedStun = configuration.iceServers.length > 0;
        return new Peer();
      };
    }, listed.port);
  }
  await tab.goto(address);
  await tab.waitForFunction(() => !document.getElementById('play').disabled, null, {timeout: 30000});
  await tab.click('#play');
  await tab.waitForTimeout(1500);
  const press = async (key, times = 1) => {
    for (let i = 0; i < times; ++i) await tab.keyboard.press(key, {delay: 60});
  };
  return {tab, log, press, context,
    shot: name => tab.screenshot({path: path.join(options.shots, `${engine}-${name}.png`)}),
    joins: () => log.filter(line => line.startsWith('Joined as slot')).length,
    // From the MULTIPLAYER panel's SERVER row.
    async join(room) {
      await press('ArrowDown');
      await press('Enter');
      await press('Backspace', 28);
      await tab.keyboard.type(room, {delay: 60});
      await press('Enter', 2);
    }};
}

// Fails on what a client reported at its end: messages it could not read, or a prediction gone wrong.
function clean(check, who, text) {
  const last = pattern => +([...text.matchAll(pattern)].pop()?.[1] ?? NaN);
  const bot = /boat_bot summary/.test(text);
  const snapshots = last(bot ? /snapshots=(\d+)/g : /network: (\d+) snapshots/g);
  const errors = last(bot ? /decode_errors=(\d+)/g : /(\d+) decode errors/g);
  console.log(`${who}: ${snapshots} snapshots, ${errors} decode errors`);
  check(snapshots > 100 && errors === 0, `${who} did not play cleanly`);
}

async function mixed(engine, address) {
  const problems = [], check = (ok, what) => { if (!ok) problems.push(what); };
  const room = await startRoom('--location', 'outer'), native = bot(room, 'native');
  const browser = await launch(engine);
  let lines = [];
  try {
    const {tab, log, press, shot, joins, join} = await openTab(browser, address, engine, room);
    lines = log;
    await press('ArrowDown');
    await press('Enter');
    await tab.waitForTimeout(300);
    await shot('rooms');
    await join('127.0.0.1:' + await freePort());
    await until('the failure', () => log.some(line => line.startsWith('Cannot connect: nothing answers')));
    await tab.waitForTimeout(700);
    await shot('rooms-failure');

    await press('ArrowDown');
    await press('Enter', 2); // MULTIPLAYER, then the listed server.
    await until('the browser to join', () => joins() === 1, 30);
    check(await tab.evaluate(() => window.askedStun), 'a public room was joined without STUN');
    await until('two players', () => seats(room) === 2);
    await tab.keyboard.down('w');
    await tab.waitForTimeout(4000);
    await shot('room');
    await tab.evaluate(() => { // As a browser hides a tab.
      window.shown = window.requestAnimationFrame;
      window.requestAnimationFrame = () => 0;
      Object.defineProperty(document, 'hidden', {value: true, configurable: true});
      document.dispatchEvent(new Event('visibilitychange'));
    });
    await tab.waitForTimeout(8000); // A room drops a silent player after 5 s.
    check(seats(room) === 2, 'the room dropped the hidden tab');
    await tab.evaluate(() => {
      window.requestAnimationFrame = window.shown;
      delete document.hidden;
      document.dispatchEvent(new Event('visibilitychange'));
    });
    await tab.waitForTimeout(1500);
    await shot('room-shown-again');
    await tab.keyboard.up('w');
    const leave = async () => {
      await press('Escape');
      await tab.waitForTimeout(300);
      await press('ArrowUp');
      await press('Enter');
      await until('the browser to leave', () => seats(room) === 1, 4); // Told, not timed out.
      await tab.waitForTimeout(1000);
    };
    await leave();
    clean(check, `${engine}, first visit`, log.join('\n'));
    await press('ArrowDown');
    await press('Enter');
    await tab.waitForTimeout(300);
    await join(`ws://127.0.0.1:${room.port}`);
    await until('the browser to join again', () => joins() === 2, 30);
    await tab.waitForTimeout(2000);
    await native.stop();
    await room.stop();
    await until('the page to notice', () => log.some(line => /^Disconnected:/.test(line)));
    console.log(`${engine}: ${log.find(line => /^Disconnected:/.test(line))}`);
    check(!log.some(line => /page error|Aborted/.test(line)), log.find(line => /page error|Aborted/.test(line)));
    clean(check, `${engine}'s native companion`, native.output);
    fs.writeFileSync(path.join(options.shots, `${engine}-rooms.log`),
      [log.join('\n'), room.output, native.output].join('\n----\n'));
  } catch (error) {
    problems.push(String(error).slice(0, 500));
    fs.writeFileSync(path.join(options.shots, `${engine}-rooms.log`), `${lines.join('\n')}\n----\n${room.output}`);
  } finally {
    await browser.close();
    await Promise.all([room.stop(), native.stop()]);
  }
  return problems;
}

async function full(engines, address) {
  const problems = [], check = (ok, what) => { if (!ok) problems.push(what); };
  const room = await startRoom('--mode', 'deathmatch', '--round-seconds', 10);
  const bots = [bot(room, 'one', '--hunt'), bot(room, 'two', '--hunt')], browsers = [], tabs = [];
  try {
    for (const engine of engines) {
      browsers.push(await launch(engine));
      const player = await openTab(browsers.at(-1), address, engine);
      tabs.push(player);
      await player.press('ArrowDown');
      await player.press('Enter');
      await player.join(`127.0.0.1:${room.port}`);
      await until(`${engine} to join`, () => player.joins() === 1);
      await player.tab.keyboard.down('w');
      await player.tab.keyboard.down('Space');
    }
    await until('four players', () => seats(room) === 4);
    const fifth = bot(room, 'fifth', '--expect-reject');
    check(await fifth.ended === 0, `a fifth player was not refused: ${fifth.output}`);
    await until('a whole round', () => /round 2 start/.test(room.output), 40);
    for (const [i, {shot, tab, press}] of tabs.entries()) {
      await shot('deathmatch');
      await tab.keyboard.up('w');
      await tab.keyboard.up('Space');
      await press('Escape');
      await tab.waitForTimeout(300);
      await press('ArrowUp');
      await press('Enter');
      await until('the browser to leave', () => seats(room) === 3 - i, 4);
    }
    for (const {tab} of tabs) await tab.waitForTimeout(500);
    tabs.forEach(({log}, i) => clean(check, `${engines[i]} in deathmatch`, log.join('\n')));
    for (const one of bots) { await one.stop(); clean(check, 'native in deathmatch', one.output); }
    await room.stop();
    check(/malformed=0 forbidden=0/.test(room.output), 'the room saw bad messages');
    fs.writeFileSync(path.join(options.shots, 'deathmatch-rooms.log'), room.output);
  } catch (error) {
    problems.push(String(error).slice(0, 500));
    fs.writeFileSync(path.join(options.shots, 'deathmatch-rooms.log'), room.output
      + tabs.map(({log}) => log.join('\n')).join('\n----\n'));
  } finally {
    for (const browser of browsers) await browser.close();
    await Promise.all([room, ...bots].map(program => program.stop()));
  }
  return problems;
}

(async () => {
  fs.mkdirSync(options.shots, {recursive: true});
  const server = await serve(options.build), address = `http://127.0.0.1:${server.address().port}/`;
  const engines = options.browser.split(',');
  // Rooms have their own ports, and nothing is measured, so the engines run at the same time.
  const runs = engines.map(engine => [engine, mixed(engine, address)]);
  await Promise.all(runs.map(([, problems]) => problems));
  runs.push(['deathmatch', full([engines[0], engines.at(-1)], address)]);
  let passed = true;
  for (const [name, result] of runs) {
    const problems = await result;
    for (const problem of new Set(problems)) console.log(`${name}: ${problem}`);
    console.log(`${problems.length ? 'FAIL' : 'pass'} ${name} play_rooms`);
    passed &&= !problems.length;
  }
  server.close();
  process.exit(passed ? 0 : 1);
})();

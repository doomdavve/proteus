#!/usr/bin/env node
// Joins the published room from the published page, as a player would. It takes a seat for some seconds.
//   node tests/web/play_hosted.cjs [URL] [--browser chromium,webkit,firefox] [--shots DIR]
'use strict';
const fs = require('fs'), path = require('path');
const {launch} = require('./browser.cjs');

const options = {browser: 'chromium,webkit,firefox', shots: 'build-web/shots'};
let address = 'https://wake.davve.net/';
const args = process.argv.slice(2);
while (args.length) {
  const arg = args.shift(), name = arg.replace(/^--/, '');
  if (arg === name) address = arg;
  else if (name in options && args.length) options[name] = args.shift();
  else {
    console.error(`unknown option or missing value: ${arg}`);
    process.exit(2);
  }
}

async function visit(engine) {
  const problems = [], log = [], browser = await launch(engine);
  try {
    const tab = await (await browser.newContext({viewport: {width: 1280, height: 800}})).newPage();
    tab.on('console', message => log.push(message.text()));
    tab.on('pageerror', error => log.push(`page error: ${error}`));
    await tab.addInitScript(() => {
      const Peer = window.RTCPeerConnection;
      window.RTCPeerConnection = function (configuration) { return window.peer = new Peer(configuration); };
    });
    const press = key => tab.keyboard.press(key, {delay: 60});
    await tab.goto(address);
    await tab.waitForFunction(() => !document.getElementById('play').disabled, null, {timeout: 60000});
    await tab.click('#play');
    await tab.waitForTimeout(3000); // The title and the server list.
    await press('ArrowDown');
    await press('Enter');
    await tab.waitForTimeout(500);
    await tab.screenshot({path: path.join(options.shots, `${engine}-hosted-list.png`)});
    await press('Enter');
    for (let i = 0; i < 600 && !log.some(line => line.startsWith('Joined as slot')); ++i)
      await tab.waitForTimeout(50);
    if (!log.some(line => line.startsWith('Joined as slot'))) throw new Error('did not join in 30 s');
    await tab.keyboard.down('w');
    await tab.waitForTimeout(8000);
    await tab.keyboard.up('w');
    await tab.screenshot({path: path.join(options.shots, `${engine}-hosted-room.png`)});
    const route = await tab.evaluate(async () => {
      const stats = [...(await window.peer.getStats()).values()];
      const pair = stats.find(s => s.type === 'candidate-pair' && s.state === 'succeeded' && s.nominated);
      const type = id => stats.find(s => s.id === id)?.candidateType;
      return pair && `${type(pair.localCandidateId)} to ${type(pair.remoteCandidateId)}, ` +
        `${Math.round(pair.currentRoundTripTime * 1000)} ms`;
    });
    await press('Escape');
    await tab.waitForTimeout(300);
    await press('ArrowUp');
    await press('Enter');
    await tab.waitForTimeout(1500);
    // The last report: the page leaves and joins again when it first has to download the map.
    const [, snapshots, errors] =
      [...log.join('\n').matchAll(/network: (\d+) snapshots.*?(\d+) decode errors/g)].pop() ?? [];
    console.log(`${engine}: ${route}; ${snapshots} snapshots, ${errors} decode errors`);
    if (!(snapshots > 100 && +errors === 0)) problems.push('did not play cleanly');
    problems.push(...log.filter(line => /page error|Aborted/.test(line)));
  } catch (error) {
    problems.push(String(error).slice(0, 500));
  } finally {
    fs.writeFileSync(path.join(options.shots, `${engine}-hosted.log`), log.join('\n'));
    await browser.close();
  }
  return problems.map(problem => `${engine}: ${problem}`);
}

(async () => {
  fs.mkdirSync(options.shots, {recursive: true});
  const problems = [];
  for (const engine of options.browser.split(',')) problems.push(...await visit(engine)); // One seat at a time.
  problems.forEach(problem => console.error(problem));
  process.exit(problems.length ? 1 : 0);
})();

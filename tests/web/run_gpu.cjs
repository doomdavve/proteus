#!/usr/bin/env node
// Runs programs of the browser build in real browser engines (docs/BROWSER_CLIENT_PLAN.md).
//   npm ci --prefix tests/web && npx --prefix tests/web playwright-core install chromium webkit firefox
//   node tests/web/run_gpu.cjs                                  both GPU validators, every engine
//   node tests/web/run_gpu.cjs --browser firefox web_frame_cost 320 200
// Options: --build DIR (build-web), --browser NAME[,NAME] (chromium,webkit,firefox; chrome is the
// installed Google Chrome), --files DIR to keep what a program wrote to /out, --seconds N.
// Firefox opens a window: its headless mode has no WebGPU.
'use strict';
const fs = require('fs'), http = require('http'), path = require('path');
const playwright = require('playwright-core');

const options = {build: 'build-web', browser: 'chromium,webkit,firefox', files: '', seconds: '60'};
const args = process.argv.slice(2);
while (args[0]?.startsWith('--')) {
  const name = args.shift().slice(2);
  if (!(name in options) || !args.length) {
    console.error(`unknown option or missing value: --${name}`);
    process.exit(2);
  }
  options[name] = args.shift();
}
const programs = args.length ? [args] : [['validate_gpu_sdl', '--window'], ['validate_gpu_sdl_sea']];
const types = {'.js': 'text/javascript', '.wasm': 'application/wasm'};

const page = ([program, ...programArgs]) => `<!doctype html><link rel=icon href="data:,">
<canvas id=canvas width=640 height=400></canvas><script>
window.exitStatus = null;
var Module = {canvas: document.getElementById('canvas'), arguments: ${JSON.stringify(programArgs)},
  preRun: [() => Module.FS.mkdir('/out')], print: t => console.log(t), printErr: t => console.log(t),
  onExit: code => { window.exitStatus = code; }, onAbort: why => { window.exitStatus = 'abort: ' + why; }};
</script><script src="/${program}.js"></script>`;

function serve(command) {
  const server = http.createServer((request, response) => {
    const url = request.url.split('?')[0];
    if (url === '/') {
      response.setHeader('content-type', 'text/html');
      return response.end(page(command));
    }
    const file = path.join(options.build, path.basename(url));
    if (!fs.existsSync(file)) {
      response.statusCode = 404;
      return response.end();
    }
    response.setHeader('content-type', types[path.extname(file)] || 'application/octet-stream');
    fs.createReadStream(file).pipe(response);
  });
  return new Promise(done => server.listen(0, '127.0.0.1', () => done(server)));
}

function launch(engine) {
  if (engine === 'webkit') return playwright.webkit.launch();
  if (engine === 'firefox') {
    return playwright.firefox.launch({headless: false,
      firefoxUserPrefs: {'dom.webgpu.enabled': true, 'gfx.webgpu.ignore-blocklist': true}});
  }
  return playwright.chromium.launch({channel: engine, args: ['--enable-unsafe-webgpu']});
}

async function run(engine, command) {
  const server = await serve(command);
  let browser, status = 'timeout';
  try {
    browser = await launch(engine);
    const tab = await browser.newPage();
    const say = text => console.log(`${engine} ${browser.version()}: ${text}`);
    tab.on('console', message => say(message.text()));
    tab.on('pageerror', error => say(`page error: ${error}`));
    await tab.goto(`http://127.0.0.1:${server.address().port}/`);
    await tab.waitForFunction(() => window.exitStatus !== null, null,
      {timeout: Number(options.seconds) * 1000, polling: 200}).catch(() => {});
    status = await tab.evaluate(() => window.exitStatus) ?? 'timeout';
    if (options.files) {
      const files = await tab.evaluate(() => Object.fromEntries(Module.FS.readdir('/out')
        .filter(name => name[0] !== '.').map(name => [name, Array.from(Module.FS.readFile('/out/' + name))])));
      fs.mkdirSync(options.files, {recursive: true});
      for (const [name, bytes] of Object.entries(files)) {
        fs.writeFileSync(path.join(options.files, `${engine}-${name}`), Buffer.from(bytes));
      }
    }
  } catch (error) {
    status = String(error);
  } finally {
    await browser?.close();
    server.close();
  }
  console.log(`${status === 0 ? 'pass' : 'FAIL'} ${engine} ${command.join(' ')}${status === 0 ? '' : `: ${status}`}`);
  return status === 0;
}

(async () => {
  let passed = true;
  // One at a time, so that programs that measure time do not disturb each other.
  for (const command of programs) {
    for (const engine of options.browser.split(',')) passed = await run(engine, command) && passed;
  }
  process.exit(passed ? 0 : 1);
})();

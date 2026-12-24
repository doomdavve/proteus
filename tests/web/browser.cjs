// Shared by the browser runs: a server for the build directory and the three engines.
'use strict';
const fs = require('fs'), http = require('http'), path = require('path');
const playwright = require('playwright-core');
const types = {'.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm'};

// Serves the files of BUILD on a free local port, with PAGE (or index.html) at /.
function serve(build, page) {
  const server = http.createServer((request, response) => {
    const url = request.url.split('?')[0];
    if (url === '/' && page) {
      response.setHeader('content-type', 'text/html');
      return response.end(page);
    }
    const file = path.join(build, path.normalize(url === '/' ? '/index.html' : url)); // Never above it.
    if (!fs.statSync(file, {throwIfNoEntry: false})?.isFile()) {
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

module.exports = {serve, launch};

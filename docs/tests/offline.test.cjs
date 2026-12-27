const {test} = require('node:test');
const assert = require('node:assert/strict');
const vm = require('node:vm');
const fs = require('node:fs');
const path = require('node:path');

test('precache, offline reload, and online refresh work under the GitHub Pages path', async () => {
  const scope = 'https://example.github.io/FootpodMimic/';
  const handlers = {};
  const files = new Map();
  const response = body => ({ok: true, body, clone() { return response(this.body); }});
  const cache = {
    async addAll(paths) { for (const file of paths) files.set(new URL(file, scope).href, response(`cached ${file}`)); },
    async match(url) { return files.get(url); },
    async put(url, value) { files.set(url, value); }
  };
  let online = false;
  const self = {registration: {scope}, clients: {async claim() {}},
    addEventListener(type, handler) { handlers[type] = handler; }};
  const caches = {async open() { return cache; }, async keys() { return []; }};
  vm.runInNewContext(fs.readFileSync(path.join(__dirname, '../service-worker.js'), 'utf8'), {
    self, caches, URL, fetch: async () => { if (!online) throw Error('offline'); return response('updated'); }
  });
  let pending;
  handlers.install({waitUntil(promise) { pending = promise; }});
  await pending;
  async function request(url) {
    let result;
    handlers.fetch({request: {method: 'GET', url}, respondWith(promise) { result = promise; }});
    return result;
  }
  for (const file of ['', 'index.html', 'style.css', 'app.js', 'calculator.js']) {
    assert.match((await request(scope + file)).body, /^cached /);
  }
  assert.equal(await request('https://example.com/other'), undefined);
  online = true;
  assert.equal((await request(scope + 'app.js')).body, 'updated');
  online = false;
  assert.equal((await request(scope + 'app.js')).body, 'updated');
});

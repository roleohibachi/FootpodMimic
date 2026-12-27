const {test} = require('node:test');
const assert = require('node:assert/strict');
const vm = require('node:vm');
const fs = require('node:fs');
const path = require('node:path');

function setup(initial = 686) {
  const els = {};
  for (const id of ['connect', 'save', 'value', 'current', 'status', 'form']) {
    els[id] = {disabled: false, value: '', textContent: '', handlers: {},
      classList: {toggle() {}}, addEventListener(event, fn) { this.handlers[event] = fn; }};
  }
  let stored = initial;
  const char = {
    async readValue() { const a = new DataView(new ArrayBuffer(2)); a.setUint16(0, stored, true); return a; },
    async writeValueWithResponse(a) { stored = new DataView(a.buffer).getUint16(0, true); }
  };
  const device = { gatt: {connected: true, async connect() {return {
    async getPrimaryService() {return {async getCharacteristic() {return char;}};}
  };}, disconnect() {}}, addEventListener(event, fn) {this[event] = fn;} };
  const bluetooth = {async requestDevice() {return device;}};
  vm.runInNewContext(fs.readFileSync(path.join(__dirname, '../app.js'), 'utf8'), {
    document: {querySelector(selector) {return els[selector.slice(1)];}},
    navigator: {bluetooth}, console, Uint8Array, DataView, Number, Error
  });
  return {els, device, get stored() {return stored;}};
}

test('connect, save, read back, reject invalid input, and disconnect', async () => {
  const env = setup();
  await env.els.connect.handlers.click();
  assert.equal(env.els.current.textContent, '686');
  assert.equal(env.els.save.disabled, false);
  env.els.value.value = '700';
  await env.els.form.handlers.submit({preventDefault() {}});
  assert.equal(env.stored, 700);
  assert.equal(env.els.current.textContent, '700');
  env.els.value.value = '2001';
  await env.els.form.handlers.submit({preventDefault() {}});
  assert.equal(env.stored, 700);
  assert.match(env.els.status.textContent, /whole number/);
  env.device.gattserverdisconnected();
  assert.equal(env.els.save.disabled, true);
  assert.equal(env.els.current.textContent, '—');
});

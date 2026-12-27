'use strict';
const SERVICE = '6b9f9100-6b75-4b5b-9b4e-5fd7e4360c99';
const VALUE = '6b9f9101-6b75-4b5b-9b4e-5fd7e4360c99';
const connect = document.querySelector('#connect');
const save = document.querySelector('#save');
const value = document.querySelector('#value');
const current = document.querySelector('#current');
const status = document.querySelector('#status');
let device;
let characteristic;
let busy = false;
function message(text, error = false) {
  status.textContent = text;
  status.classList.toggle('error', error);
}
function controls() {
  connect.disabled = busy;
  save.disabled = busy || !characteristic;
  value.disabled = busy || !characteristic;
}
function disconnected() {
  characteristic = null;
  current.textContent = '—';
  value.value = '';
  controls();
  message('Disconnected. Connect again to change the setting.');
}
async function readValue() {
  const result = await characteristic.readValue();
  if (result.byteLength !== 2) throw new Error('Unexpected response from the sensor.');
  const mm = result.getUint16(0, true);
  if (mm < 100 || mm > 2000) throw new Error('The sensor returned an invalid calibration value.');
  current.textContent = String(mm);
  value.value = String(mm);
  return mm;
}
connect.addEventListener('click', async () => {
  if (!navigator.bluetooth) {
    message('Bluetooth is unavailable here. On Android, open this page in Chrome over HTTPS.', true);
    return;
  }
  try {
    busy = true;
    controls();
    if (device?.gatt.connected) {
      device.gatt.disconnect();
      device = null;
      disconnected();
    }
    device = await navigator.bluetooth.requestDevice({
      filters: [{ services: [0x1814] }], optionalServices: [SERVICE]
    });
    const selected = device;
    selected.addEventListener('gattserverdisconnected', () => {
      if (device === selected) disconnected();
    }, { once: true });
    const server = await device.gatt.connect();
    const service = await server.getPrimaryService(SERVICE);
    characteristic = await service.getCharacteristic(VALUE);
    await readValue();
    message('Connected. Your current calibration is shown below.');
  } catch (error) {
    if (device?.gatt.connected) device.gatt.disconnect();
    disconnected();
    message(error.name === 'NotFoundError' ? 'No sensor selected, or calibration is unavailable on this firmware.' : `Could not connect: ${error.message}`, true);
  } finally {
    busy = false;
    controls();
  }
});
document.querySelector('#form').addEventListener('submit', async event => {
  event.preventDefault();
  const mm = Number(value.value);
  if (!characteristic || !Number.isInteger(mm) || mm < 100 || mm > 2000) {
    message('Enter a whole number from 100 to 2000.', true);
    return;
  }
  try {
    busy = true;
    controls();
    const bytes = new Uint8Array(2);
    new DataView(bytes.buffer).setUint16(0, mm, true);
    await characteristic.writeValueWithResponse(bytes);
    const stored = await readValue();
    if (stored !== mm) throw new Error('The saved value did not match.');
    message(`Saved ${stored} mm per pulse to the sensor.`);
  } catch (error) {
    message(`Could not save: ${error.message}`, true);
  } finally {
    busy = false;
    controls();
  }
});

// The calibration page can then be reopened without an internet connection.
if ('serviceWorker' in navigator) {
  navigator.serviceWorker.register('./service-worker.js').catch(error => {
    console.warn('Offline support could not be enabled:', error);
  });
}

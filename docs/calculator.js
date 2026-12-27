'use strict';

// Pace is minutes per unit of distance; speed is distance per unit of time.
function parseReading(text, type) {
  const input = text.trim();
  if (type === 'pace' && /^\d+:\d{2}(?:\.\d+)?$/.test(input)) {
    const [minutes, seconds] = input.split(':').map(Number);
    return seconds < 60 ? minutes + seconds / 60 : NaN;
  }
  if (!/^(?:\d+(?:\.\d*)?|\.\d+)$/.test(input)) return NaN;
  return Number(input);
}

function calculate(current, treadmill, sensor, type) {
  const actual = parseReading(treadmill, type);
  const reported = parseReading(sensor, type);
  if (!Number.isFinite(current) || current <= 0 || !Number.isFinite(actual) ||
      !Number.isFinite(reported) || actual <= 0 || reported <= 0 ||
      !['pace', 'speed'].includes(type)) return null;
  const ratio = type === 'pace' ? reported / actual : actual / reported;
  const setting = Math.round(current * ratio);
  if (!Number.isFinite(setting)) return null;
  return {percent: (ratio - 1) * 100, setting};
}

if (typeof module !== 'undefined') module.exports = {parseReading, calculate};
if (typeof document !== 'undefined') {
  const type = document.querySelector('#reading-type');
  const treadmill = document.querySelector('#treadmill-reading');
  const sensor = document.querySelector('#sensor-reading');
  const help = document.querySelector('#reading-help');
  const result = document.querySelector('#calculation-result');
  const current = document.querySelector('#current');
  function update() {
    const pace = type.value === 'pace';
    help.textContent = pace
      ? 'Use the same distance unit for both paces. Enter minutes:seconds (e.g. 10:30) or decimal minutes.'
      : 'Use the same units for both speeds, such as km/h or mph.';
    treadmill.inputMode = sensor.inputMode = pace ? 'text' : 'decimal';
    treadmill.placeholder = pace ? 'e.g. 10:00' : 'e.g. 10.0';
    sensor.placeholder = pace ? 'e.g. 9:48' : 'e.g. 10.2';
    if (current.textContent === '—') {
      result.textContent = 'Connect the sensor and enter both readings to calculate a new setting.';
      return;
    }
    if (!treadmill.value.trim() || !sensor.value.trim()) {
      result.textContent = 'Enter both readings to calculate a new setting.';
      return;
    }
    const answer = calculate(Number(current.textContent), treadmill.value, sensor.value, type.value);
    if (!answer) {
      result.textContent = 'Enter two valid readings greater than zero.';
      return;
    }
    const change = answer.percent.toFixed(1);
    result.textContent = `Change: ${answer.percent > 0 ? '+' : ''}${change}%. New setting: ${answer.setting} mm per pulse.` +
      (answer.setting < 100 || answer.setting > 2000 ? ' This is outside the allowed range of 100–2000; check your readings.' : ' Enter this value above to save it.');
  }
  for (const input of [type, treadmill, sensor]) input.addEventListener('input', update);
  new MutationObserver(update).observe(current, {childList: true, characterData: true, subtree: true});
  update();
}

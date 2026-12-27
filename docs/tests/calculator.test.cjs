const {test} = require('node:test');
const assert = require('node:assert/strict');
const {calculate, parseReading} = require('../calculator.js');

test('speed readings produce the expected lower calibration', () => {
  const result = calculate(686, '10.0', '10.2', 'speed');
  assert.equal(result.setting, 673);
  assert.ok(Math.abs(result.percent - -1.9608) < 0.001);
});
test('pace readings reverse the speed ratio and accept decimal minutes', () => {
  assert.equal(calculate(686, '10:00', '9:48', 'pace').setting, 672);
  assert.equal(calculate(686, '10', '9.8', 'pace').setting, 672);
  assert.equal(calculate(686, '9:00', '10:00', 'pace').setting, 762);
});
test('invalid or zero readings are rejected', () => {
  for (const reading of ['', '0', '-2', '1:60', '1:2', 'Infinity', '2 mph']) {
    assert.equal(calculate(686, reading, '10', 'pace'), null, reading);
  }
  assert.equal(parseReading('1:30', 'speed'), NaN);
});

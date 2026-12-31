const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

const source = fs.readFileSync('web/js/radio_diagnostics.js', 'utf8');
const { addRadioFrame, radioLogFields } = vm.runInNewContext(source + '\n({addRadioFrame, radioLogFields})');
const example = JSON.parse(fs.readFileSync('web/sim.json')).radioExamples[2];

test('a burst retains the strongest measured frame and handles millis rollover', () => {
  const history = [];
  for (const [ms, rssi, shortUs] of [[0xffffff80, undefined, 399], [10, -63, 401], [120, -84, 412]]) {
    addRadioFrame(history, { ...example, ms, rssi, shortUs });
  }
  assert.equal(history.length, 1);
  assert.equal(history[0].frames, 3);
  assert.equal(history[0].rssi, -63);
  assert.equal(history[0].shortUs, 401);
  assert.equal(history[0].ms, 120);
});

test('serial, source mask, button or a pause starts a new entry and history stays bounded', () => {
  const history = [];
  let frame = { ...example, ms: 0 };
  for (const change of [{}, { serial: 1 }, { mask: 0 }, { button: 4 }, { ms: 500 }]) {
    frame = { ...frame, ...change };
    addRadioFrame(history, frame);
  }
  assert.equal(history.length, 5);
  for (let serial = 2; serial <= 200; ++serial) addRadioFrame(history, { ...frame, serial });
  assert.equal(history.length, 128);
  assert.equal(history[0].serial, 200);
  assert.equal(history.at(-1).serial, 73);
});

test('plain text preserves leading zeros, zero masks, missing RSSI and the burst count', () => {
  const frame = { ...example, time: '2026-01-01T19:02:09', mask: 0, rssi: null, frames: 3 };
  assert.equal(radioLogFields(frame).join('  '), '19:02:09  0x0C7C000F  UP  00000000 00000000  —  ×3');
  assert.equal(radioLogFields({ ...frame, mask: 0x8001 })[3], '10000000 00000001');
});

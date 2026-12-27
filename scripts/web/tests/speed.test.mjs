import assert from 'node:assert/strict';
import test from 'node:test';
import { createSpeedControl } from '../../../web/js/speed.js';

function open(saved) {
  const storage = { value: saved, getItem: () => storage.value ?? null, setItem: (key, value) => { storage.value = value; } };
  const slider = { on: {}, addEventListener: (type, run) => { slider.on[type] = run; } };
  slider.move = (value) => { slider.value = value; slider.on.input(); };
  const page = { storage, slider, output: {}, element: {}, logged: [], onChanged: (speed) => page.logged.push(speed) };
  createSpeedControl(page);
  return page;
}

test('the speed also counts for the next clip and the next visit', () => {
  const page = open();
  assert.equal(page.element.playbackRate, 1);
  page.slider.move('1.7');
  assert.deepEqual(page.element, { defaultPlaybackRate: 1.7, playbackRate: 1.7 });
  assert.equal(page.output.textContent, '1.7x');
  assert.deepEqual(page.logged, [], 'not while it moves');
  page.slider.on.change();
  assert.deepEqual(page.logged, [1.7]);
  assert.equal(open(page.storage.value).element.playbackRate, 1.7);
});

test('a saved speed out of range or not a number is not used', () => {
  assert.equal(open('9').element.playbackRate, 2.5);
  assert.equal(open('0.2').element.playbackRate, 1);
  assert.equal(open('junk').element.playbackRate, 1);
});

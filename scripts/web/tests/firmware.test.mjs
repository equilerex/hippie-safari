// The built wasm, driven through the same bridge as the page, on a made-up card.
// Run: npm run wasm, then npm run test:web.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import test from 'node:test';
import { fileURLToPath } from 'node:url';
import { bootFirmware, SECRET_BUTTON } from '../../../web/js/firmware.js';
import { createHolds } from '../../../web/js/controls.js';
import { buildShortcuts, replacedTitles } from '../../../web/js/time-panel.js';
import { readPositions, savePosition } from '../../../web/js/positions.js';
import { epochFromInput, wallEpoch } from '../../../web/js/wallclock.js';

const build = new URL('../../../web/build/firmware.mjs', import.meta.url);
assert.ok(fs.existsSync(build), 'Not built. Run: npm run wasm');
const { default: createModule } = await import(build);

const at = (text) => epochFromInput(text);
const window_ = (start, end) => ({ startDateTime: `${start}:00Z`, endDateTime: `${end}:00Z` });

function card() {
  const clips = [
    'types/01_alpha/default/A1.wav', 'types/01_alpha/default/A2.wav',
    'types/02_beta/default/B1.mp3', 'types/02_beta/default/B2.wav',
    'types/02_beta/new-year/BN.wav',
    'types/03_gamma/default/C1.wav', 'types/03_gamma/special/CS.wav', 'types/03_gamma/friday/CF.wav',
    'types/03_gamma/friday/ignored.ogg',
    'easter-egg/FAST_CLICK_PAIR/PAIR.wav', 'easter-egg/SHRUG/SHRUG.wav', 'easter-egg/SECRET_BUTTON/SECRET.mp3',
    'easter-egg/SECRET_BUTTON/new-year/SN.wav',
  ].map((relative) => ({ path: `/audio/${relative}`, url: `generated/audio/${relative}`, durationMs: 1500 }));
  const config = (folder, json) => ({ path: `/audio/types/${folder}/config.json`, text: JSON.stringify(json) });
  return {
    clips,
    files: [
      config('02_beta/new-year', { prepend: true, timeWindows: [window_('2027-01-01T00:00', '2027-01-02T23:59')] }),
      // No clips in this one: it falls back to the default clips
      config('01_alpha/new-year', { priority: 10, timeWindows: [window_('2027-01-01T00:00', '2027-01-02T23:59')] }),
      { path: '/audio/easter-egg/SECRET_BUTTON/new-year/config.json',
        text: JSON.stringify({ append: true, timeWindows: [window_('2027-01-01T00:00', '2027-01-02T23:59')] }) },
      config('03_gamma/special', { priority: 10, timeWindows: [window_('2027-03-01T00:00', '2027-03-01T23:59')] }),
      config('03_gamma/friday', { timeWindows: [{ days: ['friday'], startTime: '22:00', endTime: '23:00' }] }),
    ],
  };
}

async function boot(start = at('2026-06-01T12:00'), positions = {}) {
  const box = { millis: 100000, epoch: start, played: [], display: [], log: [], playId: 0 };
  box.firmware = await bootFirmware({
    createModule,
    manifest: card(),
    positions,
    onPosition: (key, value) => { positions[key] = value; },
    millis: () => box.millis,
    epoch: () => box.epoch,
    player: {
      play: (clip, id) => {
        box.played.push(clip.path.split('/').pop());
        box.playId = id;
      },
      stop: () => {},
    },
    onLog: (line) => box.log.push(JSON.parse(line)),
    onDisplay: (line1, line2) => box.display.push(`${line1}|${line2}`),
  });
  box.wait = (ms) => {
    for (let passed = 0; passed < ms; passed += 10) {
      box.millis += 10;
      box.firmware.update();
    }
  };
  box.click = (button) => {
    box.firmware.button(button, true);
    box.wait(80);
    box.firmware.button(button, false);
    box.wait(400);
  };
  return box;
}

test('boots with mp3 and wav clips of every folder', async () => {
  const box = await boot();
  assert.deepEqual(box.firmware.types, ['01_alpha', '02_beta', '03_gamma']);
  assert.equal(box.display.at(-1), 'Hippy Safari|');
  box.click(1);
  box.click(1);
  box.click(1);
  assert.deepEqual(box.played, ['B1.mp3', 'B2.wav', 'B1.mp3']);
});

test('the firmware draws the screen, and only when it changes', async () => {
  const box = await boot();
  const lit = (picture) => picture.reduce((sum, byte) => sum + byte.toString(2).replaceAll('0', '').length, 0);
  const picture = () => Uint8Array.from(box.firmware.screen());
  const waiting = picture();
  assert.equal(waiting.length, 1024);
  assert.ok(lit(waiting) > 300);
  assert.equal(box.firmware.screen(), null);
  box.firmware.showReplay('Some clip.wav');
  assert.notDeepEqual(picture(), waiting);
  box.firmware.showReplay('');
  assert.deepEqual(picture(), waiting);
  box.click(0);
  const playing = picture();
  box.wait(1000);
  assert.notDeepEqual(picture(), playing);  // The play button moves
});

test('A, B, A plays A1, B1, A2', async () => {
  const box = await boot();
  box.click(0);
  box.click(1);
  box.click(0);
  assert.deepEqual(box.played, ['A1.wav', 'B1.mp3', 'A2.wav']);
  assert.equal(box.display.at(-1), 'Playing:|A2');
});

test('clip end returns to standby, a stale end is ignored', async () => {
  const box = await boot();
  box.click(0);
  const first = box.playId;
  box.click(1);
  box.firmware.clipEnded(first);
  assert.equal(box.display.at(-1), 'Playing:|B1');
  box.firmware.clipEnded(box.playId);
  assert.equal(box.display.at(-1), 'Hippy Safari|');
});

test('a clip that fails to load does not play forever', async () => {
  const box = await boot();
  box.click(0);
  box.firmware.clipFailed(box.playId);
  box.wait(100);
  assert.equal(box.display.at(-1), 'Hippy Safari|');
  box.click(0);
  assert.equal(box.played.at(-1), 'A2.wav');
});

test('two buttons together fire an easter egg', async () => {
  const box = await boot();
  box.firmware.button(0, true);
  box.millis += 20;
  box.firmware.button(1, true);
  box.wait(80);
  box.firmware.button(0, false);
  box.firmware.button(1, false);
  box.wait(1000);
  assert.equal(box.played.at(-1), 'PAIR.wav');
  assert.equal(box.display.at(-1), 'Naughty <3: Easter egg: Two at once|PAIR');
});

test('the first and the last button together shrug at once', async () => {
  const box = await boot();
  box.firmware.button(0, true);
  box.millis += 20;
  box.firmware.button(2, true);
  box.wait(80);
  box.firmware.button(0, false);
  box.firmware.button(2, false);
  box.wait(100);
  assert.equal(box.played.at(-1), 'SHRUG.wav');

  // He shrugs until the clip ends: the same movement every 2.2 s, never the lines
  const picture = () => Uint8Array.from(box.firmware.screen());
  const lowerHalf = () => picture().slice(512);  // Without the halo, which floats at its own pace
  box.wait(900);
  const up = lowerHalf();
  box.wait(1100);
  assert.notDeepEqual(lowerHalf(), up);
  box.wait(20 * 2200 - 1100);
  assert.deepEqual(lowerHalf(), up);
});

test('the secret button plays its egg', async () => {
  const box = await boot();
  box.click(SECRET_BUTTON);
  assert.equal(box.played.at(-1), 'SECRET.mp3');
});

test('an egg folder has dated clips too', async () => {
  const box = await boot(at('2027-01-01T12:00'));
  for (let press = 0; press < 3; press++) box.click(SECRET_BUTTON);
  assert.deepEqual(box.played, ['SECRET.mp3', 'SN.wav', 'SECRET.mp3']);
  box.epoch = at('2027-01-05T12:00');
  box.click(SECRET_BUTTON);
  box.click(SECRET_BUTTON);
  assert.deepEqual(box.played.slice(-2), ['SECRET.mp3', 'SECRET.mp3']);
});

test('jumping into a prepend window, a replacing window and back', async () => {
  const box = await boot();
  box.click(1);
  box.epoch = at('2027-01-01T00:01');
  box.click(1);
  box.click(1);
  assert.deepEqual(box.played.slice(-2), ['BN.wav', 'B2.wav']);
  box.epoch = at('2027-03-01T00:01');
  box.click(2);
  box.click(2);
  assert.deepEqual(box.played.slice(-2), ['CS.wav', 'CS.wav']);
  box.epoch = at('2026-06-01T12:00');
  box.click(2);
  box.click(1);
  assert.deepEqual(box.played.slice(-2), ['C1.wav', 'B1.mp3']);
});

test('shortcuts come from the card and skip buttons without clips', async () => {
  const box = await boot();
  const shortcuts = buildShortcuts(box.firmware.windows(box.epoch), box.firmware.selection, box.epoch);
  // 2026-06-01 is a Monday: the next opening is Friday the 5th at 22:00
  assert.deepEqual(shortcuts.map(({ mode, start }) => [mode, start]), [
    ['friday', at('2026-06-05T22:00')], ['new-year', at('2027-01-01T00:00')], ['special', at('2027-03-01T00:00')]]);
});

test('one shortcut per moment, and one for moments that do the same', () => {
  const day = 86400;
  const open = (mode, index, start, end) => ({ mode, index, start, end });
  const windows = [open('new-year', 0, 10, 12), open('new-year', 1, 10, 12), open('steve', 2, 10, 99),
    open('fridays', 0, 20, 21), open('fridays', 0, 27, 28)];
  const selection = (epoch) => [0, 1, 2].map((index) => ({ index, hasClips: true,
    mode: windows.find((w) => w.index === index && epoch >= w.start * day && epoch < w.end * day)?.mode ?? 'default' }));
  const list = (now) => buildShortcuts(windows.map((w) => ({ mode: w.mode, nextStart: w.start * day })), selection, now * day)
    .map(({ mode, start }) => [mode, start / day]);
  assert.deepEqual(list(0), [['new-year', 10], ['fridays', 20]]);
  assert.deepEqual(list(22), [['new-year', 10], ['fridays', 27]]);
});

test('only a fully replaced button gets a new title', () => {
  const type = (index, mode, extra) => ({ index, folder: '01_a', base: mode, baseHasClips: true, ...extra });
  const files = [{ path: '/audio/types/01_a/glados/config.json', text: '{"title":"GLaDOS"}' }];
  const titles = replacedTitles([type(0, 'default'), type(1, 'default', { mode: 'new-year' }),
    type(2, 'borderland-fridays'), type(3, 'glados'), type(4, 'empty', { baseHasClips: false })], files);
  assert.deepEqual([...titles], [[2, 'Borderland fridays'], [3, 'GLaDOS']]);
});

test('a button stays down until its last holder lets go', () => {
  const events = [];
  const holds = createHolds((button, down) => events.push([button, down]));
  holds.press(1, 'finger');
  holds.press(1, 'key');
  holds.release(1, 'finger');
  assert.deepEqual(events, [[1, true]]);
  holds.releaseAll();
  holds.release(1, 'key');
  assert.deepEqual(events, [[1, true], [1, false]]);
});

// Day windows go through localtime(): they must follow the wall clock the page
// sends, whatever timezone the browser is in.
async function checkTimezone() {
  const friday = new Date(2027, 0, 8, 22, 30);  // 22:30 on the visitor's clock
  assert.equal(wallEpoch(friday), at('2027-01-08T22:30'));
  const box = await boot(wallEpoch(friday));
  box.click(2);
  assert.equal(box.played.at(-1), 'CF.wav');
  box.epoch = at('2027-01-08T21:59');
  box.click(2);
  assert.equal(box.played.at(-1), 'C1.wav');
}

if (process.env.TIMEZONE_CHILD) {
  test(`wall clock in ${process.env.TZ}`, checkTimezone);
} else {
  test('windows follow the wall clock in every timezone', () => {
    for (const TZ of ['Pacific/Kiritimati', 'America/Anchorage', 'UTC']) {
      const env = { ...process.env, TZ, TIMEZONE_CHILD: '1' };
      delete env.NODE_TEST_CONTEXT;
      const output = execFileSync(process.execPath,
        ['--test-reporter=tap', '--test-name-pattern=wall clock', fileURLToPath(import.meta.url)],
        { env, encoding: 'utf8' });
      assert.match(output, /# pass 1\b/, `the check did not run for ${TZ}`);
    }
  });
}

test('the page stop is logged as a cut off clip and the order goes on', async () => {
  const box = await boot();
  box.click(1);
  box.wait(3000);
  box.firmware.stop();
  box.wait(20);
  box.click(1);
  assert.equal(box.played.length, 2);
  assert.notEqual(box.played[0], box.played[1]);
  box.firmware.flushLog();
  const ends = box.log.filter((line) => line.evt === 3);
  assert.deepEqual(ends.map((line) => line.end), ['click']);
  assert.ok(ends[0].played >= 3000);
  assert.equal(box.log.filter((line) => line.evt === 2).length, 2);
});

test('buttons go on where they were after the page is opened again', async () => {
  const kept = new Map();
  const storage = { getItem: (key) => kept.get(key) ?? null, setItem: (key, value) => kept.set(key, value) };
  const positions = {};
  const first = await boot(undefined, positions);
  first.click(0);
  for (const [key, value] of Object.entries(positions)) savePosition('summer', key, value, storage);
  assert.ok(Object.keys(positions).length > 0);

  const second = await boot(undefined, readPositions('summer', storage));
  second.click(0);
  assert.match(second.played.at(-1), /A2/);
  assert.deepEqual(readPositions('winter', storage), {}, 'every event has its own positions');
  storage.setItem('hippie.positions.summer', 'junk');
  assert.deepEqual(readPositions('summer', storage), {});
});

// The files page of the box: its logic, its connection against the stand-in, its schedules against
// the real firmware in the browser build.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import vm from 'node:vm';
import { gunzipSync } from 'node:zlib';
import { bundlePage } from '../../box/bundle-page.mjs';
import { PASSWORD, makeCard, startBox } from '../../box/serve.mjs';
import { PRESETS, isOpenAt, presetSchedule, readSchedule, scheduleProblem, writeSchedule } from '../../../box-page/schedule.js';
import { PIECE_BYTES, connectCard, nameProblem, oldPlace, whyIgnored } from '../../../box-page/card.js';
import { fitsTheBox, readWavHeader, writeWav } from '../../../box-page/sound.js';
import { countText, groupVisits, matches, readLog, writeLog } from '../../../box-page/telemetry.js';
import { MAX_TEXTS_BYTES, readTexts, textProblem, tidyText, writeTexts } from '../../../box-page/texts.js';
import { bootFirmware } from '../../../web/js/firmware.js';
import createModule from '../../../web/build/firmware.mjs';

const at = (text) => Date.parse(`${text}:00Z`) / 1000;

async function folderPlaysAt(config, epoch) {
  const played = [];
  let millis = 100000;
  const clip = (name) => ({ path: `/audio/types/01_a/${name}`, url: name, durationMs: 1000 });
  const firmware = await bootFirmware({
    createModule,
    manifest: { clips: [clip('default/normal.wav'), clip('timed/timed.wav')], files: [{ path: '/audio/types/01_a/timed/config.json', text: JSON.stringify(config) }] },
    positions: {}, onPosition: () => {}, millis: () => millis, epoch: () => epoch,
    player: { play: (sound) => played.push(sound.path), stop: () => {} }, onLog: () => {}, onDisplay: () => {},
  });
  for (const down of [true, false]) {
    firmware.button(0, down);
    for (let i = 0; i < 40; i++) {
      millis += 10;
      firmware.update();
    }
  }
  return played[0]?.includes('/timed/') ?? false;
}

test('the firmware opens every preset exactly when the page says so', async () => {
  const now = at('2026-12-27T12:00');
  const moments = ['2026-12-27T12:00', '2026-12-27T23:30', '2026-12-28T05:59', '2026-12-28T06:00', '2026-12-31T00:00', '2026-12-31T23:59',
    '2027-01-01T00:00', '2027-01-03T23:59', '2027-01-04T00:01', '2027-01-08T17:59', '2027-01-08T18:00', '2027-01-10T12:00', '2027-01-11T12:00'];
  for (const { id } of PRESETS) {
    const schedule = presetSchedule(id, now);
    assert.equal(scheduleProblem(schedule), '', id);
    schedule.play = schedule.play === 'after' ? 'before' : schedule.play;
    const config = writeSchedule(schedule);
    for (const moment of moments) {
      assert.equal(await folderPlaysAt(config, at(moment)), isOpenAt(schedule, at(moment)), `${id} at ${moment}`);
    }
  }
});

test('a Friday night goes on until Saturday morning', async () => {
  const schedule = { play: 'instead', priority: 1, windows: [{ kind: 'days', days: ['friday'], start: '22:00', end: '06:00' }] };
  const config = writeSchedule(schedule);
  assert.equal(config.timeWindows.length, 2);
  assert.equal(await folderPlaysAt(config, at('2027-01-08T03:00')), false);
  assert.equal(await folderPlaysAt(config, at('2027-01-08T23:00')), true);
  assert.equal(await folderPlaysAt(config, at('2027-01-09T03:00')), true);
});

test('New Year means the coming one, or the one that is going on', () => {
  assert.equal(presetSchedule('new-year', at('2026-12-27T12:00')).windows[0].start, '2027-01-01T00:00');
  assert.equal(presetSchedule('new-year', at('2027-01-02T12:00')).windows[0].start, '2027-01-01T00:00');
  assert.equal(presetSchedule('new-year', at('2027-01-04T12:00')).windows[0].start, '2028-01-01T00:00');
  assert.equal(presetSchedule('eve', at('2026-12-27T12:00')).windows[0].start, '2026-12-31T00:00');
});

test('a config that is opened and saved says the same, with keys the page does not know', () => {
  const config = { note: 'mine', append: true, priority: 5, timeWindows: [
    { startDateTime: '2027-01-01T00:00:00Z', endDateTime: '2027-01-03T23:59:59Z', label: 'x', priority: 9 }, { days: ['friday'], startTime: '10:00', endTime: '12:00' }] };
  assert.deepEqual(writeSchedule(readSchedule(config), config), config);
  const short = { startTime: '22:00', endTime: '06:00', priority: 2 };
  assert.deepEqual(writeSchedule(readSchedule(short), short), { priority: 2, timeWindows: [{ startTime: '22:00', endTime: '06:00' }] });
});

test('times that never open are refused', () => {
  const windows = [{ kind: 'daily', start: '10:00', end: '11:00' }];
  assert.equal(scheduleProblem({ priority: 0, windows }), '');
  assert.ok(scheduleProblem({ priority: -1, windows }));
  assert.ok(scheduleProblem({ priority: 0, windows: [] }));
  assert.ok(scheduleProblem({ priority: 0, windows: [{ kind: 'dates', start: '2027-01-02T00:00', end: '2027-01-01T00:00' }] }));
  assert.ok(scheduleProblem({ priority: 0, windows: [{ kind: 'days', days: [], start: '10:00', end: '11:00' }] }));
});

test('sound is checked and written the way the box plays it', () => {
  const wav = writeWav(Float32Array.from([0, 1, -1, 2]));
  assert.ok(fitsTheBox(readWavHeader(wav)));
  assert.equal(new DataView(wav).getInt16(46, true), 32767);
  new DataView(wav).setUint32(24, 44100, true);
  assert.equal(fitsTheBox(readWavHeader(wav)), false);
  assert.equal(readWavHeader(new ArrayBuffer(10)), null);
});

test('log lines are filtered and kept byte for byte', () => {
  const text = '{"ts":1798372800,"up":1,"evt":13,"btn":0}\nbroken\n';
  const rows = readLog(text);
  assert.equal(writeLog(rows), text);
  assert.ok(matches(rows[0], { type: '13', from: '12:00', to: '12:00' }));
  assert.equal(matches(rows[0], { type: '', from: '12:01', to: '' }), false);
  assert.equal(matches(rows[1], { type: '', from: '', to: '' }), true);
});

test('a visit holds whole clips and nothing of the box itself', () => {
  const event = (ts, evt, more = {}) => JSON.stringify({ ts: 1798372800 + ts, evt, ...more });
  const rows = readLog([event(0, 15), event(10, 13), event(10, 2), event(200, 3), event(300, 13), event(301, 2), event(302, 16), event(310, 3), event(311, 11)].join('\n'));
  const visits = groupVisits(rows);
  assert.deepEqual(visits.map((visit) => visit.rows.map((row) => row.event.evt)), [[13, 2, 3], [13, 2, 3, 11]]);
  assert.equal(countText(visits[1].rows), '1 press, 1 clip, 1 easter egg');
  assert.equal(groupVisits(readLog([event(500, 13), event(5, 13)].join('\n'))).length, 2);  // The clock was set back
});

test('names and places', () => {
  assert.equal(nameProblem('Ööbik õhtul 🎉.wav'), '');
  for (const name of ['', 'a/b', 'what?', 'dot.', ' x', 'a'.repeat(91)]) assert.ok(nameProblem(name), name);
  assert.equal(whyIgnored('/audio/types/01_intro/default'), '');
  assert.equal(whyIgnored('/audio/easter-egg/SOS_MORSE'), '');
  assert.ok(whyIgnored('/audio/types/01_intro'));
  assert.ok(whyIgnored('/logs'));
});

test('uploads come in whole blocks of the web server on the box', () => {
  // It reads 1436 bytes at a time and waits for a block that does not get full. Once 5 s per piece.
  assert.equal(PIECE_BYTES % 1436, 0);
  assert.ok(PIECE_BYTES <= 65536);
});

test('the web version has nothing that changes files', () => {
  const root = new URL('../../../', import.meta.url);
  const files = ['web/firmware', 'web/js', 'web/build'].flatMap((folder) => fs.readdirSync(new URL(`${folder}/`, root)).map((name) => `${folder}/${name}`));
  for (const file of [...files, 'web/index.html', 'scripts/web/publish.mjs', 'scripts/web/build-wasm.mjs']) {
    if (fs.statSync(new URL(file, root)).isDirectory()) continue;
    assert.doesNotMatch(fs.readFileSync(new URL(file, root), 'latin1'), /FileRoutes|FILES_PASSWORD|files\/(piece|commit|login|delete)|upload\.part|box-page/, file);
  }
});

test('the page in one file loads nothing and compiles', () => {
  const page = bundlePage();
  assert.doesNotMatch(page, /<link rel="stylesheet"|src="app\.js"/);
  const script = page.match(/<script type="module">([\s\S]*)<\/script>/)[1];
  assert.doesNotMatch(script, /^(import|export) /m);
  new vm.Script(`(async () => {${script}})`);  // Throws on a name that two files use
});

// fetch of Node keeps no cookies
async function withBox(lose, run) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'box-page-'));
  makeCard(root);
  const { server, url } = await startBox({ root, lose });
  const realFetch = globalThis.fetch;
  let cookie = '';
  globalThis.fetch = async (address, options = {}) => {
    const response = await realFetch(address, { ...options, headers: { ...options.headers, cookie } });
    cookie = response.headers.get('set-cookie')?.split(';')[0] ?? cookie;
    return response;
  };
  try {
    await run(connectCard({ base: url, pauseMs: 5 }), root);
  } finally {
    globalThis.fetch = realFetch;
    server.close();
    server.closeAllConnections();
    fs.rmSync(root, { recursive: true });
  }
}

test('nothing works without the password', () => withBox(undefined, async (card) => {
  await assert.rejects(card.list('/'), { status: 401 });
  await assert.rejects(card.login('wrong'), { status: 401 });
  await assert.rejects(card.write('/x.txt', new Blob(['x'])), { status: 401 });
}));

test('an upload survives lost connections and arrives whole', () => {
  let count = 0;
  const lose = (request) => (request === 'PUT /files/piece' ? ['', 'before', 'after', '', 'after'][count++ % 5] : '');
  return withBox(lose, async (card, root) => {
    await card.login(PASSWORD);
    const content = Buffer.from(Array.from({ length: 300000 }, (_, i) => (i * 7 + (i >> 8)) % 256));
    await card.write('/audio/types/01_intro/default/new.wav', new Blob([content]));
    assert.ok(count > 5);
    assert.deepEqual(fs.readFileSync(path.join(root, 'audio/types/01_intro/default/new.wav')), content);
    assert.deepEqual(Buffer.from(await (await card.read('/audio/types/01_intro/default/new.wav')).arrayBuffer()), content);
    assert.equal((await card.state()).changed, true);
  });
});

test('an upload starts over when the card misses a write, three times at most', async () => {
  const content = new Blob([new Uint8Array(200000).fill(7)]);
  const upload = async (misses, check) => {
    let count = 0;
    await withBox((request) => (request === 'PUT /files/piece' && misses(++count) ? 'write' : ''), async (card, root) => {
      await card.login(PASSWORD);
      await check(card.write('/new.wav', content), path.join(root, 'new.wav'));
    });
    return count;
  };
  await upload((count) => count === 3, async (sent, file) => {
    await sent;
    assert.equal(fs.statSync(file).size, content.size);
  });
  assert.equal(await upload(() => true, (sent) => assert.rejects(sent, { status: 500 })), 3);
});

test('replacing and deleting go through the trash and come back', () => withBox(undefined, async (card) => {
  await card.login(PASSWORD);
  const file = '/audio/types/01_intro/default/01 hello.wav';
  const before = await card.size(file);
  await assert.rejects(card.write(file, new Blob(['new'])), { status: 409 });
  await card.write(file, new Blob(['new']), { replace: true });
  assert.equal(await card.size(file), 3);
  await card.toTrash('/audio/types/02_peacocks');
  const changes = await card.readText('/card-changes.txt');
  for (const { name } of await card.list('/trash')) {
    const place = oldPlace(changes, `/trash/${name}`);
    if (place === file) {
      assert.equal(await card.size(`/trash/${name}`), before);
    } else {
      assert.equal(place, '/audio/types/02_peacocks');
      await card.move(`/trash/${name}`, place);
    }
  }
  assert.equal((await card.list('/audio/types/02_peacocks')).length, 2);
}));

test('a dashboard file gets a compressed copy of its own version', () => withBox(undefined, async (card, root) => {
  await card.login('hippie-safari');
  for (const text of ['first '.repeat(500), 'second version '.repeat(900)]) {
    await card.write('/logs/extra.js', new Blob([text]), { replace: true });
    const packed = fs.readFileSync(path.join(root, 'logs/extra.js.gz'));
    assert.equal(gunzipSync(packed).toString(), text);
    assert.equal(packed.readUInt32LE(packed.length - 4), text.length);  // What the firmware compares
  }
  await card.write('/logs/note.txt', new Blob(['x']));
  assert.ok(!fs.existsSync(path.join(root, 'logs/note.txt.gz')));
}));

test('a log that grew since it was opened is not overwritten', () => withBox(undefined, async (card, root) => {
  await card.login(PASSWORD);
  const log = '/logs/2026-12-27.json';
  const size = await card.size(log);
  fs.appendFileSync(path.join(root, log), '{"evt":15}\n');
  await assert.rejects(card.write(log, new Blob(['x']), { replace: true, expected: size }), { status: 409 });
  await card.write(log, new Blob(['x']), { replace: true, expected: size + 11 });
}));

test('the texts of the screen come back as they were, with their headings', () => {
  const content = '# Wildlife\nOne\nTwo\n\n# Empty\n\n# Wholesome\nThree\n';
  assert.equal(writeTexts(readTexts(content)), content);
  assert.deepEqual(readTexts('\ufeffLoose\r\n\r\n#Named\r\n One \r\n'), [{ heading: '', texts: ['Loose'] }, { heading: 'Named', texts: ['One'] }]);
  assert.deepEqual(readTexts(''), [{ heading: '', texts: [] }]);
  assert.equal(writeTexts(readTexts('')), '');
});

test('a text the screen cannot show is refused, what phones type is made to fit', () => {
  assert.equal(tidyText('  It\u2019s \u201con\u201d \u2013 now\u2026 '), 'It\'s "on" - now...');
  assert.equal(textProblem('K\u00f8benhavn'), '');
  assert.match(textProblem('Love \u{1f49c}'), /cannot show \u{1f49c}/u);
  assert.match(textProblem('# one'), /#/);
  assert.match(textProblem('x'.repeat(100)), /100 letters/);
  assert.notEqual(textProblem(''), '');
});

test('the list for the card has only texts the box shows whole', () => {
  const content = fs.readFileSync(new URL('../../../sd-card-sample/splashes.txt', import.meta.url), 'utf8');
  const texts = readTexts(content).flatMap((group) => group.texts);
  assert.deepEqual(texts.filter((text) => textProblem(text)), []);
  assert.equal(new Set(texts).size, texts.length);
  assert.ok(content.length < MAX_TEXTS_BYTES);
});

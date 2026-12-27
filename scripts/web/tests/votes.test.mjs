// The vote endpoint and report, on temporary files. Never the real votes file.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { playCounter } from '../plays.mjs';
import { createServer } from '../serve.mjs';
import { manifestReader, readVotes, tally } from '../vote-store.mjs';
import { clipTitle, countText } from '../../../web/js/votes.js';

const ALICE = 'a'.repeat(32);
const BOB = 'b'.repeat(32);
const ONE = '/audio/types/01_a/default/One';
const TWO = '/audio/types/01_a/default/Two';

// clips: [key, sourceHash]
function writeManifest(file, clips) {
  fs.writeFileSync(file, JSON.stringify({ clips: clips.map(([key, sourceHash]) => ({ path: `${key}.wav`, sourceHash })) }));
}

async function site(t, clips = [[ONE, 'h1'], [TWO, 'h2']]) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'hippie-votes-'));
  const webRoot = path.join(dir, 'web');
  fs.mkdirSync(path.join(webRoot, 'generated'), { recursive: true });
  const generated = path.join(webRoot, 'generated');
  const manifest = path.join(generated, 'summer.json');
  const votesFile = path.join(dir, 'votes.jsonl');
  writeManifest(manifest, clips);
  fs.writeFileSync(path.join(webRoot, "a clip's #1 50%.mp3"), '0123456789');
  fs.writeFileSync(path.join(dir, 'secret.txt'), 'no');
  const server = createServer({ webRoot, votesFile, telemetryDir: path.join(dir, 'telemetry'), notesPassword: 'test' });
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  t.after(() => {
    server.closeAllConnections();
    server.close();
    fs.rmSync(dir, { recursive: true, force: true });
  });
  const url = `http://127.0.0.1:${server.address().port}`;

  const post = (body, headers = {}) => fetch(`${url}/api/votes`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json', Origin: url, ...headers },
    body: typeof body === 'string' ? body : JSON.stringify(body),
  });
  const vote = async (clip, choice, visitor = ALICE) => {
    const response = await post({ clip, vote: choice, visitor });
    assert.equal(response.status, 200);
  };
  // Read from disk every time, as npm run web:votes does
  const report = () => tally(readVotes(votesFile), manifestReader(generated)());
  const set = (next) => writeManifest(manifest, next);
  return { url, post, vote, report, set, votesFile, manifest, generated, dir };
}

const counts = (rows) => rows.map((row) => [row.clip, row.likes, row.dislikes]);

test('easter egg clips say so in their title', () => {
  assert.equal(clipTitle(ONE), 'One');
  assert.equal(clipTitle('/audio/easter-egg/SECRET_BUTTON/A · B'), 'Easter egg \u00b7 Secret button \u00b7 A · B');
});

test('the rating text shows people and taps', () => {
  assert.equal(countText({ people: 1, taps: 1 }), '1 \u00b7 1 tap');
  assert.equal(countText({ people: 2, taps: 7 }), '2 \u00b7 7 taps');
  assert.equal(countText(undefined), '');
});

test('every press is a tap, each visitor counts once, most disliked first', async (t) => {
  const s = await site(t);
  await s.vote(ONE, 'like');
  await s.vote(ONE, 'like');
  await s.vote(ONE, 'like', BOB);
  await s.vote(TWO, 'dislike', BOB);
  await s.vote(TWO, 'dislike', BOB);
  await s.vote(TWO, 'dislike', BOB);
  const rows = s.report().clips;
  assert.deepEqual(counts(rows), [[TWO, 0, 1], [ONE, 2, 0]]);
  assert.deepEqual([rows[0].dislikeTaps, rows[1].likeTaps], [3, 3]);
  // Changing one's mind moves the person, the taps stay
  await s.vote(ONE, 'dislike');
  const one = s.report().clips.find((row) => row.clip === ONE);
  assert.deepEqual([one.likes, one.dislikes, one.likeTaps, one.dislikeTaps], [1, 1, 3, 1]);
  const line = JSON.parse(fs.readFileSync(s.votesFile, 'utf8').split('\n')[0]);
  assert.equal(line.hash, 'h1');
  assert.ok(!Number.isNaN(Date.parse(line.time)));
});

test('the page can read a clip rating, and gets it back after voting', async (t) => {
  const s = await site(t);
  const read = async (clip) => (await fetch(`${s.url}/api/votes?clip=${encodeURIComponent(clip)}`)).json();
  assert.deepEqual(await read(ONE), { likes: { people: 0, taps: 0 }, dislikes: { people: 0, taps: 0 }, plays: 0 });
  const saved = await (await s.post({ clip: ONE, vote: 'dislike', visitor: ALICE })).json();
  assert.deepEqual(saved.dislikes, { people: 1, taps: 1 });
  assert.deepEqual(await read(ONE), saved);
  assert.equal((await fetch(`${s.url}/api/votes?clip=nothing`)).status, 404);
  const { recordings } = await (await fetch(`${s.url}/api/recordings`)).json();
  assert.deepEqual(recordings.h1, { likes: { people: 0, taps: 0 }, dislikes: { people: 1, taps: 1 } });
});

test('everybody reads the notes, only the password writes, and the latest text counts', async (t) => {
  const s = await site(t);
  const ask = (password, note) => fetch(`${s.url}/api/notes`, {
    headers: { 'Content-Type': 'application/json', Origin: s.url, 'X-Notes-Password': password },
    ...(note && { method: 'POST', body: JSON.stringify(note) }),
  });
  assert.equal((await ask('wrong')).status, 401);
  assert.equal((await ask('wrong', { hash: 'h1', clip: ONE, text: 'x' })).status, 401);
  for (const [hash, text] of [['h1', 'wrong'], ['h1', 'wrong group'], ['h2', 'x'], ['h2', '']]) {
    assert.equal((await ask('test', { hash, clip: ONE, text })).status, 200);
  }
  fs.appendFileSync(path.join(s.dir, 'notes.jsonl'), '{"hash":"cut o');  // The computer went off while writing
  const { notes } = await (await fetch(`${s.url}/api/notes`)).json();
  assert.equal((await fetch(`${s.url}/api/notes`, { method: 'POST', headers: { Origin: s.url }, body: '{}' })).status, 401);
  assert.deepEqual(Object.keys(notes), ['h1']);
  assert.equal(notes.h1.text, 'wrong group');
});

test('a cut off last line is survived', async (t) => {
  const s = await site(t);
  await s.vote(ONE, 'like');
  fs.appendFileSync(s.votesFile, '{"clip":"/audio/ty');
  await s.vote(TWO, 'like');
  assert.equal(s.report().clips.length, 2);
});

test('bad input is rejected and not stored', async (t) => {
  const s = await site(t);
  const good = { clip: ONE, vote: 'like', visitor: ALICE };
  assert.equal((await s.post({ ...good, clip: '/audio/nothing' })).status, 404);
  assert.equal((await s.post({ ...good, vote: 'love' })).status, 400);
  assert.equal((await s.post({ ...good, visitor: 'alice' })).status, 400);
  assert.equal((await s.post('not json')).status, 400);
  assert.equal((await s.post('null')).status, 400);
  assert.equal((await s.post({ ...good, pad: 'x'.repeat(3000) })).status, 413);
  assert.equal((await s.post(good, { 'Content-Type': 'text/plain' })).status, 415);
  assert.equal((await s.post(good, { Origin: 'http://elsewhere.example' })).status, 403);
  assert.equal((await fetch(`${s.url}/api/votes`, { method: 'PUT' })).status, 405);
  assert.ok(!fs.existsSync(s.votesFile));
});

test('a removed clip is reported missing and counts again when it returns', async (t) => {
  const s = await site(t);
  await s.vote(ONE, 'dislike');
  s.set([[TWO, 'h2']]);
  assert.deepEqual(s.report().clips, []);
  assert.deepEqual(counts(s.report().missing), [[ONE, 0, 1]]);
  s.set([[ONE, 'h1'], [TWO, 'h2']]);
  assert.deepEqual(counts(s.report().clips), [[ONE, 0, 1]]);
});

test('a new clip is votable right away, in a running server', async (t) => {
  const s = await site(t);
  const added = '/audio/types/02_b/default/New';
  assert.equal((await s.post({ clip: added, vote: 'like', visitor: ALICE })).status, 404);
  s.set([[ONE, 'h1'], [added, 'h3']]);
  await s.vote(added, 'like');
  // A half written manifest keeps the last good one
  fs.writeFileSync(s.manifest, '{"clips":[');
  await s.vote(added, 'dislike');
});

test('votes follow a rename with one match, and count once per visitor', async (t) => {
  const s = await site(t);
  const moved = '/audio/types/02_b/default/One renamed';
  await s.vote(ONE, 'like');
  await s.vote(ONE, 'like', BOB);
  s.set([[moved, 'h1'], [TWO, 'h2']]);
  assert.deepEqual(s.report().clips[0].movedFrom, [ONE]);
  await s.vote(moved, 'dislike');
  assert.deepEqual(counts(s.report().clips), [[moved, 1, 1]]);
});

test('two identical candidates: no guess, reported missing', async (t) => {
  const s = await site(t);
  await s.vote(ONE, 'like');
  s.set([['/audio/x/Copy', 'h1'], ['/audio/y/Copy', 'h1']]);
  assert.deepEqual(s.report().clips, []);
  assert.deepEqual(counts(s.report().missing), [[ONE, 1, 0]]);
});

test('votes on an earlier recording are counted apart', async (t) => {
  const s = await site(t);
  await s.vote(ONE, 'dislike');
  s.set([[ONE, 'h1-new'], [TWO, 'h2']]);
  await s.vote(ONE, 'like', BOB);
  const [row] = s.report().clips;
  assert.deepEqual([row.likes, row.dislikes, row.earlierDislikeTaps, row.net], [1, 0, 1, 1]);
});

test('files are served with ranges, never from outside the web folder', async (t) => {
  const s = await site(t);
  const clip = `${s.url}/${encodeURIComponent("a clip's #1 50%.mp3")}`;
  const whole = await fetch(clip);
  assert.equal(whole.headers.get('content-type'), 'audio/mpeg');
  assert.equal(await whole.text(), '0123456789');
  const part = await fetch(clip, { headers: { Range: 'bytes=2-4' } });
  assert.equal(part.status, 206);
  assert.equal(await part.text(), '234');
  assert.equal((await fetch(clip, { headers: { Range: 'bytes=20-' } })).status, 416);
  for (const escape of ['/..%2fsecret.txt', '/%2e%2e%5csecret.txt']) {
    assert.equal((await fetch(s.url + escape)).status, 403, escape);
  }
});

test('events share a tally, and each keeps its own recording of a name', async (t) => {
  const s = await site(t);
  writeManifest(path.join(s.generated, 'winter.json'), [[ONE, 'h1'], [TWO, 'other take']]);
  await s.vote(ONE, 'like');
  await s.post({ clip: TWO, vote: 'like', visitor: ALICE, hash: 'other take' });
  await s.post({ clip: TWO, vote: 'like', visitor: BOB, hash: 'made up' });
  assert.deepEqual(counts(s.report().clips), [[ONE, 1, 0], [TWO, 2, 0]]);
  assert.deepEqual(readVotes(s.votesFile).map((vote) => vote.hash), ['h1', 'other take', 'h2']);
});

test('telemetry is cleaned, saved per event and counted as plays', async (t) => {
  const s = await site(t, [[ONE, 'h1'], ['/audio/easter-egg/SOS_MORSE/S', 'h3']]);
  const send = (body, headers = {}) => fetch(`${s.url}/api/telemetry`, {
    method: 'POST', headers: { 'Content-Type': 'text/plain', Origin: s.url, ...headers }, body: JSON.stringify(body),
  });
  const now = Math.floor(Date.now() / 1000);
  const start = JSON.stringify({ ts: now, up: 5000, evt: 2, btn: 0, type: '01_a', clip: 0, var: 'default/One.mp3', note: 'x' });
  const lines = [start, start, '{"ts":1,"up":6000,"evt":11,"egg":3,"clip":0,"var":"<S>.mp3","at":"press"}',
    '{"up":1,"evt":15,"reason":"no"}', '{"up":1,"evt":"constructor"}', 'null', 'broken'];
  const good = { event: 'summer', session: 'a1b2c3d4', up: 6000, lines };
  assert.deepEqual(await (await send(good)).json(), { saved: 3 });

  const folder = path.join(s.dir, 'telemetry', 'summer');
  const saved = fs.readFileSync(path.join(folder, fs.readdirSync(folder)[0]), 'utf8').trim().split('\n').map((l) => JSON.parse(l));
  assert.equal(saved.length, 3);
  assert.deepEqual(Object.keys(saved[0]), ['ts', 'up', 'evt', 'sid', 'btn', 'type', 'var']);
  assert.equal(saved[2].var, 'S.mp3');
  assert.equal(saved[2].boxTs, 1);
  assert.ok(Math.abs(saved[2].ts - now) < 5);

  // Names once, ids in the rows
  const compact = await (await fetch(`${s.url}/api/telemetry?event=summer`)).json();
  assert.deepEqual(compact.names, ['01_a', '', 'press']);
  assert.deepEqual(compact.clips, [[0, 0, 'default/One.mp3', 1, 0]]);
  assert.deepEqual(compact.rows.map(([evt, , session, ...rest]) => [evt, session, ...rest]), [[2, 0, 0], [2, 0, 0], [11, 0, 3, 2]]);
  assert.equal(compact.start, saved[0].ts);

  const plays = async (url, clip) => (await (await fetch(`${url}/api/votes?clip=${encodeURIComponent(clip)}`)).json()).plays;
  assert.equal(await plays(s.url, ONE), 2);
  assert.equal(await plays(s.url, '/audio/easter-egg/SOS_MORSE/S'), 1);
  // A restart counts the saved files again
  assert.equal(playCounter(path.join(s.dir, 'telemetry')).of(ONE), 2);

  assert.equal((await send({ ...good, event: '../x' })).status, 404);
  assert.equal((await send({ ...good, session: 'me' })).status, 400);
  assert.equal((await send(good, { Origin: 'https://other.example' })).status, 403);
  assert.equal((await send({ ...good, lines: ['x'.repeat(70000)] })).status, 413);
  assert.equal((await fetch(`${s.url}/api/telemetry?event=../x`)).status, 404);
});

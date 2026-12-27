// web:sync and the publish bundle, with short generated tones. Needs ffmpeg.
import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';
import { syncAudio } from '../sync.mjs';
import { createServer } from '../serve.mjs';
import { assembleBundle } from '../publish.mjs';
import { clipUrl } from '../../../web/js/audio.js';
import { chooseEvent, eventUrl } from '../../../web/js/events.js';

const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..', '..');
const hasFfmpeg = spawnSync('ffmpeg', ['-version']).status === 0;
const options = { skip: hasFfmpeg ? false : 'ffmpeg is not installed' };

function tone(file, frequency, extra = []) {
  fs.mkdirSync(path.dirname(file), { recursive: true });
  execFileSync('ffmpeg', ['-v', 'error', '-y', '-f', 'lavfi', '-i', `sine=frequency=${frequency}:duration=1`,
    '-metadata', 'artist=Somebody', ...extra, file]);
}
const probe = (file) => JSON.parse(execFileSync('ffprobe', ['-v', 'error', '-show_entries',
  'format=bit_rate:format_tags:stream=sample_rate,channels,codec_type', '-of', 'json', file], { encoding: 'utf8' }));

function setup(t) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'hippie-sync-'));
  t.after(() => fs.rmSync(dir, { recursive: true, force: true }));
  const source = path.join(dir, 'card');
  const folder = path.join(source, 'audio', 'types', '01_a', 'default');
  const webRoot = path.join(dir, 'web');
  const outDir = path.join(webRoot, 'generated');
  const sync = (extra) => syncAudio({ source, outDir, ...extra });
  const manifest = () => JSON.parse(fs.readFileSync(path.join(outDir, 'card.json'), 'utf8'));
  const output = (stem) => path.join(webRoot, manifest().clips.find((clip) => clip.path.includes(`/${stem}.`)).url);
  return { dir, source, folder, webRoot, outDir, sync, manifest, output };
}

test('add, change, remove and a bitrate change', options, async (t) => {
  const s = setup(t);
  tone(path.join(s.folder, 'One.wav'), 300);
  tone(path.join(s.folder, 'Two.wav'), 400);
  tone(path.join(s.folder, 'Loud.mp3'), 500, ['-b:a', '128k']);
  tone(path.join(s.folder, 'Two.mp3'), 450, ['-b:a', '16k', '-ar', '16000']);
  fs.writeFileSync(path.join(s.folder, 'config.json'), '{}');

  let result = await s.sync();
  assert.equal(result.added.length, 3, result.failed.join());
  const clips = s.manifest().clips;
  // Two.mp3 wins over Two.wav
  assert.deepEqual(clips.map((clip) => path.posix.basename(clip.path)), ['Loud.mp3', 'One.wav', 'Two.mp3']);
  for (const clip of clips) {
    const info = probe(path.join(s.webRoot, clip.url));
    assert.equal(info.streams.length, 1);
    assert.equal(info.format.tags, undefined, 'metadata left in the output');
    assert.ok(Number(info.format.bit_rate) < 34000, clip.url);
  }
  assert.equal(probe(s.output('One')).streams[0].sample_rate, '22050');
  // Under the target: copied, not re-encoded
  assert.equal(probe(s.output('Two')).streams[0].sample_rate, '16000');

  result = await s.sync();
  assert.deepEqual([result.added.length, result.changed.length, result.unchanged.length], [0, 0, 3]);

  const hashOfOne = () => s.manifest().clips.find((clip) => clip.path.endsWith('One.wav')).sourceHash;
  const oldHash = hashOfOne();
  tone(path.join(s.folder, 'One.wav'), 700);
  result = await s.sync();
  assert.equal(result.changed.length, 1);
  assert.notEqual(hashOfOne(), oldHash);

  const hashes = s.manifest().clips.map((clip) => clip.sourceHash);
  result = await s.sync({ bitrate: 16 });
  assert.equal(result.changed.length, 3);
  assert.deepEqual(s.manifest().clips.map((clip) => clip.sourceHash), hashes);
  assert.equal(probe(s.output('One')).streams[0].sample_rate, '16000');
  result = await s.sync();
  assert.equal(result.unchanged.length, 3, 'the chosen bitrate is remembered');

  const outputOfOne = s.output('One');
  fs.rmSync(path.join(s.folder, 'One.wav'));
  result = await s.sync({ dryRun: true });
  assert.equal(result.removed.length, 1);
  assert.ok(fs.existsSync(s.output('One')), 'a dry run changes nothing');
  result = await s.sync();
  assert.equal(result.removed.length, 1);
  assert.ok(!fs.existsSync(outputOfOne));
  assert.equal(s.manifest().clips.length, 2);
});

test('a missing card or a mostly empty one changes nothing', options, async (t) => {
  const s = setup(t);
  for (const [i, name] of ['One', 'Two', 'Three'].entries()) tone(path.join(s.folder, `${name}.wav`), 300 + i * 100);
  await s.sync();
  const before = fs.readFileSync(path.join(s.outDir, 'card.json'), 'utf8');

  await assert.rejects(syncAudio({ source: path.join(s.dir, 'no card'), outDir: s.outDir }), /No audio\/types/);
  fs.rmSync(path.join(s.folder, 'One.wav'));
  fs.rmSync(path.join(s.folder, 'Two.wav'));
  await assert.rejects(s.sync(), /remove 2 of 3/);
  assert.equal(fs.readFileSync(path.join(s.outDir, 'card.json'), 'utf8'), before);
  assert.ok(fs.existsSync(s.output('One')));

  const outputOfOne = s.output('One');
  const result = await s.sync({ force: true });
  assert.equal(result.removed.length, 2);
  assert.ok(!fs.existsSync(outputOfOne));
});

test('events share one copy of a clip, and keep it while either needs it', options, async (t) => {
  const s = setup(t);
  const other = path.join(s.dir, 'other card');
  tone(path.join(s.folder, 'Shared.wav'), 300);
  tone(path.join(s.folder, 'Mine.wav'), 400);
  fs.mkdirSync(path.join(other, 'audio', 'types', '05_z', 'default'), { recursive: true });
  fs.copyFileSync(path.join(s.folder, 'Shared.wav'), path.join(other, 'audio', 'types', '05_z', 'default', 'Renamed.wav'));
  await s.sync();
  await s.sync({ source: other, event: 'other' });
  const audio = () => fs.readdirSync(path.join(s.outDir, 'audio')).length;
  assert.equal(audio(), 2);
  fs.rmSync(path.join(s.folder, 'Shared.wav'));
  await s.sync();
  assert.equal(audio(), 2, 'the other event still uses it');
  assert.equal(s.manifest().clips.length, 1);
});

test('the link picks the event, then the last choice, then the newest', () => {
  const events = [{ id: 'old' }, { id: 'middle' }, { id: 'new' }];
  assert.equal(chooseEvent(events, '?event=old', 'middle').id, 'old');
  assert.equal(chooseEvent(events, '?event=gone', 'middle').id, 'middle');
  assert.equal(chooseEvent(events, '', 'gone').id, 'new');
  assert.equal(eventUrl('http://x/a/?edit=1', 'old'), 'http://x/a/?edit=1&event=old');
});

test('the publish bundle works under /hippie-safari/', options, async (t) => {
  const s = setup(t);
  const awkward = "It's #1, 100% Mixed Case";
  tone(path.join(s.folder, `${awkward}.wav`), 300);
  await s.sync();
  // The real page and build around the test clips
  for (const entry of ['index.html', 'about.html', 'css', 'js', 'assets', 'hotspots.json', 'config.js', 'config.public.js', 'build', 'tracks']) {
    fs.cpSync(path.join(repoRoot, 'web', entry), path.join(s.webRoot, entry), { recursive: true });
  }
  fs.writeFileSync(path.join(s.webRoot, 'events.json'), '[{"id":"card","name":"Test","folder":"_private"}]');
  fs.writeFileSync(path.join(s.webRoot, '.env'), 'SECRET=1');
  const bundle = path.join(s.dir, 'bundle');
  const result = assembleBundle({ webRoot: s.webRoot, bundle });
  assert.equal(result.clips, 1);
  assert.ok(fs.existsSync(path.join(bundle, '.nojekyll')));
  assert.ok(!fs.existsSync(path.join(bundle, '.env')));
  assert.ok(fs.existsSync(path.join(bundle, 'tracks', 'index.html')));
  assert.match(fs.readFileSync(path.join(bundle, 'config.js'), 'utf8'), /api: 'https:\/\/data\.jookoi\.com\//);

  const server = createServer({ webRoot: bundle, base: '/hippie-safari/' });
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  t.after(() => {
    server.closeAllConnections();
    server.close();
  });
  const site = `http://127.0.0.1:${server.address().port}/hippie-safari/`;
  const manifest = await (await fetch(new URL('generated/card.json', site))).json();
  const clip = await fetch(new URL(clipUrl(manifest.clips[0]), site));
  assert.equal(clip.status, 200);
  assert.equal(clip.headers.get('content-type'), 'audio/mpeg');

  assert.doesNotMatch(fs.readFileSync(path.join(bundle, 'events.json'), 'utf8'), /_private/);

  // A visitor never gets a new page with an old script
  const versions = new Set();
  for (const file of ['index.html', 'about.html', 'js/app.js', 'tracks/index.html', 'tracks/app.js', 'build/firmware.mjs']) {
    const text = fs.readFileSync(path.join(bundle, file), 'utf8');
    const local = [...text.matchAll(/(?:src|href)="(?!https?:)[^"]+\.(?:css|js)([^"]*)"|(?:from |import\()'\.[^']+\.m?js([^']*)'|["']firmware\.wasm([^"']*)["']/g)];
    assert.ok(local.length, file);
    for (const [, a, b, c] of local) versions.add(a ?? b ?? c);
  }
  assert.equal(versions.size, 1);
  assert.match([...versions][0], /^\?v=[0-9a-f]{8}$/);

  // Every relative reference resolves, with the exact letter case Pages needs
  const listed = new Set(fs.readdirSync(bundle, { recursive: true }).map((file) => file.replaceAll('\\', '/')));
  for (const file of [...listed].filter((name) => /\.(html|js|css)$/.test(name) && !name.startsWith('build/'))) {
    const text = fs.readFileSync(path.join(bundle, file), 'utf8');
    for (const [, src, from, dynamic] of text.matchAll(
      /(?:src|href)="([^"#:]+)"|from '(\.[^']+)'|import\('(\.[^']+)'\)/g)) {
      const reference = (src ?? from ?? dynamic).split('?')[0].replace(/\/$/, '/index.html');
      assert.ok(listed.has(path.posix.join(path.posix.dirname(file), reference)), `${file}: ${reference}`);
    }
    // The dashboard's own log addresses are used on the box only
    assert.doesNotMatch(text.replace("fetch('/logs/list')", '').replace("fetch('/' + name)", ''), /(?:src|href)="\/|fetch\('\/|from '\//, `${file} has an absolute URL`);
  }
  for (const item of [...manifest.clips.map((c) => c.url), 'build/firmware.wasm', 'hotspots.json']) {
    assert.ok(listed.has(item), item);
  }

  await s.sync({ keepWav: true });
  assert.throws(() => assembleBundle({ webRoot: s.webRoot, bundle }), /WAV/);
});

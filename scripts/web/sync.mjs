// npm run web:sync -- [SD card or folder] [--event id] [--bitrate 32] [--keep-wav] [--dry-run] [--force]
// Each event in web/events.json is one card. Its clips become small mono MP3s and
// one manifest, generated/<event>.json, that the page and the firmware read.
// MP3s are named by content and shared, so a clip reused by an event is stored once.
// The source is only ever read.
import { execFile } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { promisify } from 'node:util';
import { fileURLToPath } from 'node:url';
import { repoRoot } from './sdk.mjs';
import { clipKey, manifestFiles } from './vote-store.mjs';

const run = promisify(execFile);
export const BITRATES = [16, 24, 32, 48];
const DEFAULT_BITRATE = 32;
const sampleRate = (bitrate) => (bitrate === 16 ? 16000 : 22050);

const listDir = (dir) => (fs.existsSync(dir) ? fs.readdirSync(dir, { withFileTypes: true }) : []);
const byName = (a, b) => (a.name < b.name ? -1 : a.name > b.name ? 1 : 0);

// The files the firmware scans: types/<type>/<mode>/<file> and easter-egg/<egg>/[<mode>/]<file>
function scanSource(source) {
  const clips = [];
  const texts = [];
  const folders = [];
  const types = path.join(source, 'audio', 'types');
  for (const type of listDir(types).filter((entry) => entry.isDirectory()).sort(byName)) {
    for (const mode of listDir(path.join(types, type.name)).filter((entry) => entry.isDirectory()).sort(byName)) {
      folders.push(`audio/types/${type.name}/${mode.name}`);
    }
  }
  const eggs = path.join(source, 'audio', 'easter-egg');
  for (const egg of listDir(eggs).filter((entry) => entry.isDirectory()).sort(byName)) {
    folders.push(`audio/easter-egg/${egg.name}`);
    for (const mode of listDir(path.join(eggs, egg.name)).filter((entry) => entry.isDirectory()).sort(byName)) {
      folders.push(`audio/easter-egg/${egg.name}/${mode.name}`);
    }
  }

  for (const folder of folders) {
    const chosen = new Map();  // One clip per name: an MP3 beats the WAV beside it
    for (const entry of listDir(path.join(source, folder)).sort(byName)) {
      if (!entry.isFile()) continue;
      if (entry.name === 'config.json') texts.push(`${folder}/${entry.name}`);
      const match = /^(.+)\.(wav|mp3)$/i.exec(entry.name);
      if (!match) continue;
      const stem = match[1].toLowerCase();
      if (!chosen.has(stem) || match[2].toLowerCase() === 'mp3') chosen.set(stem, entry.name);
    }
    for (const name of chosen.values()) clips.push(`${folder}/${name}`);
  }
  if (fs.existsSync(path.join(source, 'safari-conf.json'))) texts.push('safari-conf.json');
  return { clips, texts };
}

function hashFile(file) {
  return new Promise((resolve, reject) => {
    const hash = createHash('sha256');
    fs.createReadStream(file).on('data', (chunk) => hash.update(chunk)).on('error', reject)
      .on('end', () => resolve(hash.digest('hex')));
  });
}

async function probe(file) {
  const { stdout } = await run('ffprobe', [
    '-v', 'error', '-select_streams', 'a:0', '-show_entries', 'format=duration:stream=bit_rate', '-of', 'json', file,
  ]);
  const info = JSON.parse(stdout);
  return {
    durationMs: Math.round(Number(info.format?.duration || 0) * 1000),
    bitrate: Number(info.streams?.[0]?.bit_rate || 0),
  };
}

const STRIPPED = ['-map', '0:a:0', '-map_metadata', '-1', '-vn', '-bitexact', '-id3v2_version', '0',
  '-write_id3v1', '0', '-write_xing', '0'];

async function ffmpeg(input, codec, output) {
  await run('ffmpeg', ['-v', 'error', '-y', '-i', input, ...codec, ...STRIPPED, '-f', 'mp3', output]);
}

async function produce(input, output, { bitrate, isMp3, keepWav, sourceBitrate }) {
  if (!isMp3 && keepWav) return fs.promises.copyFile(input, output);
  const encode = ['-c:a', 'libmp3lame', '-ac', '1', '-ar', String(sampleRate(bitrate)), '-b:a', `${bitrate}k`,
    '-compression_level', '0'];
  const copy = ['-c:a', 'copy'];
  if (!isMp3) return ffmpeg(input, encode, output);
  if (sourceBitrate > bitrate * 1000) {
    await ffmpeg(input, encode, output);
    // A re-encode that grew the file is no use
    if (fs.statSync(output).size <= fs.statSync(input).size) return undefined;
  }
  return ffmpeg(input, copy, output);
}

async function inParallel(items, jobs, work) {
  let next = 0;
  await Promise.all(Array.from({ length: Math.min(jobs, items.length) }, async () => {
    while (next < items.length) await work(items[next++]);
  }));
}

function walkFiles(dir) {
  return listDir(dir).flatMap((entry) => {
    const full = path.join(dir, entry.name);
    return entry.isDirectory() ? walkFiles(full) : [full];
  });
}
const folderSize = (dir) => walkFiles(dir).reduce((total, file) => total + fs.statSync(file).size, 0);

function removeEmptyFolders(dir) {
  for (const entry of listDir(dir)) {
    if (entry.isDirectory()) removeEmptyFolders(path.join(dir, entry.name));
  }
  if (fs.existsSync(dir) && fs.readdirSync(dir).length === 0) fs.rmdirSync(dir);
}

function readManifest(file) {
  try {
    return JSON.parse(fs.readFileSync(file, 'utf8'));
  } catch {
    return null;
  }
}

// Temp file then rename, so a reader never sees half a manifest
async function writeAtomic(file, text) {
  const temp = `${file}.tmp`;
  fs.writeFileSync(temp, text);
  for (let attempt = 1; ; attempt++) {
    try {
      fs.renameSync(temp, file);
      return;
    } catch (error) {
      // Windows refuses while a reader has the old file open
      if (attempt >= 20) throw error;
      await new Promise((resolve) => setTimeout(resolve, 50));
    }
  }
}

// Outputs that no event uses. Only ever inside our own audio folder.
function dropUnusedAudio(outDir) {
  const manifests = manifestFiles(outDir).map(readManifest);
  if (manifests.some((manifest) => !manifest?.clips)) return;  // Unreadable: its clips may still be needed
  const used = new Set(manifests.flatMap((manifest) => manifest.clips.map((clip) => path.basename(clip.url))));
  const audioDir = path.join(outDir, 'audio');
  for (const file of walkFiles(audioDir)) {
    if (path.dirname(file) !== audioDir || !used.has(path.basename(file))) fs.rmSync(file);
  }
  removeEmptyFolders(audioDir);
}

const isInside = (child, parent) => {
  const relative = path.relative(parent, child);
  return relative === '' || (!relative.startsWith('..') && !path.isAbsolute(relative));
};

export const scanFolder = (source) => scanSource(source).clips.map((clip) => path.join(source, clip));

export async function syncAudio({
  source, outDir, event = 'card', bitrate, keepWav = false, dryRun = false, force = false,
  jobs = Math.max(1, Math.floor(os.availableParallelism() / 2)), log = () => {},
}) {
  source = path.resolve(source);
  outDir = path.resolve(outDir);
  if (isInside(outDir, source) || isInside(source, outDir)) {
    throw new Error('The source and the output folder must not contain each other');
  }
  const manifestFile = path.join(outDir, `${event}.json`);
  const previous = readManifest(manifestFile);
  const settings = { bitrate: bitrate ?? previous?.settings?.bitrate ?? DEFAULT_BITRATE };
  if (!BITRATES.includes(settings.bitrate)) throw new Error(`--bitrate must be one of ${BITRATES.join(', ')}`);

  if (!force && !fs.existsSync(path.join(source, 'audio', 'types'))) {
    throw new Error(`No audio/types folder in ${source}. Is the card plugged in? Nothing was changed. `
      + '(--force syncs anyway and removes every clip.)');
  }
  const scanned = scanSource(source);
  const before = previous?.clips ?? [];
  const keys = new Set(scanned.clips.map((clip) => clipKey(`/${clip}`)));
  const gone = before.filter((clip) => !keys.has(clipKey(clip.path)));
  if (!force && gone.length * 2 > before.length) {
    throw new Error(`This sync would remove ${gone.length} of ${before.length} clips. Nothing was changed. `
      + 'Check the source, or use --force if that is what you want.');
  }

  const audioDir = path.join(outDir, 'audio');
  const sizeBefore = folderSize(audioDir);
  const known = new Map(before.map((clip) => [clip.path, clip]));
  const summary = { added: [], changed: [], removed: [], unchanged: [], failed: [], sizeBefore };
  const clips = [];
  let tempCount = 0;
  const converting = new Map();  // Output -> promise: two copies of one clip convert once
  if (!dryRun) {
    fs.mkdirSync(outDir, { recursive: true });
    // Left behind by a sync that was interrupted
    for (const name of fs.readdirSync(outDir).filter((entry) => entry.startsWith('.converting-'))) {
      fs.rmSync(path.join(outDir, name), { force: true });
    }
  }

  await inParallel(scanned.clips, jobs, async (relative) => {
    const sdPath = `/${relative}`;
    const input = path.join(source, relative);
    const old = known.get(sdPath);
    const temp = path.join(outDir, `.converting-${process.pid}-${tempCount++}`);
    try {
      const stat = fs.statSync(input);
      const isMp3 = /\.mp3$/i.test(relative);
      const keep = keepWav && !isMp3;
      const sameSource = old && old.sourceSize === stat.size && old.sourceMtimeMs === Math.round(stat.mtimeMs);
      const sourceHash = sameSource ? old.sourceHash : await hashFile(input);
      const encoding = keep ? 'wav' : `mp3-${settings.bitrate}`;
      const outRelative = `audio/${sourceHash.slice(0, 16)}${keep ? '.wav' : `-${settings.bitrate}.mp3`}`;
      const output = path.join(outDir, outRelative);
      const entry = {
        path: sdPath, url: `generated/${outRelative}`, durationMs: old?.durationMs, sourceHash,
        sourceSize: stat.size, sourceMtimeMs: Math.round(stat.mtimeMs), encoding,
      };
      if (old && old.sourceHash === sourceHash && old.encoding === encoding && fs.existsSync(output)) {
        summary.unchanged.push(sdPath);
        clips.push(entry);
        return;
      }
      (old ? summary.changed : summary.added).push(sdPath);
      if (dryRun) return;

      const info = await probe(input);
      entry.durationMs = info.durationMs;
      if (!converting.has(output)) {
        converting.set(output, (async () => {
          if (fs.existsSync(output)) return;  // Another event has it already
          await produce(input, temp, { ...settings, isMp3, keepWav: keep, sourceBitrate: info.bitrate });
          fs.mkdirSync(path.dirname(output), { recursive: true });
          fs.renameSync(temp, output);
          log(`converted ${sdPath}`);
        })());
      }
      await converting.get(output);
      clips.push(entry);
    } catch (error) {
      fs.rmSync(temp, { force: true });
      summary.failed.push(`${sdPath}: ${(error.stderr || error.message).trim().split('\n')[0]}`);
      if (old) clips.push(old);  // Keep the last good version
    }
  });

  const paths = new Set(scanned.clips.map((clip) => `/${clip}`));
  summary.removed = before.filter((clip) => !paths.has(clip.path)).map((clip) => clip.path);
  for (const list of [summary.added, summary.changed, summary.removed, summary.failed]) list.sort();

  if (dryRun) return summary;

  clips.sort((a, b) => (a.path < b.path ? -1 : 1));
  const files = scanned.texts.map((relative) => ({
    path: `/${relative}`, text: fs.readFileSync(path.join(source, relative), 'utf8'),
  }));
  fs.mkdirSync(audioDir, { recursive: true });
  await writeAtomic(manifestFile, `${JSON.stringify({ version: 1, settings, clips, files }, null, 1)}\n`);

  dropUnusedAudio(outDir);
  summary.sizeAfter = folderSize(audioDir);
  return summary;
}

const megabytes = (bytes) => `${(bytes / 1e6).toFixed(1)} MB`;

async function main(args) {
  const options = { outDir: path.join(repoRoot, 'web', 'generated') };
  const events = JSON.parse(fs.readFileSync(path.join(repoRoot, 'web', 'events.json'), 'utf8'));
  let source;
  let eventId;
  for (let i = 0; i < args.length; i++) {
    const arg = args[i];
    if (arg === '--keep-wav') options.keepWav = true;
    else if (arg === '--dry-run') options.dryRun = true;
    else if (arg === '--force') options.force = true;
    else if (arg === '--event') eventId = args[++i];
    else if (arg.startsWith('--event=')) eventId = arg.slice(8);
    else if (arg === '--bitrate') options.bitrate = Number(args[++i]);
    else if (arg.startsWith('--bitrate=')) options.bitrate = Number(arg.slice(10));
    else if (arg.startsWith('--')) throw new Error(`Unknown option ${arg}`);
    // cmd.exe turns "E:\" into E:" , so drop a stray quote
    else source = arg.replace(/"$/, '\\');
  }
  if (eventId && !events.some((event) => event.id === eventId)) {
    throw new Error(`Unknown event ${eventId}. In web/events.json: ${events.map((event) => event.id).join(', ')}`);
  }
  // A card on the command line has to say whose it is, or it could replace the wrong event
  if (source && !eventId) throw new Error(`Add --event and one of: ${events.map((event) => event.id).join(', ')}`);
  for (const event of events.filter((entry) => !eventId || entry.id === eventId)) {
    console.log(`\n${event.name}`);
    await syncEvent({ ...options, event: event.id, source: source ?? path.resolve(repoRoot, event.folder) });
  }

  // Events taken out of events.json
  const known = new Set(events.map((event) => `${event.id}.json`));
  const stale = manifestFiles(options.outDir).filter((file) => !known.has(path.basename(file)));
  for (const file of stale) {
    console.log(`${options.dryRun ? 'would drop' : 'dropped'} ${path.basename(file)}, not in events.json`);
    if (!options.dryRun) fs.rmSync(file);
  }
  if (stale.length && !options.dryRun) dropUnusedAudio(options.outDir);
}

async function syncEvent(options) {
  const summary = await syncAudio(options);
  if (options.dryRun) {
    for (const kind of ['added', 'changed', 'removed']) {
      for (const clip of summary[kind]) console.log(`would be ${kind}: ${clip}`);
    }
  }
  console.log(`added ${summary.added.length}, changed ${summary.changed.length}, `
    + `removed ${summary.removed.length}, unchanged ${summary.unchanged.length}`);
  console.log(options.dryRun
    ? `Dry run, nothing written. Current size ${megabytes(summary.sizeBefore)}`
    : `Size before ${megabytes(summary.sizeBefore)}, after ${megabytes(summary.sizeAfter)}`);
  if (summary.failed.length) {
    console.error(`Failed (${summary.failed.length}):\n  ${summary.failed.join('\n  ')}`);
    process.exitCode = 1;
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main(process.argv.slice(2)).catch((error) => {
    console.error(error.message);
    process.exit(1);
  });
}

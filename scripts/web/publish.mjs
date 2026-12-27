// npm run web:publish [-- --dry-run]. Assembles a static copy of the page in
// web-publish/ and pushes it to the gh-pages branch of origin as one fresh commit.
// The push runs in a throwaway git repo: the working tree, index and branch of
// this checkout are never touched. GitHub runs it too, on every push to main, with
// the clips that are already published (.github/workflows/web-tests.yml).
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { repoRoot } from './sdk.mjs';
import { webpMetadata } from './webp.mjs';

// Nothing outside this list and the manifest's clips goes out
const SITE_FILES = [
  'index.html', 'about.html', 'css/app.css', 'css/about.css', 'js/about.js', 'js/analytics.js', 'js/backend-status.js', 'js/events.js', 'js/telemetry.js', 'js/app.js', 'js/audio.js', 'js/controls.js', 'js/edit-mode.js', 'js/firmware.js', 'js/positions.js', 'js/screen.js', 'js/speed.js',
  'js/time-panel.js', 'js/votes.js', 'js/wallclock.js', 'assets/box-photo.webp', 'assets/secret-button.webp', 'hotspots.json',
  'build/firmware.mjs', 'build/firmware.wasm',
  ...['setup', 'field', 'night-visitor', 'lounge', 'camp', 'table', 'night', 'night-table']
    .flatMap((name) => [`assets/gallery/${name}.webp`, `assets/gallery/${name}-small.webp`]),
];
export const DOMAIN = 'safari.jookoi.com';  // GitHub Pages reads it from the CNAME file
const MAX_BUNDLE = 900e6;
const MAX_FILE = 95e6;

const walk = (dir) => fs.readdirSync(dir, { withFileTypes: true }).flatMap((entry) => {
  const full = path.join(dir, entry.name);
  return entry.isDirectory() ? walk(full) : [full];
});

export function assembleBundle({ webRoot, bundle }) {
  fs.rmSync(bundle, { recursive: true, force: true });
  const copy = (relative) => {
    const from = path.join(webRoot, relative);
    if (!fs.existsSync(from)) {
      const hint = relative.startsWith('build/') ? 'npm run wasm' : 'npm run web:sync';
      throw new Error(`Missing ${relative}. Run: ${hint}`);
    }
    const to = path.join(bundle, relative);
    fs.mkdirSync(path.dirname(to), { recursive: true });
    fs.copyFileSync(from, to);
  };

  SITE_FILES.forEach(copy);
  // The page that lists every clip, built by jookoi-text-to-voice
  for (const file of walk(path.join(webRoot, 'tracks'))) copy(path.relative(webRoot, file));
  // Source folders are ours, not the visitor's
  const events = JSON.parse(fs.readFileSync(path.join(webRoot, 'events.json'), 'utf8')).map(({ id, name }) => ({ id, name }));
  fs.writeFileSync(path.join(bundle, 'events.json'), JSON.stringify(events));
  let manifestText = '';
  const clips = new Map();
  for (const event of events) {
    copy(`generated/${event.id}.json`);
    const text = fs.readFileSync(path.join(bundle, `generated/${event.id}.json`), 'utf8');
    const manifest = JSON.parse(text);
    if (!manifest.clips.length) throw new Error(`${event.name} has no clips. Run: npm run web:sync`);
    manifestText += text;
    for (const clip of manifest.clips) clips.set(clip.url, clip);
  }
  for (const clip of clips.values()) {
    if (/\.wav$/i.test(clip.url)) throw new Error('The clips include WAV (--keep-wav). Run: npm run web:sync');
    if (!/^generated\/audio\/[^\\]+\.mp3$/.test(clip.url) || clip.url.split('/').includes('..')) {
      throw new Error(`Unexpected clip url in the manifest: ${clip.url}`);
    }
    copy(clip.url);
  }
  fs.copyFileSync(path.join(webRoot, 'config.public.js'), path.join(bundle, 'config.js'));
  fs.mkdirSync(path.join(bundle, 'telemetry'));
  for (const name of ['index.html', 'highcharts.js', 'heatmap.js', 'camp.webp']) {
    fs.copyFileSync(path.join(repoRoot, 'sd-card-sample', 'logs', name), path.join(bundle, 'telemetry', name));
  }
  addVersions(bundle);
  fs.writeFileSync(path.join(bundle, '.nojekyll'), '');
  fs.writeFileSync(path.join(bundle, 'CNAME'), `${DOMAIN}\n`);

  const user = os.userInfo().username;
  if (/[a-z]:\\\\|\/Users\/|\/home\//i.test(manifestText) || manifestText.includes(user)) {
    throw new Error('The manifest holds a local path or user name');
  }
  for (const image of SITE_FILES.filter((file) => file.endsWith('.webp'))) {
    if (webpMetadata(fs.readFileSync(path.join(bundle, image))).length) throw new Error(`${image} still has metadata`);
  }

  const files = walk(bundle);
  let size = 0;
  for (const file of files) {
    const bytes = fs.statSync(file).size;
    if (bytes > MAX_FILE) throw new Error(`Over 95 MB: ${path.relative(bundle, file)}`);
    size += bytes;
  }
  if (size > MAX_BUNDLE) throw new Error(`Bundle is ${(size / 1e6).toFixed(0)} MB, the limit is 900 MB`);
  return { files: files.length, size, clips: clips.size };
}

// Browsers keep a file for 10 minutes. Without this a visitor can get the new page with the old
// script. One version for all files, or a module that two others import would load twice.
// The dashboard in telemetry/ is one file and has versions of its own.
function addVersions(bundle) {
  const files = walk(bundle).filter((file) => /\.(html|css|m?js)$/.test(file) && path.relative(bundle, file).split(path.sep)[0] !== 'telemetry').sort();
  const hash = createHash('sha256');
  for (const file of [...files, path.join(bundle, 'build/firmware.wasm')]) hash.update(fs.readFileSync(file));
  const version = `?v=${hash.digest('hex').slice(0, 8)}`;
  for (const file of files) {
    const text = fs.readFileSync(file, 'utf8');
    const changed = path.basename(file) === 'firmware.mjs'
      ? text.replace(/(["'])firmware\.wasm\1/g, `$1firmware.wasm${version}$1`)
      : text.replace(/((?:src|href)="(?!https?:|data:)[^"?#]+\.(?:css|js))"/g, `$1${version}"`)
        .replace(/((?:from |import |import\()'\.[^'?]+\.m?js)'/g, `$1${version}'`);
    if (changed !== text) fs.writeFileSync(file, changed);
  }
}

export function push(bundle) {
  const read = (...args) => execFileSync('git', args, { cwd: repoRoot, encoding: 'utf8' }).trim();
  const remote = process.env.PUBLISH_REMOTE || read('remote', 'get-url', 'origin');
  const gitDir = fs.mkdtempSync(path.join(os.tmpdir(), 'hippie-publish-'));
  const git = (...args) => execFileSync('git', [`--git-dir=${gitDir}`, `--work-tree=${bundle}`, ...args],
    { cwd: bundle, stdio: ['ignore', 'pipe', 'inherit'], encoding: 'utf8' });
  try {
    git('init', '--quiet');
    git('config', 'core.autocrlf', 'false');
    for (const key of ['user.name', 'user.email']) git('config', key, read('config', key));
    git('add', '--all', '--force');  // Force: global ignore rules must not drop files
    const message = ['Publish web version', process.env.PUBLISH_TRAILER].filter(Boolean).join('\n\n');
    git('commit', '--quiet', '--no-verify', '-m', message);
    git('push', '--force', remote, 'HEAD:refs/heads/gh-pages');
  } finally {
    fs.rmSync(gitDir, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const bundle = path.join(repoRoot, 'web-publish');
    const result = assembleBundle({ webRoot: path.join(repoRoot, 'web'), bundle });
    console.log(`Bundle: ${result.files} files (${result.clips} clips), ${(result.size / 1e6).toFixed(1)} MB in ${bundle}`);
    if (process.argv.includes('--dry-run')) {
      console.log('Dry run: nothing pushed.');
    } else {
      push(bundle);
      console.log('Pushed to the gh-pages branch of origin.');
    }
  } catch (error) {
    console.error(error.message);
    process.exit(1);
  }
}

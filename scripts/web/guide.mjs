// npm run safari. Walks through everything around the web version and explains it.
// The help texts are the sections of docs/web-guide.md.
import { execFileSync, spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import * as ui from '@clack/prompts';
import { assembleBundle, DOMAIN, push } from './publish.mjs';
import { repoRoot } from './sdk.mjs';
import { scanFolder, syncAudio } from './sync.mjs';

const web = path.join(repoRoot, 'web');
const generated = path.join(web, 'generated');
const eventsFile = path.join(web, 'events.json');
const site = `https://${DOMAIN}`;
const JUST_CHANGED_MS = 2 * 60e3;

const readEvents = () => JSON.parse(fs.readFileSync(eventsFile, 'utf8'));
const folderOf = (event) => path.resolve(repoRoot, event.folder);
const hasClips = (folder) => fs.existsSync(path.join(folder, 'audio', 'types'));
const megabytes = (bytes) => `${(bytes / 1e6).toFixed(0)} MB`;
const plural = (count, word) => `${count} ${word}${count === 1 ? '' : 's'}`;

class Back extends Error {}
async function ask(prompt) {
  const answer = await prompt;
  if (ui.isCancel(answer)) throw new Back();
  return answer;
}
const yes = (message, initialValue = true) => ask(ui.confirm({ message, initialValue }));

async function busy(title, work) {
  const spinner = ui.spinner();
  spinner.start(title);
  try {
    const done = await work((text) => spinner.message(text));
    spinner.stop(typeof done === 'string' ? done : title);
    return done;
  } catch (error) {
    spinner.error(`${title}: failed`);
    throw error;
  }
}

async function getText(url) {
  try {
    const answer = await fetch(url, { cache: 'no-store', signal: AbortSignal.timeout(10000) });
    return answer.ok ? await answer.text() : null;
  } catch {
    return null;
  }
}

function localManifest(event) {
  try {
    return fs.readFileSync(path.join(generated, `${event.id}.json`), 'utf8');
  } catch {
    return null;
  }
}

// ---------------------------------------------------------------- update

function listChanges(event, summary) {
  const lines = [];
  for (const [kind, sign] of [['added', '+'], ['changed', '~'], ['removed', '-']]) {
    const clips = summary[kind];
    if (clips.length) lines.push(`${clips.length} ${kind}`);
    for (const clip of clips.slice(0, 12)) lines.push(`  ${sign} ${clip.replace('/audio/', '')}`);
    if (clips.length > 12) lines.push(`  and ${clips.length - 12} more`);
  }
  ui.note(lines.length ? lines.join('\n') : 'No changed clips.', event.name);
}

function buildIfNeeded() {
  const newest = (dir) => Math.max(...fs.readdirSync(dir, { withFileTypes: true }).map((entry) => {
    const full = path.join(dir, entry.name);
    return entry.isDirectory() ? newest(full) : fs.statSync(full).mtimeMs;
  }));
  const wasm = path.join(web, 'build', 'firmware.wasm');
  const sources = Math.max(...['src', 'include', 'web/firmware'].map((dir) => newest(path.join(repoRoot, dir))));
  if (fs.existsSync(wasm) && fs.statSync(wasm).mtimeMs > sources) return;
  ui.log.step('The firmware code is newer than its browser version. Compiling it.');
  const { status } = spawnSync(process.execPath, [path.join(import.meta.dirname, 'build-wasm.mjs')], { stdio: 'inherit' });
  if (status) throw new Error('Compiling failed, nothing was published.');
}

// Code that is only here would go online now and disappear with the next automatic publish
function warnAboutLocalChanges() {
  const git = (...args) => execFileSync('git', args, { cwd: repoRoot, encoding: 'utf8' }).trim();
  const paths = ['web', 'src', 'include', 'sd-card-sample/logs'];
  let different;
  try {
    different = git('status', '--porcelain', '--', ...paths) || git('diff', '--name-only', 'origin/main', '--', ...paths);
  } catch {
    return;
  }
  if (!different) return;
  ui.log.warn('Some code here is not on main in GitHub yet. It goes online now, but the next push to main\n'
    + `replaces it with the version on main. Commit and push it to keep it:\n${different.split('\n').slice(0, 8).join('\n')}`);
}

async function publish() {
  buildIfNeeded();
  warnAboutLocalChanges();
  const bundle = path.join(repoRoot, 'web-publish');
  await busy('Collecting the page and its clips', async () => {
    const result = assembleBundle({ webRoot: web, bundle });
    return `Ready to upload: ${plural(result.clips, 'clip')}, ${megabytes(result.size)}`;
  });
  if (!await yes(`Put this on ${site}? Everyone can then open the page and download the clips.`)) {
    ui.log.info('Nothing was uploaded. Pick "Update the website" again when you are ready.');
    return;
  }
  await busy('Uploading to GitHub (can take a minute)', async () => {
    push(bundle);
    return 'Uploaded to GitHub';
  });

  const last = readEvents().at(-1);
  const isLive = await busy('Waiting for GitHub to put it online, usually 1 to 3 minutes', async (message) => {
    const started = Date.now();
    while (Date.now() - started < 6 * 60e3) {
      if (await getText(`${site}/generated/${last.id}.json`) === localManifest(last)
        && await getText(`${site}/index.html`) === fs.readFileSync(path.join(bundle, 'index.html'), 'utf8')) return true;
      message(`Waiting for GitHub to put it online (${Math.round((Date.now() - started) / 1000)} s)`);
      await new Promise((resolve) => setTimeout(resolve, 5000));
    }
    return false;
  });
  if (isLive) ui.log.success(`It is live: ${site}`);
  else ui.log.warn(`Uploaded, but not visible yet. Try ${site} in ten minutes, then "Check that everything works".`);
}

async function update() {
  ui.log.info('This compares your SD card folders with the website, shows what changed, makes small MP3 copies\n'
    + 'and puts them online. Your original files are only read. You are asked before anything is uploaded.');
  const all = readEvents();
  const missing = all.filter((event) => !hasClips(folderOf(event)));
  for (const event of missing) ui.log.warn(`${event.name}: no clips in ${event.folder}. Its published clips stay as they are.`);
  const events = all.filter((event) => !missing.includes(event));

  const plans = [];
  let fresh = 0;
  for (const event of events) {
    const options = { source: folderOf(event), outDir: generated, event: event.id };
    const summary = await busy(`Comparing ${event.name}`, () => syncAudio({ ...options, dryRun: true }));
    listChanges(event, summary);
    fresh += scanFolder(options.source).filter((file) => Date.now() - fs.statSync(file).mtimeMs < JUST_CHANGED_MS).length;
    plans.push({ event, options });
  }
  if (fresh) {
    ui.log.warn(`${plural(fresh, 'clip')} changed in the last two minutes. If a program is still writing clips, wait for it:\n`
      + 'a half-written clip would be published cut off.');
    if (!await yes('Continue anyway?', false)) return;
  }
  if (!await yes('Make the MP3 copies? This stays on your computer.')) return;

  const failed = [];
  for (const { event, options } of plans) {
    await busy(`Converting ${event.name}`, async (message) => {
      const summary = await syncAudio({ ...options, log: message });
      failed.push(...summary.failed);
      return `${event.name}: ${plural(summary.added.length + summary.changed.length, 'clip')} updated, ${summary.removed.length} removed`;
    });
  }
  if (failed.length) {
    ui.log.error(`These clips could not be converted. New ones are left out, old ones keep their last version:\n${failed.join('\n')}`);
    if (!await yes('Publish without them?', false)) return;
  }
  ui.log.info('To listen first, answer No below and pick "Try it on this computer". Your copies are kept.');
  await publish();
}

// ---------------------------------------------------------------- the rest

async function tryLocally() {
  ui.log.info('This runs the page on your computer only. Phones on the same Wi-Fi can open it too.\nPress Ctrl+C to stop it.');
  buildIfNeeded();
  process.removeAllListeners('SIGINT');
  process.on('SIGINT', () => {});  // Ctrl+C stops the server, not this guide
  spawnSync(process.execPath, [path.join(import.meta.dirname, 'serve.mjs')], { stdio: 'inherit' });
}

async function check() {
  const lines = [];
  const say = (ok, text) => lines.push(`${ok ? '✔' : '✖'} ${text}`);
  await busy('Checking', async () => {
    say(!spawnSync('ffmpeg', ['-version']).error, 'ffmpeg is installed (makes the MP3 copies)');
    for (const event of readEvents()) {
      say(hasClips(folderOf(event)), `${event.name}: folder ${event.folder}`);
      const online = await getText(`${site}/generated/${event.id}.json`);
      const local = localManifest(event);
      say(online, `${event.name}: ${online ? `online with ${plural(JSON.parse(online).clips.length, 'clip')}` : 'not online'}`);
      if (online && local && online !== local) lines.push('  differs from the copies on this computer. "Update the website" fixes that');
    }
    say(await getText(`${site}/index.html`), `${site} opens`);
    const [, api] = /api: '([^']*)'/.exec(fs.readFileSync(path.join(web, 'config.public.js'), 'utf8')) ?? [];
    if (api) say(await getText(`${api}status`), `votes and telemetry server (${api})`);
    else lines.push('- votes and telemetry are not connected yet (web/config.public.js)');
    return 'Checked';
  });
  ui.note(lines.join('\n'), 'State');
  if (lines.some((line) => line.startsWith('✖'))) ui.log.info('For the lines with ✖, see Help, "Something is broken".');
}

async function addEvent() {
  ui.log.info('An event is one folder with exactly what was on its SD card. Visitors pick events from a list.');
  const events = readEvents();
  const name = (await ask(ui.text({
    message: 'What is the event called? Visitors see this.', placeholder: 'Borderland 2027',
    validate: (value) => (value?.trim() ? undefined : 'Type a name'),
  }))).trim();
  const id = name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
  if (!id || events.some((event) => event.id === id)) throw new Error(`There is already an event like "${name}", or the name has no letters.`);
  const folder = (await ask(ui.text({
    message: `Which folder has its clips? A name inside ${repoRoot}, or a full path.`,
    validate: (value) => (value && hasClips(path.resolve(repoRoot, value.trim())) ? undefined : 'No audio/types folder in there'),
  }))).trim();
  if (!await yes(`Add "${name}" as the event visitors see first? Its link will be ${site}/?event=${id}`)) return;
  events.push({ id, name, folder });
  fs.writeFileSync(eventsFile, `[\n${events.map((event) => `  ${JSON.stringify(event).replace(/^\{/, '{ ').replace(/\}$/, ' }')
    .replaceAll('":"', '": "').replaceAll('","', '", "')}`).join(',\n')}\n]\n`);
  ui.log.success('Added to web/events.json.');
  ui.log.warn('Commit and push web/events.json, or the next automatic publish leaves the event out.');
  ui.log.info('Next: "Update the website".');
}

async function showVotes() {
  ui.log.info('Votes given on this computer. Votes from the public page are on data.jookoi.com.');
  spawnSync(process.execPath, [path.join(import.meta.dirname, 'votes-report.mjs')], { stdio: 'inherit' });
}

async function help() {
  const text = fs.readFileSync(path.join(repoRoot, 'docs', 'web-guide.md'), 'utf8').replaceAll('\r', '');
  const sections = text.split(/^## /m).slice(1).map((section) => {
    const end = section.indexOf('\n');
    return { title: section.slice(0, end), body: section.slice(end).trim() };
  });
  for (;;) {
    const index = await ask(ui.select({
      message: 'What do you want to know?',
      options: [...sections.map(({ title }, value) => ({ value, label: title })), { value: -1, label: 'Back' }],
    }));
    if (index < 0) return;
    ui.log.message(`${sections[index].title}\n\n${sections[index].body}`);
  }
}

const ACTIONS = [
  { value: update, label: 'Update the website', hint: 'new or changed clips: compare, convert, publish' },
  { value: tryLocally, label: 'Try it on this computer', hint: 'also from a phone on the same Wi-Fi' },
  { value: check, label: 'Check that everything works', hint: 'folders, website, server' },
  { value: addEvent, label: 'Add an event' },
  { value: showVotes, label: 'See likes and dislikes' },
  { value: help, label: 'Help', hint: 'how this project works' },
];

ui.intro('Hippie Safari, web version');
ui.log.message(`The box in a browser, at ${site}.\nEvents: ${readEvents().map((event) => event.name).join(', ')}.\n`
  + 'Nothing is changed or uploaded without asking. Esc goes back.');
for (;;) {
  const action = await ui.select({ message: 'What do you want to do?', options: [...ACTIONS, { value: null, label: 'Quit' }] });
  if (ui.isCancel(action) || !action) break;
  try {
    await action();
  } catch (error) {
    if (!(error instanceof Back)) ui.log.error(error.message);
  }
}
ui.outro('Done. Come back any time with: npm run safari');

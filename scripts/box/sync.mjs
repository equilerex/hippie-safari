// npm run box:sync [go]. Makes audio/ on the card in the box the same as _jookoi-new-sd/audio, over Wi-Fi.
// Without go it only says what it would do. The folder on this computer is always right, the box never changes it.
// Clips that only moved are renamed on the card. What is replaced or removed goes to the trash of the card.
// Compares sizes: a new take has another length. Reading them takes some minutes.
import fs from 'node:fs';
import path from 'node:path';
import { get, openCard, reachBox } from './real-box.mjs';

const root = path.resolve(import.meta.dirname, '../../_jookoi-new-sd');
const go = process.argv.includes('go');
const nameOf = (file) => path.posix.basename(file);
const folderOf = (file) => path.posix.dirname(file);
const skipped = (name) => name.startsWith('_');  // _replaced holds older versions

function filesHere(folder, files = new Map()) {
  for (const entry of fs.readdirSync(path.join(root, folder), { withFileTypes: true })) {
    const file = `${folder}/${entry.name}`;
    if (entry.isDirectory()) skipped(entry.name) || filesHere(file, files);
    else files.set(file, fs.statSync(path.join(root, file)).size);
  }
  return files;
}

async function filesOnBox(card, folder, files = new Map(), folders = new Set()) {
  folders.add(folder);
  for (const entry of await card.list(folder)) {
    const file = `${folder}/${entry.name}`;
    if (entry.folder) skipped(entry.name) || await filesOnBox(card, file, files, folders);
    else files.set(file, await card.size(file));
  }
  return { files, folders };
}

const here = filesHere('/audio');
if (![...here.keys()].some((file) => file.endsWith('.wav'))) throw new Error('No clips in _jookoi-new-sd/audio');
await reachBox();
const card = await openCard();
const { files: box, folders } = await filesOnBox(card, '/audio');

const extra = new Set([...box.keys()].filter((file) => !here.has(file)));
const moves = [];
const sends = [];
for (const [file, size] of here) {
  if (box.get(file) === size) continue;
  const old = box.has(file) || !file.endsWith('.wav') ? undefined
    : [...extra].find((other) => nameOf(other) === nameOf(file) && box.get(other) === size);
  if (old) extra.delete(old), moves.push([old, file]);
  else sends.push(file);
}
const megabytes = sends.reduce((sum, file) => sum + here.get(file), 0) / 1e6;
console.log(`${here.size} files here, ${box.size} on the box: ${moves.length} to move, ${extra.size} to remove, ${sends.length} to send (${megabytes.toFixed(1)} MB)`);
if (!go || !(moves.length + extra.size + sends.length)) process.exit();

async function needFolder(folder) {
  if (folders.has(folder)) return;
  await needFolder(folderOf(folder));
  await card.makeFolder(folder);
  folders.add(folder);
}
for (const [from, to] of moves) {
  await needFolder(folderOf(to));
  await card.move(from, to);
}
for (const file of extra) await card.toTrash(file);
console.log('Moved and removed. Sending');
const start = Date.now();
let sent = 0;
for (const file of sends) {
  await needFolder(folderOf(file));
  await card.write(file, new Blob([fs.readFileSync(path.join(root, file))]), { replace: true });
  sent += here.get(file);
  console.log(`${(sent / 1e6).toFixed(1)} MB, ${Math.round(sent / (Date.now() - start))} KB/s  ${file}`);
}

const after = (await filesOnBox(card, '/audio')).files;
const wrong = [...new Set([...here.keys(), ...after.keys()])].filter((file) => here.get(file) !== after.get(file));
if (wrong.length) {
  console.log(`Still different, run it again: ${wrong.join(', ')}`);
  process.exit(1);
}
await card.restart();
await new Promise((resolve) => setTimeout(resolve, 5000));
await reachBox();
console.log(`The same now, and restarted: ${JSON.stringify(await get('/health'))}`);

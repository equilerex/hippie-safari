// npm run web:notes [-- --json]. The notes from safari.jookoi.com/tracks/, by place on the card.
import fs from 'node:fs';
import path from 'node:path';
import { filesPassword } from '../files-password.mjs';
import { repoRoot } from './sdk.mjs';
import { clipKey, manifestFiles } from './vote-store.mjs';

const { api } = (await import('../../web/config.public.js')).default;
const response = await fetch(`${api}notes`, { headers: { 'X-Notes-Password': filesPassword() } });
if (response.status === 401) throw new Error('The server has another password. Run npm run notes:password in jookoi-pages-data');
if (!response.ok) throw new Error(`The server answered ${response.status}`);
const { notes } = await response.json();

const texts = JSON.parse(fs.readFileSync(path.join(repoRoot, 'web', 'tracks', 'texts.json'), 'utf8'));
const places = new Map();
for (const file of manifestFiles(path.join(repoRoot, 'web', 'generated'))) {
  for (const clip of JSON.parse(fs.readFileSync(file, 'utf8')).clips) places.set(clip.sourceHash, clipKey(clip.path));
}
const rows = Object.entries(notes).map(([hash, { text, clip, changed }]) => {
  const { title = '', voice = '', group = '' } = texts[hash] ?? {};
  return { clip: places.get(hash) ?? clip, title, voice, group, text, changed, hash };
}).sort((a, b) => a.clip.localeCompare(b.clip));

if (process.argv.includes('--json')) console.log(JSON.stringify(rows, null, 1));
else if (!rows.length) console.log('No notes yet.');
else for (const { clip, title, voice, group, text, changed } of rows) {
  console.log(`\n${clip}\n  "${title}", ${voice}, group ${group}. ${changed.slice(0, 16)}\n  ${text.replaceAll('\n', '\n  ')}`);
}

// npm run web:votes [-- --csv]. Most disliked first.
import path from 'node:path';
import { playCounter } from './plays.mjs';
import { repoRoot } from './sdk.mjs';
import { manifestReader, readVotes, tally } from './vote-store.mjs';

const dataDir = path.join(repoRoot, 'web-votes');
const plays = playCounter(path.join(dataDir, 'telemetry'));
const clips = manifestReader(path.join(repoRoot, 'web', 'generated'))();
if (clips.size === 0) {
  console.error('No manifest: every voted clip would look missing. Run: npm run web:sync');
  process.exit(1);
}
const report = tally(readVotes(path.join(dataDir, 'votes.jsonl')), clips);
const rows = [
  ...report.clips.map((row) => ({ ...row, status: row.movedFrom.length ? 'moved' : 'present' })),
  ...report.missing.map((row) => ({ ...row, status: 'missing' })),
].map((row) => ({ ...row, plays: plays.of(row.clip) }));

if (process.argv.includes('--csv')) {
  const quote = (value) => `"${String(value).replaceAll('"', '""')}"`;
  console.log('status,clip,people_liked,people_disliked,net,like_taps,dislike_taps,earlier_like_taps,'
    + 'earlier_dislike_taps,moved_from,plays');
  for (const row of rows) {
    console.log([row.status, quote(row.clip), row.likes, row.dislikes, row.net, row.likeTaps, row.dislikeTaps,
      row.earlierLikeTaps, row.earlierDislikeTaps, quote(row.movedFrom.join('; ')), row.plays].join(','));
  }
} else if (!rows.length) {
  console.log('No votes yet.');
} else {
  const print = (title, list) => {
    if (!list.length) return;
    console.log(`\n${title}\n  people (taps)\n  likes      dislikes    net  plays  clip`);
    const column = (people, taps) => `${people} (${taps})`.padEnd(11);
    for (const row of list) {
      const notes = [];
      if (row.earlierLikeTaps || row.earlierDislikeTaps) {
        notes.push(`earlier recording taps: +${row.earlierLikeTaps} -${row.earlierDislikeTaps}`);
      }
      if (row.movedFrom.length) notes.push(`was ${row.movedFrom.join(', ')}`);
      console.log(`  ${column(row.likes, row.likeTaps)}${column(row.dislikes, row.dislikeTaps)} `
        + `${String(row.net).padStart(4)}  ${String(row.plays).padStart(5)}  ${row.clip}${notes.length ? `  [${notes.join(', ')}]` : ''}`);
    }
  };
  print('Clips on the card', report.clips);
  print('Missing (not on the card now, votes are kept)', report.missing);
}

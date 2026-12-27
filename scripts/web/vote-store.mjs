// Visitor votes: an append-only JSON lines file. It is never rewritten when clips
// change. All healing happens on read, by comparing it with the current manifest.
import fs from 'node:fs';
import path from 'node:path';

// SD path without extension, so the WAV and MP3 of one clip share a tally
export const clipKey = (sdPath) => sdPath.replace(/\.(wav|mp3)$/i, '');

export const VOTES = ['like', 'dislike'];

// One manifest per event
export function manifestFiles(folder) {
  if (!fs.existsSync(folder)) return [];
  return fs.readdirSync(folder).filter((name) => name.endsWith('.json')).sort().map((name) => path.join(folder, name));
}

// Clips of all events as key -> source hashes, usually one. Two events can hold
// different recordings under one name. Rereads when a manifest changes and keeps
// the last good state while one is missing or half written.
export function manifestReader(folder) {
  let signature = '';
  let clips = new Map();
  return () => {
    try {
      const files = manifestFiles(folder);
      const next = files.map((file) => {
        const stat = fs.statSync(file);
        return `${file}:${stat.mtimeMs}:${stat.size}:${stat.ino}`;
      }).join('|');
      if (files.length && next !== signature) {
        const all = new Map();
        for (const file of files) {
          for (const clip of JSON.parse(fs.readFileSync(file, 'utf8')).clips) {
            const key = clipKey(clip.path);
            all.set(key, [...new Set([...(all.get(key) ?? []), clip.sourceHash])]);
          }
        }
        clips = all;
        signature = next;
      }
    } catch {
      // Keep what we had
    }
    return clips;
  };
}

// One JSON object per line. A line that is blank or was cut off by a crash is left out.
export const parseLines = (text) => text.split('\n').flatMap((line) => {
  try {
    const entry = JSON.parse(line);
    return entry && typeof entry === 'object' ? [entry] : [];
  } catch {
    return [];
  }
});
export const readLines = (file) => (fs.existsSync(file) ? parseLines(fs.readFileSync(file, 'utf8')) : []);

export const readVotes = (file) => readLines(file).filter(({ visitor, clip, vote }) => visitor && clip && VOTES.includes(vote));

// The same, but only reads the file again after it changed
export function votesReader(file) {
  let signature = '';
  let votes = [];
  return () => {
    const stat = fs.existsSync(file) ? fs.statSync(file) : null;
    const next = stat ? `${stat.mtimeMs}:${stat.size}` : '';
    if (next !== signature) {
      votes = readVotes(file);
      signature = next;
    }
    return votes;
  };
}

export function appendLine(file, vote) {
  fs.mkdirSync(path.dirname(file), { recursive: true });
  let prefix = '';
  if (fs.existsSync(file) && fs.statSync(file).size > 0) {
    const handle = fs.openSync(file, 'r');
    const last = Buffer.alloc(1);
    fs.readSync(handle, last, 0, 1, fs.fstatSync(handle).size - 1);
    fs.closeSync(handle);
    if (last[0] !== 0x0a) prefix = '\n';  // Do not glue onto a cut off line
  }
  // Synchronous: requests cannot interleave their writes
  fs.appendFileSync(file, `${prefix}${JSON.stringify(vote)}\n`);
}

// Per clip: likes and dislikes are people (each visitor's latest choice),
// likeTaps and dislikeTaps every press. Presses on an earlier recording of the
// same path are counted apart, so they do not condemn the new one.
export function tally(votes, clips) {
  const lastHash = new Map();
  for (const vote of votes) lastHash.set(vote.clip, vote.hash);
  const keysByHash = new Map();
  for (const [key, hashes] of clips) {
    for (const hash of hashes) keysByHash.set(hash, [...(keysByHash.get(hash) ?? []), key]);
  }

  // Where a recorded clip is now. A move is followed only when it is certain.
  const resolve = (key) => {
    if (clips.has(key)) return key;
    const hash = lastHash.get(key);
    const matches = hash ? keysByHash.get(hash) ?? [] : [];
    return matches.length === 1 ? matches[0] : key;
  };

  const rows = new Map();
  const choices = new Map();  // row -> visitor -> latest choice
  for (const vote of votes) {
    const key = resolve(vote.clip);
    let row = rows.get(key);
    if (!row) {
      row = {
        clip: key, likes: 0, dislikes: 0, likeTaps: 0, dislikeTaps: 0, earlierLikeTaps: 0, earlierDislikeTaps: 0,
        movedFrom: [],
      };
      rows.set(key, row);
      choices.set(row, new Map());
    }
    if (key !== vote.clip && !row.movedFrom.includes(vote.clip)) row.movedFrom.push(vote.clip);
    const earlier = vote.hash && clips.has(key) && !clips.get(key).includes(vote.hash);
    const liked = vote.vote === 'like';
    if (earlier) {
      row[liked ? 'earlierLikeTaps' : 'earlierDislikeTaps']++;
    } else {
      row[liked ? 'likeTaps' : 'dislikeTaps']++;
      choices.get(row).set(vote.visitor, vote.vote);
    }
  }
  for (const [row, visitors] of choices) {
    for (const choice of visitors.values()) row[choice === 'like' ? 'likes' : 'dislikes']++;
    row.net = row.likes - row.dislikes;
  }

  const sorted = [...rows.values()]
    .sort((a, b) => a.net - b.net || b.dislikeTaps - a.dislikeTaps || a.clip.localeCompare(b.clip));
  return {
    clips: sorted.filter((row) => clips.has(row.clip)),
    missing: sorted.filter((row) => !clips.has(row.clip)),
  };
}

// All votes by source hash, whatever the path was: what tracks/ shows
export function byRecording(votes) {
  const found = {};
  const choices = new Map();  // hash -> visitor -> latest choice
  for (const { hash, visitor, vote } of votes) {
    if (!hash) continue;
    found[hash] ??= { likes: { people: 0, taps: 0 }, dislikes: { people: 0, taps: 0 } };
    found[hash][`${vote}s`].taps++;
    if (!choices.has(hash)) choices.set(hash, new Map());
    choices.get(hash).set(visitor, vote);
  }
  for (const [hash, visitors] of choices) for (const vote of visitors.values()) found[hash][`${vote}s`].people++;
  return found;
}

// What the page shows for one clip
export function rating(votes, clips, key) {
  const row = tally(votes, clips).clips.find((entry) => entry.clip === key);
  return {
    likes: { people: row?.likes ?? 0, taps: row?.likeTaps ?? 0 },
    dislikes: { people: row?.dislikes ?? 0, taps: row?.dislikeTaps ?? 0 },
  };
}

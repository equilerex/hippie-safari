// Total plays per clip, counted from the web version's telemetry. Nothing extra is stored.
import fs from 'node:fs';
import path from 'node:path';
import { clipKey } from './vote-store.mjs';

// Egg ids are the firmware's (EasterEggPattern). The names are also the folders on the card.
const EGG_FOLDERS = [null, 'SECRET_BUTTON', 'ASCENDING_SWEEP', 'SOS_MORSE', 'HAMMER_SINGLE', 'TEAM_EFFORT', 'FAST_CLICK_PAIR',
  'LONG_HOLD_SUSTAINED', 'MULTI_HOLD', 'ALL_BUTTONS_HELD', 'CHAOS_BURST', 'MULTI_CLICK', 'DESCENDING_SWEEP', 'SHRUG'];

// The clip a log line says was started, as the key votes use. null for other lines.
export function playedClip(line) {
  let entry;
  try {
    entry = JSON.parse(line);
  } catch {
    return null;
  }
  if (entry?.evt === 2 && entry.type && entry.var) return clipKey(`/audio/types/${entry.type}/${entry.var}`);
  if (entry?.evt === 11 && EGG_FOLDERS[entry.egg] && entry.var) {
    return clipKey(`/audio/easter-egg/${EGG_FOLDERS[entry.egg]}/${entry.var}`);
  }
  return null;
}

// Reads the saved days once, then add() keeps the totals current
export function playCounter(telemetryDir) {
  const totals = new Map();
  const add = (lines) => {
    for (const line of lines) {
      const key = playedClip(line);
      if (key) totals.set(key, (totals.get(key) ?? 0) + 1);
    }
  };
  if (telemetryDir && fs.existsSync(telemetryDir)) {
    for (const file of fs.readdirSync(telemetryDir, { recursive: true }).filter((name) => name.endsWith('.json'))) {
      add(fs.readFileSync(path.join(telemetryDir, file), 'utf8').split('\n'));
    }
  }
  return { add, of: (key) => totals.get(key) ?? 0 };
}

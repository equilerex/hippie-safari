// Log files of the box: one JSON object per line (docs/telemetry.md)
export const EVENT_NAMES = {
  2: 'Clip started', 3: 'Clip ended', 4: 'Folder changed', 5: 'Card error', 6: 'Card works again', 7: 'Config error',
  8: 'Standby', 9: 'Standby over', 11: 'Easter egg', 12: 'Easter egg ended', 13: 'Pressed', 14: 'Normal clips used',
  15: 'Box started', 16: 'Hourly check', 19: 'Speed changed', 20: 'Volume changed',
};

// The files the box writes, not the ones of the dashboard
export function isLogFile(name) {
  return /^(\d{4}-\d\d-\d\d|unsynced)\.json$/.test(name);
}

export function readLog(text) {
  return text.split('\n').filter((line) => line.trim()).map((line) => {
    let event = {};
    try { event = JSON.parse(line); } catch { /* Shown as it is, so it can be removed */ }
    return { line, event };
  });
}

export function writeLog(rows) {
  return rows.map((row) => `${row.line}\n`).join('');
}

export const timeOf = (event) => (event.ts ? new Date(event.ts * 1000).toISOString().slice(11, 19) : '');

// from and to as HH:MM, to includes its minute. Empty means no limit.
export function matches(row, { type, from, to }) {
  const time = timeOf(row.event).slice(0, 5);
  if (type && String(row.event.evt) !== type) return false;
  if ((from || to) && !time) return false;
  return (!from || time >= from) && (!to || time <= to);
}

export function describeEvent(row) {
  const { evt, btn, var: clip, type, mode, end, reason, msg, egg, speed, volume, from, by, set } = row.event;
  if (!evt) return row.line;
  const button = btn === 255 ? 'secret button' : btn === undefined ? '' : `button ${btn + 1}`;
  const details = [button, clip ?? type, clip ? '' : mode, end, reason, msg, evt === 12 || evt === 11 ? `egg ${egg}` : '', 
    evt === 19 || evt === 20 ? `${from === undefined ? '' : `${from} to `}${speed ?? volume} %` : '', by === 'button' ? 'at the box' : '',
    set ? 'held to change volume or speed' : ''];
  return [EVENT_NAMES[evt] ?? `Event ${evt}`, ...details.filter(Boolean)].join(', ');
}

const VISIT_GAP_S = 90;  // The dashboard starts a new session after the same time
const ENDS = [3, 12];
const BY_PEOPLE = [2, 3, 4, 11, 12, 13, 14, 19, 20];  // The rest is the box itself: starts, hourly checks, errors

// What people did, cut where nobody pressed for a while. The end of a long clip stays with its start,
// so removing a visit leaves no half clip behind.
export function groupVisits(rows) {
  const visits = [];
  let last = null;
  for (const row of rows) {
    const { evt, ts = 0 } = row.event;
    if (!BY_PEOPLE.includes(evt)) continue;
    const isEnd = ENDS.includes(evt);
    if (last === null || (!isEnd && (ts - last > VISIT_GAP_S || ts < last))) visits.push([]);
    visits.at(-1).push(row);
    if (!isEnd || last === null) last = ts;
  }
  return visits.map((visit) => {
    const count = (type) => visit.filter((row) => row.event.evt === type).length;
    return { rows: visit, from: timeOf(visit[0].event).slice(0, 5), to: timeOf(visit.at(-1).event).slice(0, 5), presses: count(13), clips: count(2), eggs: count(11) };
  });
}

export function countText(rows) {
  const of = (type, one, many) => {
    const count = rows.filter((row) => row.event.evt === type).length;
    return count ? `${count} ${count === 1 ? one : many}` : '';
  };
  return [of(13, 'press', 'presses'), of(2, 'clip', 'clips'), of(11, 'easter egg', 'easter eggs')].filter(Boolean).join(', ') || `${rows.length} other lines`;
}

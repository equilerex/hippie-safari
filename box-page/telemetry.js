// Log files of the box: one JSON object per line (docs/telemetry.md)
export const EVENT_NAMES = {
  2: 'Clip started', 3: 'Clip ended', 4: 'Folder changed', 5: 'Card error', 6: 'Card works again', 7: 'Config error',
  8: 'Standby', 9: 'Standby over', 11: 'Easter egg', 12: 'Easter egg ended', 13: 'Button', 14: 'Normal clips used',
  15: 'Box started', 16: 'Hourly check', 19: 'Speed changed',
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
  const { evt, btn, var: clip, type, mode, end, reason, msg, egg, speed } = row.event;
  if (!evt) return row.line;
  const button = btn === 255 ? 'secret button' : btn === undefined ? '' : `button ${btn + 1}`;
  const details = [button, clip ?? type, clip ? '' : mode, end, reason, msg, evt === 12 || evt === 11 ? `egg ${egg}` : '', evt === 19 ? `${speed} %` : ''];
  return [EVENT_NAMES[evt] ?? `Event ${evt}`, ...details.filter(Boolean)].join(', ');
}

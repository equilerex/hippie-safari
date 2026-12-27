// Telemetry for the dashboard: ids in the rows, names once in a map. Only what the dashboard
// reads, the saved log keeps everything. unpackEvents() in sd-card-sample/logs/index.html reads it.
// jookoi-pages-data has a copy in pb_hooks/lib/telemetry-pack.js. Keep them the same.
//
// { start, names: [text], clips: [[btn, type, file, mode, ms, speed]], rows }   type and mode are ids in
// names, speed is left out when it is 100
// Rows, oldest first. Every one starts with evt, seconds since the row before, session number:
//   [2, s, session, clip]   [11, s, session, egg, at]   [13, s, session, btn]
//   [19, s, session, speed]
//   [3, s, session, played, end]   end of the last started clip of that session
//   [3, s, session, played, end, clip]   a clip that could not start
export function packTelemetry(lines) {
  const list = () => {
    const ids = new Map();
    const id = (value) => {
      const key = JSON.stringify(value);
      if (!ids.has(key)) ids.set(key, ids.size);
      return ids.get(key);
    };
    return { id, values: () => Array.from(ids.keys()).map((key) => JSON.parse(key)) };
  };
  const names = list();
  const clips = list();
  const sessions = list();
  const clipId = (line) => clips.id([line.btn, names.id(line.type ?? ''), line.var, names.id(line.mode ?? ''), line.len ?? 0, ...(line.speed ? [line.speed] : [])]);
  const rows = [];
  let start = 0;
  let last = 0;
  for (const line of lines) {
    let row = null;
    if (line.evt === 2) row = [clipId(line)];
    else if (line.evt === 3) row = [line.played ?? 0, names.id(line.end ?? ''), ...(line.end === 'error' && line.var ? [clipId(line)] : [])];
    else if (line.evt === 11) row = [line.egg, names.id(line.at ?? '')];
    else if (line.evt === 13 && !line.lock) row = [line.btn];
    else if (line.evt === 19) row = [line.speed];
    if (!row) continue;
    if (!rows.length) start = last = line.ts;
    rows.push([line.evt, line.ts - last, sessions.id(line.sid), ...row]);
    last = line.ts;
  }
  return { start, names: names.values(), clips: clips.values(), rows };
}

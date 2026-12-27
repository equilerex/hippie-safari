// Writes a sample log with the current event format, for checking the dashboard.
// Seeded: the same seed gives the same file. Covers every event type, one power
// loss gap and one SD error.
//
//   node scripts/generate-sample-log.js [outFile] [seed]
const fs = require('fs');
const path = require('path');

const outFile = process.argv[2] || path.join(__dirname, '..', 'docs', 'samples', '2026-12-14.json');
let seed = Number(process.argv[3] || 1);

function random() {
  seed = (seed * 48271) % 2147483647;
  return seed / 2147483647;
}
const below = n => Math.floor(random() * n);

const TYPES = [
  { folder: '01_birds', clips: ['owl', 'crow', 'lark'] },
  { folder: '02_plain-clothes', clips: ['kartographer', 'rookie'] },
  { folder: '03_groups', clips: ['bureaucracy', 'aftermath', 'rookie', 'herd'] }
];
const END = { done: 'done', click: 'click', egg: 'egg', error: 'error' };

const lines = [];
let clockMs = Date.parse('2026-12-14T10:00:00Z');
let bootMs = clockMs;
let pressesSinceHeartbeat = 0;
let nextHeartbeatMs = clockMs + 3600000;
let fails = 0;
let mode = 'default';
const nextClip = TYPES.map(() => 0);
let volume = 70;
let playing = null;  // { btn, clip, startMs, len } or { egg, startMs, len }

function emit(evt, fields = {}, atMs = clockMs) {
  lines.push(JSON.stringify({ ts: Math.floor(atMs / 1000), up: atMs - bootMs, evt, ...fields }));
}

function endPlaying(end, atMs = clockMs) {
  if (!playing) return;
  const played = Math.min(playing.len, Math.round(atMs - playing.startMs));
  if (playing.egg) emit(12, { egg: playing.egg, played, end }, atMs);
  else emit(3, { played, end }, atMs);
  playing = null;
}

// Advance the clock: clips finish and heartbeats fire on the way
function wait(ms) {
  const until = clockMs + Math.round(ms);
  if (playing && playing.startMs + playing.len <= until) endPlaying(END.done, playing.startMs + playing.len);
  while (nextHeartbeatMs <= until) {
    emit(16, { uptime: Math.floor((nextHeartbeatMs - bootMs) / 1000), q: below(30), fails, dropped: 0, presses: pressesSinceHeartbeat }, nextHeartbeatMs);
    pressesSinceHeartbeat = 0;
    nextHeartbeatMs += 3600000;
  }
  clockMs = until;
}

function boot(reason) {
  bootMs = clockMs;
  nextHeartbeatMs = clockMs + 3600000;
  pressesSinceHeartbeat = 0;
  fails = 0;
  playing = null;
  emit(15, { reason, volume, speed: 100 });
}

function release(btn, hold, lock) {
  emit(13, lock ? { btn, hold, lock: true } : { btn, hold });
  if (!lock) pressesSinceHeartbeat++;
}

function click(btn) {
  release(btn, 60 + below(200));
  endPlaying(END.click);
  const clip = nextClip[btn];
  nextClip[btn] = (clip + 1) % TYPES[btn].clips.length;
  playing = { btn, clip, startMs: clockMs, len: 4000 + 1000 * ((btn + clip) % 5) };
  emit(2, { btn, type: TYPES[btn].folder, var: 'default/' + TYPES[btn].clips[clip] + '.wav', mode, len: playing.len });
}

function egg(id, at) {
  endPlaying(END.egg);
  emit(11, { egg: id, var: 'egg.wav', at });
  playing = { egg: id, startMs: clockMs, len: 6000 };
  // People keep tapping into the lockout
  for (let i = below(4); i > 0; i--) {
    wait(300);
    release(below(3), 80, true);
  }
}

// One visitor. style: 0 systematic, 1 shuffle, 2 listener, 3 egg hunter
function visit(style) {
  if (style === 0) {
    TYPES.forEach((type, btn) => type.clips.forEach(() => { click(btn); wait(random() < 0.6 ? 9000 : 500 + below(4000)); }));
  } else if (style === 1) {
    for (let i = 8 + below(10); i > 0; i--) { click(below(3)); wait(300 + below(random() < 0.2 ? 9000 : 4000)); }
  } else if (style === 2) {
    for (let i = 2 + below(3); i > 0; i--) { click(below(3)); wait(10000 + below(8000)); }
  } else {
    const id = 1 + below(12);
    const at = id === 1 ? 'press' : [6, 11].includes(id) ? 'settle' : [7, 8, 9].includes(id) ? 'hold' : 'release';
    for (let i = 2 + below(4); i > 0; i--) { click(below(3)); wait(200); }
    egg(id, at);
    wait(8000);
  }
}

// The secret button held, volume down with the first button: one line at the end
function turnDown(steps) {
  egg(1, 'press');
  wait(3000 + steps * 400);
  emit(20, { volume: volume - 5 * steps, from: volume, steps, by: 'button' });
  volume -= 5 * steps;
  emit(13, { btn: 255, hold: 3000 + steps * 400, set: true });
}

function crowd(hours) {
  const until = clockMs + hours * 3600000;
  while (clockMs < until) {
    visit(below(4));
    wait(100000 + below(500000));
  }
}

boot('poweron');
crowd(3);
turnDown(3);
mode = 'festival';
emit(4, { type: '03_groups', mode });
emit(14, { type: '01_birds', mode });
emit(7, { type: '02_plain-clothes', msg: 'config.json parse error' });
crowd(2);

// SD error, standby, recovery
fails = 2;
endPlaying(END.error);
emit(5, { msg: 'Failed to write to log file' });
emit(8);
wait(95000);
emit(6);
emit(9);
crowd(1);

// Power pulled: nothing is written for three hours
playing = null;
clockMs += 3 * 3600000;
boot('brownout');
mode = 'default';
crowd(2);
wait(3600000);

fs.writeFileSync(outFile, lines.join('\n') + '\n');
console.log(`${lines.length} events -> ${outFile}`);

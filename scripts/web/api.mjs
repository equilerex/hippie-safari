// Votes and telemetry over HTTP, for the local web version. The public server has to
// offer the same two routes (docs/web-api.md). Saved as plain append-only files: votes.jsonl, and
// telemetry/<event>/<day>.json in the log format of the box. No addresses are kept.
import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import { playCounter } from './plays.mjs';
import { packTelemetry } from './telemetry-pack.mjs';
import { appendVote, byRecording, manifestFiles, manifestReader, rating, votesReader, VOTES } from './vote-store.mjs';

const ID = /^[0-9a-f]{32}$/;
const SESSION = /^[0-9a-f]{8}$/;  // Only keeps visits at the same time apart
const MAX_VOTE_BODY = 2048;
const MAX_NOTE_BODY = 8192;
const MAX_LOG_BODY = 64 * 1024;
const MAX_LINES = 100;
const MAX_VOTES_FILE = 10e6;
const MAX_TELEMETRY = 200e6;     // Per event
const MAX_DASHBOARD = 8e6;       // Newest days sent to the dashboard
const WRITES_PER_MINUTE = 120;   // Per address

export const reply = (res, status, body) => {
  res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
  res.end(JSON.stringify(body));
};

function readBody(req, res, limit, use) {
  let body = '';
  let tooLarge = false;
  req.setEncoding('utf8');
  req.on('data', (chunk) => {
    if (tooLarge) return;
    body += chunk;
    if (body.length > limit) {
      tooLarge = true;
      reply(res, 413, { error: 'body too large' });
    }
  });
  req.on('end', () => {
    if (tooLarge) return undefined;
    let request;
    try {
      request = JSON.parse(body);
    } catch {
      return reply(res, 400, { error: 'bad JSON' });
    }
    try {
      return use(request ?? {});
    } catch (error) {
      console.error(`Not saved: ${error.message}`);
      return reply(res, 500, { error: 'not saved' });
    }
  });
}

// Events a visitor causes, and the fields docs/telemetry.md lists for them
const LOG_FIELDS = {
  2: ['btn', 'type', 'var', 'mode', 'len', 'speed'],
  3: ['btn', 'var', 'played', 'end'],
  4: ['type', 'mode'],
  11: ['egg', 'var', 'at'],
  12: ['egg', 'played', 'end'],
  13: ['btn', 'hold', 'lock'],
  14: ['type', 'mode'],
  19: ['speed'],
};

// Anyone can post here: rebuild each line from known fields instead of storing it
export function cleanLine(line, { up, session, nowMs }) {
  let entry;
  try {
    entry = JSON.parse(line);
  } catch {
    return null;
  }
  const fields = Object.hasOwn(LOG_FIELDS, entry?.evt) ? LOG_FIELDS[entry.evt] : null;
  if (!fields || !Number.isFinite(entry.up)) return null;
  // The box's clock can be moved, so ts is the real time. ago: it waited in a queue
  const ago = Math.min(Math.max(up - entry.up, 0), 3600e3);
  const clean = { ts: Math.floor((nowMs - ago) / 1000), up: Math.floor(entry.up), evt: Number(entry.evt), sid: session };
  for (const field of fields) {
    const value = entry[field];
    if (Number.isFinite(value) || typeof value === 'boolean') clean[field] = value;
    else if (typeof value === 'string') clean[field] = value.replace(/[<>&"\u0000-\u001f]/g, '').slice(0, 160);
  }
  if (Number.isFinite(entry.ts) && Math.abs(entry.ts - clean.ts) > 86400) clean.boxTs = entry.ts;
  return JSON.stringify(clean);
}

export function createApi({ generated, votesFile, telemetryDir, notesPassword }) {
  const clips = manifestReader(generated);
  const votes = votesReader(votesFile);
  const plays = playCounter(telemetryDir);
  const summary = (current, clip) => ({ ...rating(votes(), current, clip), plays: plays.of(clip) });
  clips();
  const eventIds = () => manifestFiles(generated).map((file) => path.basename(file, '.json'));

  let writes = new Map();
  setInterval(() => { writes = new Map(); }, 60e3).unref();
  const tooMany = (req) => {
    const address = req.socket.remoteAddress;
    writes.set(address, (writes.get(address) ?? 0) + 1);
    return writes.get(address) > WRITES_PER_MINUTE;
  };

  function takeVote(req, res) {
    if (!/^application\/json\s*(;|$)/i.test(req.headers['content-type'] ?? '')) return reply(res, 415, { error: 'JSON only' });
    return readBody(req, res, MAX_VOTE_BODY, ({ clip, vote, visitor, hash }) => {
      if (!VOTES.includes(vote)) return reply(res, 400, { error: 'unknown vote' });
      if (typeof visitor !== 'string' || !ID.test(visitor)) return reply(res, 400, { error: 'bad visitor id' });
      const current = clips();
      if (typeof clip !== 'string' || !current.has(clip)) return reply(res, 404, { error: 'unknown clip' });
      if (fs.existsSync(votesFile) && fs.statSync(votesFile).size > MAX_VOTES_FILE) throw new Error('votes file is full');
      // The page names the recording it played. Only one we know is stored.
      const hashes = current.get(clip);
      const played = hashes.includes(hash) ? hash : hashes[0];
      appendVote(votesFile, { time: new Date().toISOString(), visitor, clip, vote, hash: played });
      return reply(res, 200, summary(current, clip));
    });
  }

  // Notes of tracks/, by sourceHash. Everybody reads, writing needs the password
  const notesFile = path.join(path.dirname(votesFile), 'notes.jsonl');
  function notes(req, res) {
    const given = req.headers['x-notes-password'];
    if ((given || req.method === 'POST') && (!notesPassword || given !== notesPassword)) return reply(res, 401, { error: 'wrong password' });
    if (req.method === 'POST') {
      return readBody(req, res, MAX_NOTE_BODY, ({ hash, clip, text }) => {
        if (typeof hash !== 'string' || typeof clip !== 'string' || typeof text !== 'string' || text.length > 1500) return reply(res, 400, { error: 'bad note' });
        appendVote(notesFile, { hash, clip, text: text.trim(), changed: new Date().toISOString() });
        return reply(res, 200, { saved: 1 });
      });
    }
    const latest = new Map();
    const lines = fs.existsSync(notesFile) ? fs.readFileSync(notesFile, 'utf8').split('\n').filter(Boolean) : [];
    for (const { hash, ...note } of lines.map((line) => JSON.parse(line))) latest.set(hash, note);
    return reply(res, 200, { notes: Object.fromEntries([...latest].filter(([, { text }]) => text)) });
  }

  const days = (event) => {
    const folder = path.join(telemetryDir, event);
    if (!fs.existsSync(folder)) return [];
    return fs.readdirSync(folder).filter((name) => /^[\d-]+\.json$/.test(name)).sort()
      .map((name) => ({ file: path.join(folder, name), size: fs.statSync(path.join(folder, name)).size }));
  };

  function takeTelemetry(req, res) {
    return readBody(req, res, MAX_LOG_BODY, ({ event, session, up, lines }) => {
      if (!eventIds().includes(event)) return reply(res, 404, { error: 'unknown event' });
      if (typeof session !== 'string' || !SESSION.test(session) || !Number.isFinite(up) || !Array.isArray(lines)
        || lines.length > MAX_LINES) return reply(res, 400, { error: 'bad request' });
      const nowMs = Date.now();
      const clean = lines.map((line) => cleanLine(line, { up, session, nowMs })).filter(Boolean);
      if (clean.length) {
        if (days(event).reduce((sum, day) => sum + day.size, 0) > MAX_TELEMETRY) throw new Error('telemetry is full');
        const folder = path.join(telemetryDir, event);
        fs.mkdirSync(folder, { recursive: true });
        fs.appendFileSync(path.join(folder, `${new Date(nowMs).toISOString().slice(0, 10)}.json`), `${clean.join('\n')}\n`);
        plays.add(clean);
      }
      return reply(res, 200, { saved: clean.length });
    });
  }

  function sendTelemetry(req, res, event) {
    if (!eventIds().includes(event)) return reply(res, 404, { error: 'unknown event' });
    const chosen = [];
    let size = 0;
    for (const day of days(event).reverse()) {
      size += day.size;
      if (chosen.length && size > MAX_DASHBOARD) break;
      chosen.unshift(day.file);
    }
    const body = JSON.stringify(packTelemetry(chosen.flatMap((file) => fs.readFileSync(file, 'utf8').split('\n')).flatMap((line) => {
      try { return line ? [JSON.parse(line)] : []; } catch { return []; }
    })));
    const zipped = /\bgzip\b/.test(req.headers['accept-encoding'] ?? '');
    res.writeHead(200, {
      'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store',
      Vary: 'Accept-Encoding', ...(zipped && { 'Content-Encoding': 'gzip' }),
    });
    return res.end(zipped ? zlib.gzipSync(body) : body);
  }

  return (req, res, route) => {
    const { origin, host } = req.headers;
    const known = origin === `http://${host}` || origin === `https://${host}`;
    if (route === 'status') return reply(res, 200, { ok: true });
    if (route === 'recordings') return reply(res, 200, { recordings: byRecording(votes()) });
    if (!['votes', 'telemetry', 'notes'].includes(route)) return reply(res, 404, { error: 'not found' });
    if (req.method === 'POST') {
      if (!known) return reply(res, 403, { error: 'same origin only' });
      if (tooMany(req)) return reply(res, 429, { error: 'too many requests' });
      return { votes: takeVote, telemetry: takeTelemetry, notes }[route](req, res);
    }
    if (req.method !== 'GET') return reply(res, 405, { error: 'GET or POST' });
    const query = new URLSearchParams(req.url.split('?')[1] ?? '');
    if (route === 'notes') return notes(req, res);
    if (route === 'telemetry') return sendTelemetry(req, res, query.get('event'));
    const current = clips();
    if (!current.has(query.get('clip'))) return reply(res, 404, { error: 'unknown clip' });
    return reply(res, 200, summary(current, query.get('clip')));
  };
}

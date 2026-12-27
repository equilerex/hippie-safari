// The files page on this computer, with a stand-in for the box: the routes of src/FileRoutes.cpp on
// a folder. For working on box-page/ without flashing.
//   npm run box                 a small made-up card in the temp folder
//   npm run box -- <folder>     a copy of a card. Files in it are really changed.
import crypto from 'node:crypto';
import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { bundlePage } from './bundle-page.mjs';
import { writeWav } from '../../box-page/sound.js';

export const PASSWORD = 'hippie-safari';
const PIECE_BYTES = 65536;
const KEPT = ['/', '/audio', '/audio/types', '/audio/easter-egg', '/logs', '/trash', '/upload.part', '/card-changes.txt', '/clip-list.txt',
  '/logs/index.html', '/logs/highcharts.js', '/logs/heatmap.js', '/logs/camp.webp', '/logs/keymap.json'];

export function makeCard(root) {
  const put = (name, content) => {
    fs.mkdirSync(path.dirname(path.join(root, name)), { recursive: true });
    fs.writeFileSync(path.join(root, name), content);
  };
  const beep = (pitch) => Buffer.from(writeWav(Float32Array.from({ length: 22050 }, (_, i) => Math.sin(i * pitch / 3509) * 0.3)));
  put('audio/types/01_intro/default/01 hello.wav', beep(440));
  put('audio/types/01_intro/default/02 welcome.wav', beep(550));
  put('audio/types/02_peacocks/default/01 feathers.wav', beep(660));
  put('audio/types/02_peacocks/evening/01 night bird.wav', beep(330));
  put('audio/types/02_peacocks/evening/config.json', JSON.stringify({ prepend: true, priority: 1, startTime: '23:00', endTime: '05:59' }, null, 2));
  put('audio/easter-egg/SECRET_BUTTON/found it.wav', beep(880));
  put('logs/index.html', '<h1>Dashboard</h1>');
  put('logs/keymap.json', '{}');
  const start = 1798372800;  // 2026-12-27 12:00
  // Six visits, 20 minutes apart
  const lines = [{ ts: start, up: 0, evt: 15, reason: 'poweron' }];
  for (let visit = 0; visit < 6; visit++) {
    for (let press = 0; press < 4; press++) {
      const ts = start + 60 + visit * 1200 + press * 20;
      const at = (seconds, event) => lines.push({ ts: ts + seconds, up: (ts + seconds - start) * 1000, ...event });
      at(0, { evt: 13, btn: press % 2, hold: 80 });
      at(0, { evt: 2, btn: press % 2, type: '01_intro', var: 'default/01 hello.wav', mode: 'default', len: 1000 });
      at(1, { evt: 3, played: 1000, end: 'done' });
    }
  }
  put('logs/2026-12-27.json', lines.map((line) => `${JSON.stringify(line)}\n`).join(''));
  put('splashes.txt', '# Wildlife\nDo not feed the hippies\nCurrently in season: glitter\n\n# Wholesome\nSomeone saved you a seat\n');
  put('safari-conf.json', '{ "volumePercent": 60 }\n');
}

// lose: a test can cut the connection of a request, before or after the work is done
export function startBox({ root, port = 0, lose = () => '' }) {
  let session = '';
  let changed = false;
  let failedAt = 0;
  const local = (cardPath) => path.join(root, cardPath);
  const exists = (cardPath) => fs.existsSync(local(cardPath));
  const sizeOf = (cardPath) => (exists(cardPath) && fs.statSync(local(cardPath)).isFile() ? fs.statSync(local(cardPath)).size : 0);
  const isSafe = (cardPath) => cardPath === '/' || (/^(\/[^/\\:*?"<>|\0-\x1f]+)+$/.test(cardPath ?? '') && !/\/\.\.?(\/|$)/.test(cardPath));
  const isKept = (cardPath) => KEPT.includes(cardPath.toLowerCase());
  const boxClock = () => Math.floor(Date.now() / 1000) - new Date().getTimezoneOffset() * 60;
  const fail = (status, error) => Object.assign(new Error(error), { status });
  const note = (...words) => fs.appendFileSync(local('/card-changes.txt'), `2026-12-27 12:00:00\t${words.join('\t')}\n`);
  const change = (cardPath) => { if (cardPath.startsWith('/audio/') || cardPath === '/safari-conf.json') changed = true; };
  const trash = (cardPath) => {
    fs.mkdirSync(local('/trash'), { recursive: true });
    let number = boxClock();
    while (exists(`/trash/${number}~${path.posix.basename(cardPath)}`)) number++;
    const target = `/trash/${number}~${path.posix.basename(cardPath)}`;
    note('trash', cardPath, target);
    fs.renameSync(local(cardPath), local(target));
  };

  const routes = {
    'GET state': () => ({ ts: boxClock(), changed, uploadSize: sizeOf('/upload.part') }),
    'GET space': () => ({ total: 60e9, used: 2e9 }),
    'GET list': ({ path: folder }) => {
      if (!isSafe(folder) || !exists(folder)) throw fail(404, 'No such folder');
      return fs.readdirSync(local(folder), { withFileTypes: true }).map((entry) => ({ name: entry.name, folder: entry.isDirectory() }));
    },
    'GET info': ({ path: file }) => {
      if (!isSafe(file) || !exists(file)) throw fail(404, 'No such file');
      return { size: sizeOf(file) };
    },
    'POST commit': ({ path: file, size, replace, expected }) => {
      if (!isSafe(file) || file.startsWith('/trash/')) throw fail(400, 'This name does not work on the card');
      if (!exists('/upload.part') || sizeOf('/upload.part') !== Number(size)) throw fail(409, 'The upload is not complete');
      if (file.startsWith('/audio/') && file.endsWith('/config.json')) {
        const config = JSON.parse(fs.readFileSync(local('/upload.part'), 'utf8'));
        if (!config.timeWindows?.length && !config.startTime) throw fail(422, 'The box cannot read these times');
      }
      if (file === '/splashes.txt' && Number(size) > 24000) throw fail(422, 'The list of texts can be 24 KB at most');
      if (expected !== undefined && sizeOf(file) !== Number(expected)) throw fail(409, 'The file changed since you opened it');
      if (exists(file) && replace !== '1') throw fail(409, 'There is a file with this name');
      change(file);
      if (file.startsWith('/logs/')) fs.rmSync(local(`${file}.gz`), { force: true });
      const replaced = exists(file);
      if (replaced) trash(file);
      note(replaced ? 'replace' : 'add', '', file);
      fs.renameSync(local('/upload.part'), local(file));
    },
    'POST move': ({ from, to }) => {
      if (!isSafe(from) || !isSafe(to) || isKept(from) || isKept(to) || to.startsWith(`${from}/`)) throw fail(400, 'This cannot be moved there');
      if (exists(to) && from.toLowerCase() !== to.toLowerCase()) throw fail(409, 'The name is taken');
      change(from);
      change(to);
      note('move', from, to);
      fs.renameSync(local(from), local(to));
    },
    'POST mkdir': ({ path: folder }) => {
      if (!isSafe(folder)) throw fail(400, 'This name does not work on the card');
      if (exists(folder)) throw fail(409, 'The name is taken');
      change(folder);
      note('folder', '', folder);
      fs.mkdirSync(local(folder));
    },
    'POST delete': ({ path: file }) => {
      if (!isSafe(file) || isKept(file) || file.startsWith('/trash/')) throw fail(400, 'The box needs this');
      change(file);
      trash(file);
    },
    'POST purge': ({ path: file }) => {
      if (!isSafe(file) || !file.startsWith('/trash/')) throw fail(400, 'Only the trash can be emptied');
      if (fs.statSync(local(file)).isDirectory()) fs.rmdirSync(local(file));
      else fs.unlinkSync(local(file));
    },
    'POST pause': () => {},
    'POST apply': () => {
      changed = false;
      session = '';
    },
  };

  const server = http.createServer(async (request, response) => {
    const url = new URL(request.url, 'http://box');
    const chunks = [];
    for await (const chunk of request) chunks.push(chunk);
    const body = Buffer.concat(chunks);
    const answer = (status, json, headers = {}) => response.writeHead(status, { 'Content-Type': 'application/json', ...headers }).end(JSON.stringify(json));
    const cut = lose(`${request.method} ${url.pathname}`);
    if (cut === 'before') return request.socket.destroy();
    try {
      if (url.pathname === '/files' || url.pathname === '/') return response.writeHead(200, { 'Content-Type': 'text/html' }).end(bundlePage());
      if (url.pathname === '/health') return answer(200, {});
      const route = url.pathname.replace('/files/', '');
      const values = request.method === 'POST' ? new URLSearchParams(body.toString()) : url.searchParams;
      if (route === 'login') {
        if (Date.now() - failedAt < 2000) throw fail(429, 'Wait two seconds and try again');
        if (values.get('password') !== PASSWORD) {
          failedAt = Date.now();
          throw fail(401, 'Wrong password');
        }
        session = crypto.randomBytes(16).toString('hex');
        return answer(200, { ok: true }, { 'Set-Cookie': `hippie_files=${session}; Path=/files; HttpOnly; SameSite=Strict` });
      }
      if (!session || !request.headers.cookie?.includes(`hippie_files=${session}`)) throw fail(401, 'Log in first');
      if (route === 'piece') {
        const offset = Number(request.headers['x-offset']);
        if (body.length > PIECE_BYTES) throw fail(413, 'Send at most 64 KB at a time');
        if (offset !== 0 && offset !== sizeOf('/upload.part')) throw fail(409, 'Another part comes next');
        fs[offset ? 'appendFileSync' : 'writeFileSync'](local('/upload.part'), body);
        if (cut === 'write') {
          fs.rmSync(local('/upload.part'));
          throw fail(500, 'The card did not take the file. Try again');
        }
        if (cut === 'after') return request.socket.destroy();
        return answer(200, { size: sizeOf('/upload.part') });
      }
      if (route === 'get') {
        const file = values.get('path');
        if (!isSafe(file) || !exists(file)) throw fail(404, 'No such file');
        const from = Number(values.get('from'));
        const content = fs.readFileSync(local(file));
        return response.writeHead(200, { 'Content-Type': 'application/octet-stream', 'X-Size': content.length }).end(content.subarray(from, from + PIECE_BYTES));
      }
      const handler = routes[`${request.method} ${route}`];
      if (!handler) throw fail(404, 'Not found');
      return answer(200, handler(Object.fromEntries(values)) ?? { ok: true });
    } catch (error) {
      return answer(error.status ?? 500, { error: error.message });
    }
  });
  return new Promise((resolve) => server.listen(port, '127.0.0.1', () => resolve({ server, url: `http://127.0.0.1:${server.address().port}` })));
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  let root = process.argv[2];
  if (!root) {
    root = path.join(os.tmpdir(), 'hippie-safari-card');
    if (!fs.existsSync(root)) makeCard(root);
  }
  const { url } = await startBox({ root: path.resolve(root), port: 8090 });
  console.log(`${url}/files  password: ${PASSWORD}  card: ${root}`);
}

// npm run web [port]. Serves web/ on the LAN and saves votes and telemetry.
import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import { pipeline } from 'node:stream';
import { fileURLToPath } from 'node:url';
import { filesPassword } from '../files-password.mjs';
import { createApi, reply } from './api.mjs';
import { repoRoot } from './sdk.mjs';

const TYPES = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.mjs': 'text/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.wasm': 'application/wasm',
  '.webp': 'image/webp',
  '.mp3': 'audio/mpeg',
  '.wav': 'audio/wav',
};
// bytes=a-b, a- or -n. null: not satisfiable
function parseRange(header, size) {
  const match = /^bytes=(\d*)-(\d*)$/.exec(header);
  if (!match || (!match[1] && !match[2])) return undefined;  // Ignore, send it all
  const start = match[1] ? Number(match[1]) : Math.max(0, size - Number(match[2]));
  const end = match[1] && match[2] ? Math.min(Number(match[2]), size - 1) : size - 1;
  return start <= end && start < size ? { start, end } : null;
}

// base: path the site sits under, to test the GitHub Pages layout
export function createServer({ webRoot, votesFile, telemetryDir, dashboardRoot, notesPassword, base = '/' }) {
  const root = path.resolve(webRoot);
  const api = votesFile && createApi({ generated: path.join(root, 'generated'), votesFile, telemetryDir, notesPassword });
  return http.createServer((req, res) => {
    let target;
    try {
      // Not new URL(): it would silently resolve ".." before we can refuse it
      target = decodeURIComponent(req.url.split('?')[0]);
    } catch {
      return reply(res, 400, { error: 'malformed URL' });
    }
    if (api && target.startsWith(`${base}api/`)) return api(req, res, target.slice(base.length + 4));
    if (req.method !== 'GET' && req.method !== 'HEAD') return reply(res, 405, { error: 'GET only' });
    if (!target.startsWith(base)) return reply(res, 404, { error: 'not found' });

    const parts = target.slice(base.length).split(/[/\\]/);
    if (target.includes('\0') || parts.includes('..')) return reply(res, 403, { error: 'forbidden' });
    // The dashboard has one source: the page the box itself serves
    const isDashboard = dashboardRoot && parts[0] === 'telemetry';
    const folder = isDashboard ? path.resolve(dashboardRoot) : root;
    let file = path.join(folder, ...(isDashboard ? parts.slice(1) : parts));
    if (file !== folder && !file.startsWith(folder + path.sep)) return reply(res, 403, { error: 'forbidden' });

    let stat;
    try {
      stat = fs.statSync(file);
      if (stat.isDirectory()) {
        file = path.join(file, 'index.html');
        stat = fs.statSync(file);
      }
    } catch {
      return reply(res, 404, { error: 'not found' });
    }

    const headers = {
      'Content-Type': TYPES[path.extname(file).toLowerCase()] ?? 'application/octet-stream',
      'Accept-Ranges': 'bytes',
      'Cache-Control': 'no-store',
    };
    const range = req.headers.range ? parseRange(req.headers.range, stat.size) : undefined;
    if (range === null) {
      res.writeHead(416, { 'Content-Range': `bytes */${stat.size}` });
      return res.end();
    }
    if (range) headers['Content-Range'] = `bytes ${range.start}-${range.end}/${stat.size}`;
    headers['Content-Length'] = range ? range.end - range.start + 1 : stat.size;
    res.writeHead(range ? 206 : 200, headers);
    if (req.method === 'HEAD') return res.end();
    // pipeline, not pipe: browsers break off half of all sound requests, and pipe would leave the file open
    pipeline(fs.createReadStream(file, range ?? {}), res, () => {});
    return undefined;
  });
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const port = Number(process.argv[2] || process.env.PORT || 8080);
  const dataDir = path.join(repoRoot, 'web-votes');
  const server = createServer({
    webRoot: path.join(repoRoot, 'web'),
    votesFile: path.join(dataDir, 'votes.jsonl'),
    telemetryDir: path.join(dataDir, 'telemetry'),
    dashboardRoot: path.join(repoRoot, 'sd-card-sample', 'logs'),
    notesPassword: filesPassword(),
  });
  server.on('error', (error) => {
    console.error(error.code === 'EADDRINUSE' ? `Port ${port} is in use. Try: npm run web -- ${port + 1}` : error.message);
    process.exit(1);
  });
  server.listen(port, '0.0.0.0', () => {
    console.log(`http://localhost:${port}`);
    for (const address of Object.values(os.networkInterfaces()).flat()) {
      if (address.family === 'IPv4' && !address.internal) console.log(`http://${address.address}:${port}`);
    }
  });
}

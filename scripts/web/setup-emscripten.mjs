// npm run setup:wasm. Installs the pinned SDK under .tools/emsdk, unless one of
// the places the build looks already has it. --force installs a local copy anyway.
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { findSdk, localSdk, pinnedVersion, repoRoot } from './sdk.mjs';

const found = findSdk();
if (found && found.version === pinnedVersion && !process.argv.includes('--force')) {
  console.log(`Emscripten ${pinnedVersion} already available at ${found.sdk}. Run: npm run wasm`);
  process.exit(0);
}

function run(command, args) {
  // .bat files need a shell on Windows
  const result = command.endsWith('.bat')
    ? spawnSync([command, ...args].map((part) => `"${part}"`).join(' '), { cwd: repoRoot, stdio: 'inherit', shell: true })
    : spawnSync(command, args, { cwd: repoRoot, stdio: 'inherit' });
  if (result.error) throw result.error;
  if (result.status !== 0) process.exit(result.status ?? 1);
}

fs.mkdirSync(path.dirname(localSdk), { recursive: true });
if (!fs.existsSync(path.join(localSdk, '.git'))) {
  run('git', ['clone', '--depth', '1', 'https://github.com/emscripten-core/emsdk.git', localSdk]);
}
const emsdk = path.join(localSdk, process.platform === 'win32' ? 'emsdk.bat' : 'emsdk');
run(emsdk, ['install', pinnedVersion]);
run(emsdk, ['activate', pinnedVersion]);
console.log(`Emscripten ${pinnedVersion} is ready. Run: npm run wasm`);

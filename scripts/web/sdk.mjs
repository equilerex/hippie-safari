// Where the Emscripten SDK is: EMSDK, this repo, then the Glitch Glimmer repo next door.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

export const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
export const pinnedVersion = fs.readFileSync(path.join(repoRoot, 'scripts/web/emscripten-version.txt'), 'utf8').trim();
export const localSdk = path.join(repoRoot, '.tools', 'emsdk');

const compilerName = process.platform === 'win32' ? 'em++.exe' : 'em++';

export function findSdk() {
  const candidates = [
    process.env.EMSDK,
    localSdk,
    path.join(repoRoot, '..', 'GlitchGlimmer-FastLed-Sound-Reactive-esp32', '.tools', 'emsdk'),
  ];
  for (const sdk of candidates) {
    if (!sdk) continue;
    const emscripten = path.join(sdk, 'upstream', 'emscripten');
    const compiler = path.join(emscripten, compilerName);
    if (!fs.existsSync(compiler)) continue;
    const versionFile = path.join(emscripten, 'emscripten-version.txt');
    const version = fs.existsSync(versionFile)
      ? fs.readFileSync(versionFile, 'utf8').trim().replaceAll('"', '')
      : 'unknown';
    return { sdk, compiler, version };
  }
  return null;
}

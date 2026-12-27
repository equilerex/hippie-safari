// npm run wasm. Compiles the firmware modules to web/build/firmware.mjs and .wasm.
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { findSdk, pinnedVersion, repoRoot } from './sdk.mjs';

function fail(message) {
  console.error(message);
  process.exit(1);
}

const found = findSdk();
if (!found) fail(`Emscripten SDK not found. Run: npm run setup:wasm  (installs ${pinnedVersion})`);
if (found.version !== pinnedVersion) {
  console.warn(`Warning: ${found.sdk} has Emscripten ${found.version}, pinned is ${pinnedVersion}`);
}

const arduinoJson = path.join(repoRoot, '.pio/libdeps/native/ArduinoJson/src');
if (!fs.existsSync(arduinoJson)) fail('ArduinoJson not found. Run: pio pkg install -e native');

const env = { ...process.env };
// Lets em++ run without "source emsdk_env": point it at the SDK's own config and Python
const config = path.join(found.sdk, '.emscripten');
if (fs.existsSync(config)) env.EM_CONFIG = config;
const pythonRoot = path.join(found.sdk, 'python');
if (process.platform === 'win32' && fs.existsSync(pythonRoot)) {
  const python = path.join(pythonRoot, fs.readdirSync(pythonRoot)[0], 'python.exe');
  if (fs.existsSync(python)) env.EMSDK_PYTHON = python;
}

const sources = [
  'web/firmware/web_firmware.cpp',
  ...[
    'ButtonEdgeProcessor', 'ButtonPinMap', 'CardScanner', 'ClipList', 'ConfigLoaderImpl', 'ContentManagerImpl', 'EasterEggDetectorImpl',
    'InteractionCoordinator', 'ModeConfigParser', 'PlaybackControllerImpl', 'PlaybackLoggerImpl',
    'RuntimeTuning', 'RuntimeTuningJson',
  ].map((name) => `src/${name}.cpp`),
];
const outDir = path.join(repoRoot, 'web', 'build');
fs.mkdirSync(outDir, { recursive: true });

const result = spawnSync(found.compiler, [
  ...sources,
  '-std=c++14', '-O2', '-Wall', '-DHIPPIE_WEB_BUILD',
  // Stand-ins first, so <Arduino.h> and <SD.h> resolve to them
  '-Iweb/firmware', '-Iinclude', '-Isrc', `-I${arduinoJson}`,
  '--no-entry',
  '-sMODULARIZE=1', '-sEXPORT_ES6=1', '-sENVIRONMENT=web,node', '-sALLOW_MEMORY_GROWTH=1', '-sFILESYSTEM=0',
  '-sEXPORTED_RUNTIME_METHODS=ccall',
  '-o', 'web/build/firmware.mjs',
], { cwd: repoRoot, env, stdio: 'inherit' });

if (result.error) fail(result.error.message);
if (result.status !== 0) process.exit(result.status ?? 1);
console.log(`Wrote web/build/firmware.mjs and firmware.wasm (Emscripten ${found.version})`);

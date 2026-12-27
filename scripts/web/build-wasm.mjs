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

// The drawing library of the box. The firmware build has it, or: mkdir -p .tools/pio-libs && pio pkg install -g --storage-dir .tools/pio-libs -l olikraus/U8g2@2.36.18
const u8g2 = ['.pio/libdeps/esp32-a1s-audiokit/U8g2/src/clib', '.tools/pio-libs/U8g2/src/clib']
  .map((folder) => path.join(repoRoot, folder)).find((folder) => fs.existsSync(folder));
if (!u8g2) fail('U8g2 not found. Run: mkdir -p .tools/pio-libs && pio pkg install -g --storage-dir .tools/pio-libs -l olikraus/U8g2@2.36.18');

// Compiled once and kept, its fonts are large. The linker takes only what is used
function u8g2Library() {
  const folder = path.join(repoRoot, '.tools', `u8g2-wasm-${found.version}`);
  const library = path.join(folder, 'libu8g2.a');
  if (fs.existsSync(library)) return library;
  console.log('Compiling U8g2 once, this takes a minute');
  fs.mkdirSync(folder, { recursive: true });
  const compiler = found.compiler.replace(/em\+\+/, 'emcc'), archiver = found.compiler.replace(/em\+\+/, 'emar');
  // The other display drivers stay out
  const files = fs.readdirSync(u8g2).filter((name) => name.endsWith('.c') && (!/^u8x8_d_/.test(name) || /sh1106|ssd1306_128x64_noname/.test(name)));
  const run = (program, args) => {
    const done = spawnSync(program, args, { cwd: folder, env, stdio: 'inherit' });
    if (done.error || done.status !== 0) fail(done.error?.message ?? 'U8g2 did not compile');
  };
  run(compiler, ['-c', '-O2', '-ffunction-sections', '-fdata-sections', '-w', ...files.map((name) => path.join(u8g2, name))]);
  run(archiver, ['rcs', library, ...files.map((name) => name.replace(/\.c$/, '.o'))]);
  return library;
}

const sources = [
  'web/firmware/web_firmware.cpp',
  ...[
    'ButtonEdgeProcessor', 'ButtonPinMap', 'CardScanner', 'ClipList', 'ConfigLoaderImpl', 'ContentManagerImpl', 'EasterEggDetectorImpl',
    'InteractionCoordinator', 'ModeConfigParser', 'PlaybackControllerImpl', 'PlaybackLoggerImpl',
    'RuntimeTuning', 'RuntimeTuningJson',
    'EyesInTheDark', 'MaintenanceShow', 'PlayDoodle', 'ScreenPainter', 'ShrugDoodle', 'SplashList', 'StandbyShow', 'TitleMelt',
  ].map((name) => `src/${name}.cpp`),
];
const outDir = path.join(repoRoot, 'web', 'build');
fs.mkdirSync(outDir, { recursive: true });

// The texts of the waiting screen, as the box reads them from its card. In pieces: a string literal has a limit
const texts = fs.readFileSync(path.join(repoRoot, 'sd-card-sample/splashes.txt'), 'utf8').split(/\r?\n/);
fs.writeFileSync(path.join(outDir, 'splashes.h'), `static const char SPLASHES_FILE_TEXT[] =\n${texts.map((line) => `  R"~(${line})~" "\\n"`).join('\n')};\n`);

const result = spawnSync(found.compiler, [
  ...sources, u8g2Library(),
  '-std=c++14', '-O2', '-Wall', '-DHIPPIE_WEB_BUILD',
  // Stand-ins first, so <Arduino.h> and <SD.h> resolve to them
  '-Iweb/firmware', '-Iinclude', '-Isrc', `-I${arduinoJson}`, '-Iweb', `-I${path.dirname(u8g2)}`, `-I${u8g2}`,
  '--no-entry',
  '-sMODULARIZE=1', '-sEXPORT_ES6=1', '-sENVIRONMENT=web,node', '-sALLOW_MEMORY_GROWTH=1', '-sFILESYSTEM=0',
  '-sEXPORTED_RUNTIME_METHODS=ccall,HEAPU8',
  '-o', 'web/build/firmware.mjs',
], { cwd: repoRoot, env, stdio: 'inherit' });

if (result.error) fail(result.error.message);
if (result.status !== 0) process.exit(result.status ?? 1);
console.log(`Wrote web/build/firmware.mjs and firmware.wasm (Emscripten ${found.version})`);

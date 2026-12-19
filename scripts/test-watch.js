// Reruns the native unit tests whenever firmware code or tests change.
// Usage: npm run test:watch   (meant to run in the background while an agent edits code)
const { spawn } = require('child_process');
const fs = require('fs');
const path = require('path');

const root = path.resolve(__dirname, '..');
const watchedDirs = ['src', 'include', 'test'];
const debounceMs = 500;

let timer = null;
let running = false;
let rerunQueued = false;

function runTests() {
  if (running) {
    rerunQueued = true;
    return;
  }
  running = true;
  const startedAt = new Date().toLocaleTimeString();
  console.log(`\n[test:watch] ${startedAt} running pio test -e native`);
  const child = spawn('pio', ['test', '-e', 'native'], { cwd: root, stdio: 'inherit', shell: true });
  child.on('exit', (code) => {
    console.log(code === 0 ? '[test:watch] PASS' : `[test:watch] FAIL (exit ${code})`);
    running = false;
    if (rerunQueued) {
      rerunQueued = false;
      runTests();
    }
  });
}

function scheduleRun(changedFile) {
  if (changedFile && !/\.(c|cpp|h|hpp|ino)$/.test(changedFile)) return;
  clearTimeout(timer);
  timer = setTimeout(runTests, debounceMs);
}

for (const dir of watchedDirs) {
  fs.watch(path.join(root, dir), { recursive: true }, (_event, file) => scheduleRun(file));
}
console.log(`[test:watch] watching ${watchedDirs.join(', ')}`);
runTests();

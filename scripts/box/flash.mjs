// npm run box:flash [now]. Flashes the box over USB without cutting anything off.
// now: also when somebody used it in the last two minutes.
import { spawnSync } from 'node:child_process';
import { openCard, reachBox } from './real-box.mjs';

const IDLE_S = 120;
const run = (command) => spawnSync(command, { shell: true, stdio: 'inherit' }).status === 0;

// Build first, so the box stands still only for the flash
if (!run('pio run -e esp32-a1s-audiokit')) process.exit(1);

const health = await reachBox();
console.log('Before:', JSON.stringify(health));  // Gone after the flash
if (!(health.idleS >= IDLE_S) && !process.argv.includes('now')) {
  console.error(`Somebody used the box ${health.idleS ?? 'maybe a few'} s ago. Wait, or: npm run box:flash now`);
  process.exit(1);
}
if (health.filesOpen && !process.argv.includes('now')) {
  console.error('Somebody has the files page open or closed it a moment ago. Wait, or: npm run box:flash now');
  process.exit(1);
}
const card = await openCard();
await card.pause().catch((error) => {
  if (error.status !== 404) throw error;
  console.log('This firmware cannot pause yet. Flashing without.');
});
if (!run('pio run -e esp32-a1s-audiokit -t upload')) process.exit(1);
if (!run('node scripts/box/check.mjs clock')) process.exit(1);

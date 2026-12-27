// npm run box:flash. Flashes the box over USB. First the box stops the sound, saves its settings and
// log and lets go of the card, so it can be done at any time.
import { spawnSync } from 'node:child_process';
import { openCard, reachBox } from './real-box.mjs';

const run = (command) => spawnSync(command, { shell: true, stdio: 'inherit' }).status === 0;

// Build first, so the box stands still only for the flash
if (!run('pio run -e esp32-a1s-audiokit')) process.exit(1);

console.log('Before:', JSON.stringify(await reachBox()));  // Gone after the flash
const card = await openCard();
await card.pause().catch((error) => {
  if (error.status !== 404) throw error;
  console.log('This firmware cannot pause yet. Flashing without.');
});
if (!run('pio run -e esp32-a1s-audiokit -t upload')) process.exit(1);
if (!run('node scripts/box/check.mjs clock')) process.exit(1);

// npm run box:check [clock] [transfer]. Looks at the real box over its Wi-Fi, in a few seconds.
// clock:    sets the clock of the box from this computer when it is off. Do it after each flash.
// transfer: also sends 0.6 MB there and back. Only after a change to FileRoutes.cpp or card.js.
import { createHash, randomBytes } from 'node:crypto';
import { BASE, get, openCard, reachBox } from './real-box.mjs';

const options = process.argv.slice(2);
let failed = false;
const report = (good, text) => {
  failed ||= !good;
  console.log(`${good ? 'ok  ' : 'FAIL'} ${text}`);
};

const health = await reachBox();
report(health.logger === 'ok' && health.fails === 0, `log: ${health.logger}, ${health.queue} waiting, ${health.fails} failed writes`);
report(health.freeHeap > 60000, `memory: ${Math.round(health.freeHeap / 1024)} KB free, up for ${Math.round(health.uptimeS / 60)} min`);
report(health.screenMisses === 0, `screen: ${health.screenFrameMs} ms for the slowest frame, ${health.screenMisses} lost bytes`);
report(health.audioGapMs < 30, `sound: ${health.audioGapMs} ms longest gap in the last clip`);

// The box keeps local time as if it were UTC
const localNow = () => Math.floor(Date.now() / 1000) - new Date().getTimezoneOffset() * 60;
const { ts } = await get('/clock');
const ahead = ts - localNow();
const CLOCK_OFF_S = 60;  // The timed clips go by minutes
if (Math.abs(ahead) > 2 && options.includes('clock')) {
  await fetch(`${BASE}/clock`, { method: 'POST', body: new URLSearchParams({ ts: localNow() }) });
  const left = (await get('/clock')).ts - localNow();
  report(Math.abs(left) <= CLOCK_OFF_S, `clock: was ${ahead} s ahead, now ${left} s`);
} else {
  report(Math.abs(ahead) <= CLOCK_OFF_S, `clock: ${ahead} s ahead${Math.abs(ahead) > CLOCK_OFF_S ? '. Set it: npm run box:check clock' : ''}`);
}

const card = await openCard();
report((await card.list('/')).some((entry) => entry.name === 'audio'), 'files page: login and folders');

const { total, used } = await card.space();
report(total - used > 100e6, `card: ${(used / 1e9).toFixed(1)} of ${(total / 1e9).toFixed(1)} GB used`);

if (options.includes('transfer')) {
  const content = randomBytes(600000);
  const hash = (bytes) => createHash('sha256').update(bytes).digest('hex');
  const file = `/box-check-${Date.now()}.bin`;
  const start = Date.now();
  await card.write(file, new Blob([content]));
  const middle = Date.now();
  const copy = Buffer.from(await (await card.read(file)).arrayBuffer());
  const end = Date.now();
  await card.toTrash(file);
  for (const { name } of await card.list('/trash')) if (name.endsWith(file.slice(1))) await card.purge(`/trash/${name}`);
  report(hash(copy) === hash(content), 'transfer: came back the same');
  report(middle - start < 20000, `transfer: ${Math.round(600000 / (middle - start))} KB/s there, ${Math.round(600000 / (end - middle))} KB/s back`);
}
process.exitCode = failed ? 1 : 0;

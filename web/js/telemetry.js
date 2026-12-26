// Sends the firmware's own log lines to the server, in the box's log format.
// No name, no address: only a random id that lasts as long as the page is open.
const MAX_WAITING = 500;
const BATCH = 100;
const SEND_DELAY_MS = 2000;

export function createTelemetry({ api, event, millis, flush, onFailed }) {
  if (!api) return { log() {} };
  const session = Array.from(crypto.getRandomValues(new Uint8Array(16)), (b) => b.toString(16).padStart(2, '0')).join('');
  let waiting = [];
  let timer = 0;
  let sending = false;
  // Plain text keeps it a simple request, which also works while the page closes
  const body = (lines) => JSON.stringify({ event, session, up: millis(), lines });

  async function send() {
    timer = 0;
    if (sending || !waiting.length) return;
    sending = true;
    const lines = waiting.splice(0, BATCH);
    try {
      const response = await fetch(`${api}telemetry`, {
        method: 'POST', headers: { 'Content-Type': 'text/plain' }, body: body(lines), signal: AbortSignal.timeout(8000),
      });
      // Only a server problem is worth another try
      if (response.status >= 500 || response.status === 429) throw new Error('busy');
    } catch {
      waiting = [...lines, ...waiting].slice(-MAX_WAITING);  // Goes along with the next line
      sending = false;
      onFailed?.();
      return;
    }
    sending = false;
    if (waiting.length) schedule();
  }
  function schedule() {
    timer ||= setTimeout(send, SEND_DELAY_MS);
  }
  document.addEventListener('visibilitychange', () => {
    if (!document.hidden) return;
    flush();
    while (waiting.length && navigator.sendBeacon(`${api}telemetry`, body(waiting.slice(0, BATCH)))) waiting.splice(0, BATCH);
  });

  return {
    log(line) {
      waiting.push(line);
      if (waiting.length > MAX_WAITING) waiting.shift();
      schedule();
    },
  };
}

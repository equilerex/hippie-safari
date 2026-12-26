// Says so when votes and telemetry cannot be saved. The clips never need the server.
const RETRY_MS = 30e3;
const RECHECK_MS = 5 * 60e3;

export function createBackendStatus({ api, notice }) {
  if (!api) return { check() {} };
  let timer = 0;
  let checking = false;

  async function check() {
    if (checking) return;
    checking = true;
    clearTimeout(timer);
    let ok = false;
    try {
      ok = (await fetch(`${api}status`, { cache: 'no-store', signal: AbortSignal.timeout(8000) })).ok;
    } catch {
      // Not reachable
    }
    checking = false;
    if (notice.hidden !== ok) notice.hidden = ok;
    timer = setTimeout(() => !document.hidden && check(), ok ? RECHECK_MS : RETRY_MS);
  }
  document.addEventListener('visibilitychange', () => !document.hidden && check());
  addEventListener('online', check);
  addEventListener('offline', check);
  check();
  return { check };
}

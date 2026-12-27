// The real box over its Wi-Fi, for the scripts in this folder
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import { connectCard } from '../../box-page/card.js';

export const BASE = 'http://192.168.4.1';
const WIFI = 'hippySafari';
const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
export const get = async (path) => (await fetch(`${BASE}${path}`, { signal: AbortSignal.timeout(4000) })).json();

// Windows tries to join once. After a flash the box needs some seconds before its Wi-Fi is there.
export async function reachBox() {
  for (let attempt = 0; attempt < 15; attempt++) {
    try {
      return await get('/health');
    } catch {
      if (process.platform === 'win32') {
        try {
          if (!/: connected/.test(execFileSync('netsh', ['wlan', 'show', 'interfaces'], { encoding: 'utf8' }))) {
            execFileSync('netsh', ['wlan', 'connect', `name=${WIFI}`, `ssid=${WIFI}`], { stdio: 'ignore' });
          }
        } catch { /* The next attempt tells */ }
      }
      await wait(1000);
    }
  }
  throw new Error(`The box does not answer. Join the Wi-Fi ${WIFI} once by hand, then try again.`);
}

// The page keeps its login in a cookie, here the script does. Ends the login of a phone on the files page.
export async function openCard() {
  const realFetch = globalThis.fetch;
  let cookie = '';
  globalThis.fetch = async (address, request = {}) => {
    const response = await realFetch(address, { ...request, headers: { ...request.headers, cookie } });
    cookie = response.headers.get('set-cookie')?.split(';')[0] ?? cookie;
    return response;
  };
  const card = connectCard({ base: BASE });
  const settings = new URL('../../local.ini', import.meta.url);
  const password = fs.existsSync(settings) ? fs.readFileSync(settings, 'utf8').match(/^files_password\s*=\s*(.*\S)/m)?.[1] : null;
  try {
    await card.login(password ?? 'hippie-safari');
  } catch (error) {
    // The password was changed in local.ini and the box has the one from before until it is flashed
    if (error.status !== 401 || !process.env.OLD_FILES_PASSWORD) throw error;
    await wait(2100);  // The box takes one try in two seconds
    await card.login(process.env.OLD_FILES_PASSWORD);
  }
  return card;
}

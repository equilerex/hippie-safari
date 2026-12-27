// Starts the page: loads the clips and the firmware, and connects the parts. No button,
// egg, clip or time rule lives here.
import config from '../config.js?v=8301ecf3';
import { createPlayer } from './audio.js?v=8301ecf3';
import { createBackendStatus } from './backend-status.js?v=8301ecf3';
import { createBoard, dragToScroll } from './board.js?v=8301ecf3';
import { connectControls } from './controls.js?v=8301ecf3';
import { startEditMode } from './edit-mode.js?v=8301ecf3';
import { chooseEvent, eventUrl, rememberedEvent, rememberEvent } from './events.js?v=8301ecf3';
import { bootFirmware, SECRET_BUTTON } from './firmware.js?v=8301ecf3';
import { createPlayback } from './playback.js?v=8301ecf3';
import { readPositions, savePosition } from './positions.js?v=8301ecf3';
import { showScreen } from './screen.js?v=8301ecf3';
import { createSpeedControl } from './speed.js?v=8301ecf3';
import { createTelemetry } from './telemetry.js?v=8301ecf3';
import { createTimePanel, replacedTitles } from './time-panel.js?v=8301ecf3';
import { createVotePanel } from './votes.js?v=8301ecf3';
import { createClock } from './wallclock.js?v=8301ecf3';

const LOOP_MS = 10;
const MESSAGE_MS = 5000;
const byId = (id) => document.getElementById(id);

let messageTimer = 0;
function showMessage(text, stays = false) {
  byId('message').textContent = text;
  clearTimeout(messageTimer);
  if (text && !stays) messageTimer = setTimeout(() => { byId('message').textContent = ''; }, MESSAGE_MS);
}

async function loadJson(url, hint) {
  const response = await fetch(url, { cache: 'no-store' }).catch(() => {
    throw new Error('The page could not load. Check your connection and reload.');
  });
  if (!response.ok) throw new Error(hint);
  return response.json();
}

const loadFirmware = () => import('../build/firmware.mjs?v=8301ecf3').then((module) => module.default, () => {
  throw new Error('The firmware is not built. Run: npm run wasm');
});

function showEventPicker(events, event) {
  rememberEvent(event.id);
  history.replaceState(null, '', eventUrl(location.href, event.id));  // So the address can be shared as is
  const picker = byId('eventPicker');
  picker.replaceChildren(...events.map(({ id, name }) => new Option(name, id, false, id === event.id)));
  picker.hidden = false;
  // Like putting another SD card in the box: everything starts over
  picker.addEventListener('change', () => location.assign(eventUrl(location.href, picker.value)));
  byId('telemetryLink').hidden = !config.api;
  byId('telemetryLink').href = `telemetry/index.html?event=${event.id}`;
}

async function start() {
  dragToScroll(byId('stage'));
  const [spots, events] = await Promise.all([
    loadJson('hotspots.json', 'hotspots.json is missing.'),
    loadJson('events.json', 'events.json is missing.'),
  ]);
  const board = createBoard({ board: byId('board'), oled: byId('oled'), spots });
  if (new URLSearchParams(location.search).get('edit') === '1') {
    const hotspots = [...board.buttons, board.secret].map((node, i) => ({ node, position: spots.buttons[i] ?? spots.secret }));
    startEditMode({ board: byId('board'), spots, hotspots, output: byId('editOutput') });
    return;
  }

  const event = chooseEvent(events, location.search, rememberedEvent());
  showEventPicker(events, event);
  const [manifest, createModule] = await Promise.all([
    loadJson(`generated/${event.id}.json`, `No clips for ${event.name}. Run: npm run web:sync`),
    loadFirmware(),
  ]);

  let firmware = null;
  const clock = createClock();
  const millis = () => Math.floor(performance.now()) + 100000;
  const backend = createBackendStatus({ api: config.api, notice: byId('backendDown') });
  const telemetry = createTelemetry({ api: config.api, onFailed: backend.check, event: event.id, millis, flush: () => firmware?.flushLog() });
  const votePanel = createVotePanel({
    endpoint: config.api && `${config.api}votes`,
    box: byId('votes'),
    name: byId('voteClip'),
    plays: byId('plays'),
    buttons: [...document.querySelectorAll('[data-vote]')],
    showMessage,
    onFailed: backend.check,
  });
  const playback = createPlayback({
    createPlayer,
    stopButton: byId('stop'),
    // For screen readers. The picture on the canvas is drawn by the firmware
    showText: (line1, line2) => {
      byId('oledLine1').textContent = line1;
      byId('oledLine2').textContent = line2;
    },
    onClipChange: (clip) => {
      showMessage('');
      votePanel.setClip(clip);
    },
    onFailed: (error) => showMessage(error?.name === 'NotAllowedError'
      ? 'The browser blocked the sound. Press a button again.'
      : 'Could not load that clip. Reload the page if the card changed.'),
  });
  const { player } = playback;
  createSpeedControl({
    slider: byId('speedSlider'), output: byId('speedValue'), element: player.element,
    onChanged: (speed) => firmware?.logSpeed(speed, true),
  });

  firmware = await bootFirmware({
    createModule,
    manifest,
    player,
    millis,
    epoch: clock.now,
    positions: readPositions(event.id),
    onPosition: (key, value) => savePosition(event.id, key, value),
    onLog: telemetry.log,
    onDisplay: playback.onDisplay,
    onClip: playback.onClip,
  });
  if (!firmware.typeCount) throw new Error('No clips on the card. Run: npm run web:sync');
  playback.attach(firmware);
  firmware.logSpeed(player.element.playbackRate, false);

  createTimePanel({
    firmware,
    clock,
    onTime: (selection) => board.showTitles(replacedTitles(selection, manifest.files), firmware.types),
    elements: {
      panel: byId('panel'), toggles: [...document.querySelectorAll('.timeToggle')], close: byId('panelClose'), now: byId('clockNow'),
      input: byId('clockInput'), form: byId('clockForm'), reset: byId('clockReset'),
      shortcuts: byId('shortcuts'),
    },
  });

  // A button without a folder on the card stays off
  const nodes = new Map(board.buttons.slice(0, firmware.typeCount).entries());
  nodes.set(SECRET_BUTTON, board.secret);
  connectControls({ nodes, secret: SECRET_BUTTON, onButton: firmware.button, onStop: playback.toggle });
  byId('stop').addEventListener('click', playback.toggle);
  for (const type of ['pointerdown', 'pointerup', 'keydown']) {
    document.addEventListener(type, player.unlock, true);
  }

  setInterval(firmware.update, LOOP_MS);
  showScreen(byId('oledPicture'), firmware);
  showMessage('Press a button. Keys 1 to 0, E for the secret one, S to stop or play again.');
}

start().catch((error) => {
  console.warn(error);
  showMessage(error.message, true);
});

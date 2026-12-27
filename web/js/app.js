// Wires the photo, the keys and the speaker to the firmware. No button, egg,
// clip or time rule lives here.
import config from '../config.js';
import { createPlayer, REPLAY } from './audio.js';
import { createHolds } from './controls.js';
import { startEditMode } from './edit-mode.js';
import { chooseEvent, eventUrl, rememberedEvent, rememberEvent } from './events.js';
import { bootFirmware, SECRET_BUTTON } from './firmware.js';
import { createSpeedControl } from './speed.js';
import { readPositions, savePosition } from './positions.js';
import { createBackendStatus } from './backend-status.js';
import { createTelemetry } from './telemetry.js';
import { createTimePanel, prettyName, replacedTitles } from './time-panel.js';
import { clipTitle, createVotePanel } from './votes.js';
import { wallEpoch } from './wallclock.js';

const byId = (id) => document.getElementById(id);
const stage = byId('stage');
const board = byId('board');
const editing = new URLSearchParams(location.search).get('edit') === '1';

let messageTimer = 0;
function showMessage(text, stays = false) {
  const node = byId('message');
  node.textContent = text;
  clearTimeout(messageTimer);
  if (text && !stays) messageTimer = setTimeout(() => { node.textContent = ''; }, 5000);
}

async function loadJson(url, hint) {
  const response = await fetch(url, { cache: 'no-store' });
  if (!response.ok) throw new Error(hint);
  return response.json();
}

function place(node, { x, y }, diameter) {
  node.style.left = `${x}%`;
  node.style.top = `${y}%`;
  if (diameter) node.style.width = `${diameter}%`;
}

function addHotspot(position, diameter, label, extraClass) {
  const node = document.createElement('button');
  node.type = 'button';
  node.className = `hotspot ${extraClass ?? ''}`;
  node.setAttribute('aria-label', label);
  node.disabled = true;
  place(node, position, diameter);
  board.append(node);
  return node;
}

// Mouse dragging pans the photo, like a finger does natively
stage.addEventListener('pointerdown', (event) => {
  if (event.pointerType !== 'mouse' || event.button !== 0 || event.target.closest('.hotspot')) return;
  let { clientX: x, clientY: y } = event;
  const move = (next) => {
    stage.scrollLeft -= next.clientX - x;
    stage.scrollTop -= next.clientY - y;
    ({ clientX: x, clientY: y } = next);
  };
  const stop = () => {
    removeEventListener('pointermove', move);
    removeEventListener('pointerup', stop);
  };
  addEventListener('pointermove', move);
  addEventListener('pointerup', stop);
});

async function start() {
  const spots = await loadJson('hotspots.json', 'hotspots.json is missing.');
  const buttons = spots.buttons.map((spot, index) => addHotspot(spot, spots.diameter, `Button ${index + 1}`));
  const titles = spots.buttons.map(({ title }) => {
    const paper = document.createElement('div');
    paper.className = 'title';
    paper.hidden = true;
    paper.append(document.createElement('span'));
    place(paper, title, title.width);
    paper.style.height = `${title.height}%`;
    board.append(paper);
    return paper;
  });
  // A new paper over the one in the photo while a button plays something else
  function showTitles(replaced) {
    titles.forEach((paper, index) => {
      const title = replaced.get(index) ?? '';
      paper.hidden = !title;
      if (paper.firstChild.textContent !== title) paper.firstChild.textContent = title;
      const folder = firmware.types[index];
      const label = folder && `Button ${index + 1}: ${title || prettyName(folder)}`;
      if (label && buttons[index].getAttribute('aria-label') !== label) buttons[index].setAttribute('aria-label', label);
    });
  }
  const secret = addHotspot(spots.secret, spots.secret.diameter, 'Secret button', 'secret');
  const oled = byId('oled');
  place(oled, spots.display);
  oled.style.width = `${spots.display.width}%`;
  oled.style.height = `${spots.display.height}%`;

  if (editing) {
    const hotspots = [...buttons, secret].map((node, i) => ({ node, position: spots.buttons[i] ?? spots.secret }));
    startEditMode({ board, spots, hotspots, output: byId('editOutput') });
    return;
  }

  const events = await loadJson('events.json', 'events.json is missing.');
  const event = chooseEvent(events, location.search, rememberedEvent());
  rememberEvent(event.id);
  history.replaceState(null, '', eventUrl(location.href, event.id));  // So the address can be shared as is
  const picker = byId('eventPicker');
  picker.replaceChildren(...events.map(({ id, name }) => new Option(name, id, false, id === event.id)));
  picker.hidden = false;
  byId('telemetryLink').hidden = !config.api;
  byId('telemetryLink').href = `telemetry/index.html?event=${event.id}`;
  // Like putting another SD card in the box: everything starts over
  picker.addEventListener('change', () => location.assign(eventUrl(location.href, picker.value)));

  const manifest = await loadJson(`generated/${event.id}.json`, `No clips for ${event.name}. Run: npm run web:sync`);
  const createModule = await import('../build/firmware.mjs').then((module) => module.default).catch(() => {
    throw new Error('The firmware is not built. Run: npm run wasm');
  });

  let firmware = null;
  let playing = null;
  let previous = null;
  const backend = createBackendStatus({ api: config.api, notice: byId('backendDown') });
  const votePanel = createVotePanel({
    onFailed: backend.check,
    endpoint: config.api && `${config.api}votes`,
    box: byId('votes'),
    plays: byId('plays'),
    name: byId('voteClip'),
    buttons: [...document.querySelectorAll('[data-vote]')],
    showMessage,
  });
  const stop = byId('stop');
  let isPlaying = false;
  let lastClip = null;
  let replaying = false;
  // Like the screen of the box (src/Marquee.h): text that is too long waits, leaves to the left and
  // comes in again from the right
  const showLine = (line, text) => {
    line.getAnimations().forEach((animation) => animation.cancel());
    line.classList.remove('scrolls');
    line.textContent = text;
    const screenWidth = line.parentElement.clientWidth;
    if (line.scrollWidth <= line.clientWidth || matchMedia('(prefers-reduced-motion: reduce)').matches) return;
    line.classList.add('scrolls');
    const screens = line.offsetWidth / screenWidth;
    const msPerScreen = 128 / 45 * 1000;
    const start = `translateX(${100 / screens}%)`;
    line.animate([{ transform: 'none' }, { transform: 'translateX(-100%)' }], { delay: 1200, duration: screens * msPerScreen });
    line.animate([{ transform: start }, { transform: 'translateX(-100%)' }], { delay: 1200 + screens * msPerScreen, duration: (screens + 1) * msPerScreen, iterations: Infinity });
  };
  const showDisplay = (line1, line2) => {
    showLine(byId('oledLine1'), line1);
    showLine(byId('oledLine2'), line2);
  };
  let display = ['', ''];
  const endReplay = () => {
    replaying = false;
    showDisplay(...display);
  };
  const player = createPlayer({
    onPlaying: (playingNow) => {
      isPlaying = playingNow;
      stop.disabled = !isPlaying && !lastClip;
      stop.textContent = isPlaying ? '\u25a0 Stop' : '\u25b6 Play again';
    },
    onEnded: (id) => (id === REPLAY ? endReplay() : firmware.clipEnded(id)),
    onFailed: (id, error) => {
      if (id === REPLAY) endReplay();
      else firmware.clipFailed(id);
      playing = previous;
      votePanel.setClip(playing);
      showMessage(error?.name === 'NotAllowedError'
        ? 'The browser blocked the sound. Press a button again.'
        : 'Could not load that clip. Reload the page if the card changed.');
    },
  });
  createSpeedControl({
    slider: byId('speedSlider'), output: byId('speedValue'), element: player.element,
    onChanged: (speed) => firmware?.logSpeed(speed, true),
  });
  // Playing again is the page's own doing. The firmware stays idle, so its clip
  // order and telemetry are as if nothing happened, and any button takes over.
  function toggleStop() {
    if (replaying) {
      player.stop();
      endReplay();
    } else if (isPlaying) {
      firmware.stop();
    } else if (lastClip) {
      replaying = true;
      showDisplay('Again:', playing.name.split(' \u00b7 ').at(-1));
      player.play(lastClip, REPLAY);
    }
  }
  stop.addEventListener('click', toggleStop);
  const millis = () => Math.floor(performance.now()) + 100000;
  const telemetry = createTelemetry({ api: config.api, onFailed: backend.check, event: event.id, millis, flush: () => firmware?.flushLog() });
  let panel = null;
  firmware = await bootFirmware({
    createModule,
    manifest,
    player,
    millis,
    onLog: telemetry.log,
    positions: readPositions(event.id),
    onPosition: (key, value) => savePosition(event.id, key, value),
    epoch: () => (panel ? panel.epoch() : wallEpoch()),
    onDisplay: (line1, line2) => {
      display = [line1, line2];
      if (!replaying) showDisplay(line1, line2);
    },
    onClip: (clip) => {
      previous = playing;
      lastClip = clip;
      if (replaying) endReplay();
      const key = clip.path.replace(/\.(wav|mp3)$/i, '');
      playing = { key, hash: clip.sourceHash, name: clipTitle(key) };
      showMessage('');
      votePanel.setClip(playing);
    },
  });
  firmware.logSpeed(player.element.playbackRate, false);
  if (!firmware.typeCount) throw new Error('No clips on the card. Run: npm run web:sync');

  panel = createTimePanel({
    firmware,
    onTime: (selection) => showTitles(replacedTitles(selection, manifest.files)),
    elements: {
      panel: byId('panel'), toggles: [...document.querySelectorAll('.timeToggle')], close: byId('panelClose'), now: byId('clockNow'),
      input: byId('clockInput'), form: byId('clockForm'), reset: byId('clockReset'),
      shortcuts: byId('shortcuts'),
    },
  });

  const nodes = new Map(buttons.map((node, index) => [index, node]));
  nodes.set(SECRET_BUTTON, secret);
  const enabled = (button) => nodes.has(button) && !nodes.get(button).disabled;
  const holds = createHolds((button, down) => {
    nodes.get(button).classList.toggle('down', down);
    firmware.button(button, down);
  });

  for (const [button, node] of nodes) {
    if (button !== SECRET_BUTTON) {
      if (firmware.types[button] === undefined) continue;
    }
    node.disabled = false;
    node.addEventListener('pointerdown', (event) => {
      if (event.button !== 0) return;
      node.setPointerCapture(event.pointerId);
      holds.press(button, `pointer${event.pointerId}`);
    });
    for (const type of ['pointerup', 'pointercancel', 'lostpointercapture']) {
      node.addEventListener(type, (event) => holds.release(button, `pointer${event.pointerId}`));
    }
    // Screen readers activate with a bare click: no pointer, no key
    node.addEventListener('click', (event) => {
      if (event.detail !== 0 || holds.isDown(button)) return;
      holds.press(button, 'click');
      setTimeout(() => holds.release(button, 'click'), 80);
    });
    node.addEventListener('contextmenu', (event) => event.preventDefault());
  }

  addEventListener('keydown', (event) => {
    if (event.ctrlKey || event.metaKey || event.altKey) return;
    if (event.target.closest?.('input, textarea, select, #panel')) return;
    const focused = [...nodes].find(([, node]) => node === event.target)?.[0];
    if (event.key.toLowerCase() === 's') {
      if (!event.repeat) toggleStop();
      return;
    }
    let button;
    if (focused !== undefined && (event.key === 'Enter' || event.key === ' ')) button = focused;
    else if (/^[0-9]$/.test(event.key)) button = event.key === '0' ? 9 : Number(event.key) - 1;
    else if (event.key.toLowerCase() === 'e') button = SECRET_BUTTON;
    if (button === undefined || !enabled(button)) return;
    event.preventDefault();
    if (!event.repeat) holds.press(button, `key${event.code}`);
  });
  addEventListener('keyup', (event) => holds.releaseHolder(`key${event.code}`));
  addEventListener('blur', holds.releaseAll);
  addEventListener('pagehide', holds.releaseAll);
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) holds.releaseAll();
  });
  for (const type of ['pointerdown', 'pointerup', 'keydown']) {
    document.addEventListener(type, player.unlock, true);
  }

  setInterval(firmware.update, 10);
  showMessage('Press a button. Keys 1 to 0, E for the secret one, S to stop or play again.');
}

start().catch((error) => {
  console.warn(error);
  showMessage(error.message, true);
});

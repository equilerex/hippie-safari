// A button stays down while anything holds it: fingers, the mouse, keys.
// onChange fires only on the first holder arriving and the last one leaving.
export function createHolds(onChange) {
  const held = new Map();  // button -> Set of holders

  function release(button, holder) {
    const holders = held.get(button);
    if (!holders?.delete(holder) || holders.size) return;
    held.delete(button);
    onChange(button, false);
  }
  return {
    press(button, holder) {
      let holders = held.get(button);
      if (holders) {
        holders.add(holder);
        return;
      }
      holders = new Set([holder]);
      held.set(button, holders);
      onChange(button, true);
    },
    release,
    releaseHolder(holder) {
      for (const button of [...held.keys()]) release(button, holder);
    },
    releaseAll() {
      for (const [button, holders] of [...held]) {
        for (const holder of [...holders]) release(button, holder);
      }
    },
    isDown: (button) => held.has(button),
  };
}

const KEY_OF_SECRET = 'e', KEY_OF_STOP = 's';
const SCREEN_READER_PRESS_MS = 80;

// Fingers, the mouse, keys and screen readers on the buttons of the box.
// nodes: button number of the firmware -> element. onButton(button, isDown). onStop: the stop key
export function connectControls({ nodes, secret, onButton, onStop }) {
  const holds = createHolds((button, down) => {
    nodes.get(button).classList.toggle('down', down);
    onButton(button, down);
  });

  for (const [button, node] of nodes) {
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
      setTimeout(() => holds.release(button, 'click'), SCREEN_READER_PRESS_MS);
    });
    node.addEventListener('contextmenu', (event) => event.preventDefault());
  }

  // The button a key stands for: Enter and Space on the focused one, 1 to 9 and 0, E
  function buttonOf({ key, target }) {
    if (key === 'Enter' || key === ' ') return [...nodes.keys()].find((button) => nodes.get(button) === target);
    if (/^[0-9]$/.test(key)) return key === '0' ? 9 : Number(key) - 1;
    return key.toLowerCase() === KEY_OF_SECRET ? secret : undefined;
  }
  addEventListener('keydown', (event) => {
    if (event.ctrlKey || event.metaKey || event.altKey || event.target.closest?.('input, textarea, select, #panel')) return;
    if (event.key.toLowerCase() === KEY_OF_STOP) {
      if (!event.repeat) onStop();
      return;
    }
    const button = buttonOf(event);
    if (!nodes.has(button)) return;
    event.preventDefault();
    if (!event.repeat) holds.press(button, `key${event.code}`);
  });
  addEventListener('keyup', (event) => holds.releaseHolder(`key${event.code}`));
  // Nobody tells the page about a release that happens elsewhere
  addEventListener('blur', holds.releaseAll);
  addEventListener('pagehide', holds.releaseAll);
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) holds.releaseAll();
  });
}

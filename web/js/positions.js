// Where every button and easter egg is in its clips, kept in this browser per event.
// The firmware makes and reads the values, see PlaybackControllerImpl::savePosition().
const keyOf = (event) => `hippie.positions.${event}`;

export function readPositions(event, storage = globalThis.localStorage) {
  try {
    const saved = JSON.parse(storage.getItem(keyOf(event)));
    return saved && typeof saved === 'object' ? saved : {};
  } catch {
    return {};  // Private mode, or not ours: start at the first clips
  }
}

export function savePosition(event, key, value, storage = globalThis.localStorage) {
  try {
    storage.setItem(keyOf(event), JSON.stringify({ ...readPositions(event, storage), [key]: value }));
  } catch {
    // Private mode: positions last until the page closes
  }
}

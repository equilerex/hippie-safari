// localStorage that never throws. A browser can refuse it (private window, blocked cookies) or be full:
// the page works then too, it only forgets. storage: another place, for the tests.
export function readText(key, storage) {
  try {
    return (storage ?? localStorage).getItem(key);
  } catch {
    return null;
  }
}

export function writeText(key, value, storage) {
  try {
    (storage ?? localStorage).setItem(key, value);
  } catch {
    // Forgotten when the page closes
  }
}

// An object, or an empty one when nothing usable is saved
export function readObject(key, storage) {
  try {
    const saved = JSON.parse(readText(key, storage));
    return saved && typeof saved === 'object' ? saved : {};
  } catch {
    return {};
  }
}

export const writeObject = (key, value, storage) => writeText(key, JSON.stringify(value), storage);

// getRandomValues, unlike randomUUID, also works over plain http on the LAN
export const randomHex = (bytes) => Array.from(crypto.getRandomValues(new Uint8Array(bytes)), (b) => b.toString(16).padStart(2, '0')).join('');

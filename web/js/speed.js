// How fast the voices talk. The browser keeps their pitch. Kept for the next visit.
// The Tracks page reads and writes the same value.
const KEY = 'hippie.speed';
export const MIN_SPEED = 1;
export const MAX_SPEED = 2.5;

export const validSpeed = (value) => Math.min(MAX_SPEED, Math.max(MIN_SPEED, Number(value) || MIN_SPEED));

export function createSpeedControl({ slider, output, element, onChanged = () => {}, storage = globalThis.localStorage }) {
  const apply = (speed) => {
    // A new clip starts at defaultPlaybackRate, the one that plays now follows playbackRate
    element.defaultPlaybackRate = speed;
    element.playbackRate = speed;
    slider.value = speed;
    slider.style?.setProperty('--filled', `${100 * (speed - MIN_SPEED) / (MAX_SPEED - MIN_SPEED)}%`);
    output.textContent = `${speed}x`;
  };
  let kept = MIN_SPEED;
  try { kept = storage.getItem(KEY); } catch { /* private mode */ }
  slider.min = MIN_SPEED;
  slider.max = MAX_SPEED;
  apply(validSpeed(kept));
  // Some browsers go back to 1x when a new clip loads
  element.addEventListener?.('loadedmetadata', () => { element.playbackRate = element.defaultPlaybackRate; });
  slider.addEventListener('input', () => {
    const speed = validSpeed(slider.value);
    apply(speed);
    try { storage.setItem(KEY, String(speed)); } catch { /* private mode: until the page closes */ }
  });
  // Once per move, not for every step on the way
  slider.addEventListener('change', () => onChanged(validSpeed(slider.value)));
}

// One audio element for everything. Easter eggs start from a timer, so it has to
// be unlocked by an earlier gesture.
const SILENCE = 'data:audio/wav;base64,UklGRiYAAABXQVZFZm10IBAAAAABAAEAQB8AAIA+AAACABAAZGF0YQIAAAAAAA==';
const LOAD_TIMEOUT_MS = 20000;

export const REPLAY = -1;  // Play id of a replay, which the firmware knows nothing about

export const clipUrl = (clip) => clip.url.split('/').map(encodeURIComponent).join('/');

export function createPlayer({ onEnded, onFailed, onPlaying = () => {} }) {
  const element = new Audio();
  element.preload = 'auto';
  let playId = 0;  // 0: nothing of the firmware's is loaded
  const setPlayId = (id) => {
    playId = id;
    onPlaying(id !== 0);
  };
  let unlocked = false;
  let timeout = 0;

  function fail(id, error) {
    if (!id || id !== playId) return;  // 0: only the silence of unlock() failed
    clearTimeout(timeout);
    setPlayId(0);
    element.pause();
    onFailed(id, error);
  }
  element.addEventListener('playing', () => {
    unlocked = true;
    clearTimeout(timeout);
  });
  element.addEventListener('ended', () => {
    if (!playId) return;
    const id = playId;
    setPlayId(0);
    onEnded(id);
  });
  element.addEventListener('error', () => fail(playId, element.error));

  return {
    play(clip, id) {
      clearTimeout(timeout);
      setPlayId(id);
      element.src = clipUrl(clip);
      timeout = setTimeout(() => fail(id, new Error('Timed out')), LOAD_TIMEOUT_MS);
      element.play().catch((error) => {
        // AbortError: a newer clip or a stop took over, which is not a failure
        if (error.name !== 'AbortError') fail(id, error);
      });
    },
    stop() {
      clearTimeout(timeout);
      setPlayId(0);
      element.pause();
    },
    unlock() {
      if (unlocked || playId) return;
      element.src = SILENCE;
      element.play().then(() => { unlocked = true; }).catch(() => {});
    },
    element,
  };
}

// What sounds: a clip the firmware started, or that clip once more. Playing again is the page's own doing. The firmware
// stays idle then, so its clip order and telemetry are as if nothing happened, and any button takes over.
import { REPLAY } from './audio.js?v=8301ecf3';
import { clipTitle } from './votes.js?v=8301ecf3';

const describe = (clip) => {
  const key = clip.path.replace(/\.(wav|mp3)$/i, '');
  return { clip, key, hash: clip.sourceHash, name: clipTitle(key), file: key.slice(key.lastIndexOf('/') + 1) };
};

// createPlayer: from audio.js. showText(line1, line2): the display, for screen readers.
// onClipChange(clip or null): what plays or played last. onFailed(error): it could not be played.
export function createPlayback({ createPlayer, stopButton, showText, onClipChange, onFailed }) {
  let firmware = null;
  let current = null;
  let previous = null;
  let isPlaying = false;
  let isReplay = false;
  let boxText = ['', ''];

  function showButton() {
    stopButton.disabled = !isPlaying && !current;
    stopButton.textContent = isPlaying ? '\u25a0 Stop' : '\u25b6 Play again';
  }
  function setCurrent(next) {
    current = next;
    showButton();
    onClipChange(current);
  }
  function endReplay() {
    isReplay = false;
    firmware.showReplay('');
    showText(...boxText);
  }

  const player = createPlayer({
    onPlaying(now) {
      isPlaying = now;
      showButton();
    },
    onEnded(id) {
      if (id === REPLAY) endReplay();
      else firmware.clipEnded(id);
    },
    onFailed(id, error) {
      if (id === REPLAY) {
        endReplay();
      } else {
        setCurrent(previous);  // This one was never heard
        firmware.clipFailed(id);
      }
      onFailed(error);
    },
  });

  return {
    player,
    attach(booted) { firmware = booted; },
    // The hooks of bootFirmware()
    onClip(clip) {
      if (isReplay) endReplay();
      previous = current;
      setCurrent(describe(clip));
    },
    onDisplay(...lines) {
      boxText = lines;
      if (!isReplay) showText(...lines);
    },
    // The stop button of the page: stops, or plays the last clip again
    toggle() {
      if (isReplay) {
        player.stop();
        endReplay();
      } else if (isPlaying) {
        firmware.stop();
      } else if (current) {
        isReplay = true;
        showText('Again:', current.file);
        firmware.showReplay(`${current.file}.wav`);
        player.play(current.clip, REPLAY);
      }
    },
  };
}

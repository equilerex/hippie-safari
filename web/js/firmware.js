// The only bridge to the compiled firmware. Used by the page and by the tests.
// createModule: the factory from build/firmware.mjs. millis() and epoch() are the
// two clocks: millis never jumps, epoch is wall time written as a UTC epoch.
// positions: what onPosition(key, value) handed out before, so every button goes on where it was.
const MAX_TEXT = 16000;  // ccall copies strings to the wasm stack. The firmware ignores files over 8 KB.

export async function bootFirmware({ createModule, manifest, millis, epoch, player, positions = {}, onPosition, onDisplay, onClip, onLog }) {
  const clips = new Map(manifest.clips.map((clip) => [clip.path, clip]));
  const module = await createModule({
    hooks: {
      playClip(path, playId) {
        const clip = clips.get(path);
        if (!clip) return -1;
        try {
          onClip?.(clip);
          player.play(clip, playId);
        } catch (error) {
          console.warn(error);
          return -1;
        }
        // Telemetry compares the time heard with this length, so it has to be the length at this speed
        return (clip.durationMs || 0) / (player.element?.playbackRate || 1);
      },
      log: (line) => onLog?.(line.trim()),
      savePosition: (key, value) => onPosition?.(key, value),
      stopClip: () => player.stop(),
      display: (line1, line2) => onDisplay?.(line1, line2),
    },
  });
  const call = (name, returns, ...args) => module.ccall(
    name, returns, args.map((arg) => (typeof arg === 'string' ? 'string' : 'number')), args);
  const now = () => millis() >>> 0;

  for (const clip of manifest.clips) call('fw_sd_add', null, clip.path, '');
  for (const file of manifest.files ?? []) call('fw_sd_add', null, file.path, file.text.slice(0, MAX_TEXT));
  for (const [key, value] of Object.entries(positions)) call('fw_position', null, key, String(value));
  const typeCount = call('fw_boot', 'number', now(), epoch());

  const update = () => call('fw_update', null, now(), epoch());
  const selection = (at) => JSON.parse(call('fw_selection_json', 'string', at));
  return {
    typeCount,
    types: typeCount ? selection(0).map((type) => type.folder) : [],
    button(index, down) {
      call('fw_button', null, index, down ? 1 : 0);
      update();
    },
    update,
    // The 1024 bytes of the screen, or null when it did not change
    screen() {
      const at = call('fw_screen', 'number', now());
      return at ? module.HEAPU8.subarray(at, at + 1024) : null;
    },
    showReplay: (name) => call('fw_replay', null, name),
    clipEnded(playId) {
      call('fw_clip_ended', null, playId);
      update();
    },
    stop() {
      call('fw_stop', null);
      update();
    },
    logSpeed: (speed, changed) => call('fw_speed', null, Math.round(speed * 100), changed ? 1 : 0),
    flushLog: () => call('fw_flush_log', null),
    clipFailed(playId) {
      call('fw_clip_failed', null, playId);
      update();
    },
    selection,
    windows: (at) => JSON.parse(call('fw_windows_json', 'string', at)),
  };
}

export const SECRET_BUTTON = 255;  // PIN_EASTER_EGG

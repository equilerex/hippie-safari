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

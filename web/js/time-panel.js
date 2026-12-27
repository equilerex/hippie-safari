// Jump the box's clock. Shortcuts come from the windows on the card, and which
// buttons change is asked of the firmware.
import { epochFromInput, formatEpoch, inputFromEpoch, wallEpoch } from './wallclock.js';

const AFTER_START = 60;

export const prettyName = (folder) => folder.replace(/^\d+[_-]*/, '')
  .replace(/([a-z])([A-Z])/g, '$1 $2').replace(/[_-]+/g, ' ').toLowerCase();

// One shortcut per moment the box changes, however many buttons change then. Moments
// that put the whole box in the same state, such as every Friday, are one shortcut
// too: the next of them. Named after the mode most buttons switch to.
export function buildShortcuts(windows, selectionAt, now) {
  const moments = new Map();
  for (const window of windows) {
    if (!window.nextStart) continue;
    const moment = moments.get(window.nextStart) ?? { start: window.nextStart, modes: new Set() };
    moment.modes.add(window.mode);
    moments.set(window.nextStart, moment);
  }

  const shortcuts = new Map();
  for (const { start, modes } of [...moments.values()].sort((a, b) => a.start - b.start)) {
    const jump = start + AFTER_START;
    const special = selectionAt(jump).filter((type) => type.mode !== 'default' && type.hasClips);
    const buttons = new Map();
    for (const { mode } of special) if (modes.has(mode)) buttons.set(mode, (buttons.get(mode) ?? 0) + 1);
    if (!buttons.size) continue;
    const [mode] = [...buttons].sort((a, b) => b[1] - a[1])[0];
    const state = special.map((type) => `${type.index}:${type.mode}:${type.open ?? ''}`).join();
    const same = shortcuts.get(state);
    if (!same || (same.start < now && start >= now)) shortcuts.set(state, { mode, start, jump });
  }
  return [...shortcuts.values()].sort((a, b) => a.start - b.start);
}

// Titles for buttons whose clips are all replaced right now. A mode that
// only adds clips changes no title. "title" in the mode's config.json
// beats the folder name.
export function replacedTitles(selection, files = []) {
  const titles = new Map();
  for (const { index, folder, base, baseHasClips } of selection) {
    if (base === 'default' || !baseHasClips) continue;
    let title;
    try {
      const path = `/audio/types/${folder}/${base}/config.json`;
      title = JSON.parse(files.find((file) => file.path === path).text).title;
    } catch {
      // No title there: use the folder name
    }
    const name = prettyName(base);
    titles.set(index, typeof title === 'string' && title ? title : name[0].toUpperCase() + name.slice(1));
  }
  return titles;
}

export function createTimePanel({ firmware, elements, onTime }) {
  const { panel, toggles, close, now, input, form, reset, shortcuts } = elements;
  let offset = 0;
  let opener = null;
  const epoch = () => wallEpoch() + offset;
  const element = (tag, text, parent) => {
    const node = document.createElement(tag);
    if (text) node.textContent = text;
    parent?.append(node);
    return node;
  };

  function showNow() {
    now.textContent = formatEpoch(epoch(), { dateStyle: 'medium', timeStyle: 'medium' });
  }
  function jumpTo(target) {
    offset = target - wallEpoch();
    input.value = inputFromEpoch(target);
    firmware.update();
    showNow();
    refresh();
  }

  // Picked in the panel: out of the way, so the box is in view
  function pick(target) {
    jumpTo(target);
    close.click();
  }

  function refresh() {
    onTime(firmware.selection(epoch()));
    const text = `${offset ? 'Box is at' : 'Now:'} ${formatEpoch(epoch(), { weekday: 'short', day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit' })}`;
    for (const toggle of toggles) {
      toggle.hidden = false;
      toggle.classList.toggle('moved', offset !== 0);
      const time = toggle.querySelector('.time');
      if (time.textContent !== text) time.textContent = text;
    }
  }
  function render() {
    shortcuts.replaceChildren();
    const list = buildShortcuts(firmware.windows(wallEpoch()), firmware.selection, wallEpoch());
    if (!list.length) element('p', 'Nothing special at this event.', shortcuts);
    for (const { mode, start, jump } of list) {
      const button = element('button', '', shortcuts);
      button.type = 'button';
      element('span', prettyName(mode), button);
      element('small', formatEpoch(start, { weekday: 'short', day: 'numeric', month: 'short', year: 'numeric' }), button);
      button.addEventListener('click', () => pick(jump));
    }
  }

  function setOpen(open) {
    panel.classList.toggle('open', open);
    panel.inert = !open;
    for (const toggle of toggles) toggle.setAttribute('aria-expanded', String(open));
    if (!open) return;
    render();
    showNow();
    input.value = inputFromEpoch(epoch());
  }
  for (const toggle of toggles) {
    toggle.addEventListener('click', () => {
      opener = toggle;
      setOpen(!panel.classList.contains('open'));
    });
  }
  close.addEventListener('click', () => {
    setOpen(false);
    opener?.focus();
  });
  panel.addEventListener('keydown', (event) => {
    if (event.key === 'Escape') close.click();
  });
  form.addEventListener('submit', (event) => {
    event.preventDefault();
    const target = epochFromInput(input.value);
    if (!Number.isNaN(target)) pick(target);
  });
  reset.addEventListener('click', () => pick(wallEpoch()));
  refresh();
  setInterval(() => {
    refresh();
    if (panel.classList.contains('open')) showNow();
  }, 1000);

  return { epoch, jumpTo };
}

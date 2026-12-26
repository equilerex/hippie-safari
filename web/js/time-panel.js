// Jump the box's clock. Shortcuts come from the windows on the card, and which
// buttons change is asked of the firmware.
import { epochFromInput, formatEpoch, inputFromEpoch, wallEpoch } from './wallclock.js';

const AFTER_START = 60;

export const prettyName = (folder) => folder.replace(/^\d+[_-]*/, '')
  .replace(/([a-z])([A-Z])/g, '$1 $2').replace(/[_-]+/g, ' ').toLowerCase();

// One shortcut per mode name, one date per distinct window
export function buildShortcuts(windows, selectionAt) {
  const modes = new Map();
  for (const window of windows) {
    if (!window.nextStart) continue;
    const id = window.absolute
      ? `${window.nextStart}-${window.end}`
      : `${window.dayMask}-${window.startMinute}-${window.endMinute}`;
    const dates = modes.get(window.mode) ?? new Map();
    dates.set(id, { jump: window.nextStart + AFTER_START, start: window.nextStart, absolute: window.absolute });
    modes.set(window.mode, dates);
  }

  const shortcuts = [];
  for (const [mode, dates] of modes) {
    const affected = new Set();
    const usable = [...dates.values()].sort((a, b) => a.start - b.start).filter((date) => {
      const hit = selectionAt(date.jump).filter((type) => type.mode === mode && type.hasClips);
      hit.forEach((type) => affected.add(type.index));
      return hit.length > 0;
    });
    if (usable.length) shortcuts.push({ mode, dates: usable, affected: [...affected].sort((a, b) => a - b) });
  }
  return shortcuts.sort((a, b) => a.dates[0].start - b.dates[0].start);
}

// Titles for buttons whose clips are all replaced right now. A prepend mode only
// adds clips, so its button keeps its title. "title" in the mode's config.json
// beats the folder name.
export function replacedTitles(selection, files = []) {
  const titles = new Map();
  for (const type of selection) {
    if (type.mode === 'default' || type.prepend || !type.hasClips) continue;
    let title;
    try {
      const path = `/audio/types/${type.folder}/${type.mode}/config.json`;
      title = JSON.parse(files.find((file) => file.path === path).text).title;
    } catch {
      // No title there: use the folder name
    }
    const name = prettyName(type.mode);
    titles.set(type.index, typeof title === 'string' && title ? title : name[0].toUpperCase() + name.slice(1));
  }
  return titles;
}

export function createTimePanel({ firmware, elements, onTime }) {
  const { panel, toggles, close, now, active, input, form, reset, shortcuts } = elements;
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
    const special = firmware.selection(epoch()).filter((type) => type.mode !== 'default' && type.hasClips);
    active.textContent = special.length
      ? special.map((type) => `${prettyName(type.folder)}: ${prettyName(type.mode)}`).join(', ')
      : 'Default clips on every button';
  }
  function jumpTo(target) {
    offset = target - wallEpoch();
    input.value = inputFromEpoch(target);
    firmware.update();
    showNow();
    refresh();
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
  function backToNow() {
    jumpTo(wallEpoch());
  }
  function render() {
    shortcuts.replaceChildren();
    const list = buildShortcuts(firmware.windows(wallEpoch()), firmware.selection);
    if (!list.length) element('p', 'No time windows on the card.', shortcuts);
    for (const shortcut of list) {
      const section = element('section', '', shortcuts);
      element('h3', prettyName(shortcut.mode), section);
      const dates = element('div', '', section);
      dates.className = 'dates';
      for (const date of shortcut.dates) {
        const options = shortcut.dates.length > 1
          ? { day: 'numeric', month: 'short' }
          : { day: 'numeric', month: 'short', year: 'numeric' };
        const day = formatEpoch(date.start, date.absolute ? options : { weekday: 'short', ...options });
        const button = element('button', day, dates);
        button.type = 'button';
        button.title = formatEpoch(date.start, { dateStyle: 'full', timeStyle: 'short' });
        button.addEventListener('click', () => jumpTo(date.jump));
      }
      const names = shortcut.affected.map((index) => prettyName(firmware.types[index]));
      element('p', `Changes: ${names.join(', ')}`, section);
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
    if (!Number.isNaN(target)) jumpTo(target);
  });
  reset.addEventListener('click', backToNow);
  refresh();
  setInterval(() => {
    refresh();
    if (panel.classList.contains('open')) showNow();
  }, 1000);

  return { epoch, jumpTo };
}

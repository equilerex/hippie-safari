// The texts that pass on the screen of the box.
import { card } from './box.js';
import { MAX_TEXTS_BYTES, TEXTS_FILE, readTexts, textProblem, tidyText, writeTexts } from './texts.js';
import { $, page, el, button, say, work, ask } from './ui.js';

export async function showTexts() {
  const opened = await work('Opening the texts', async () => {
    try {
      const blob = await card.read(TEXTS_FILE);
      return { content: await blob.text(), size: blob.size };
    } catch (error) {
      if (error.status === 404) return { content: '', size: 0 };
      throw error;
    }
  });
  if (!opened) return;
  // removed: still in the list until it is saved, so a wrong tap can be taken back
  const groups = readTexts(opened.content).map(({ heading, texts }) => ({ heading, rows: texts.map((text) => ({ text, removed: false })) }));
  const list = el('div');
  const count = el('p', { className: 'quiet' });
  const saveButton = button('Save', () => saveTexts(), 'main');
  const kept = (group) => group.rows.filter((row) => !row.removed);

  const changed = () => {
    page.unsaved = true;
    draw();
  };
  const draw = () => {
    const total = groups.reduce((sum, group) => sum + kept(group).length, 0);
    count.textContent = `${total} ${total === 1 ? 'text' : 'texts'}${page.unsaved ? ', not saved yet' : ''}`;
    saveButton.disabled = !page.unsaved;
    list.replaceChildren(...groups.flatMap((group) => [
      el('h3', {}, group.heading || 'No heading', el('small', {}, ` ${kept(group).length}`)),
      el('ul', {}, ...group.rows.map((row) => el('li', { className: row.removed ? 'row gone' : 'row' },
        el('div', {}, row.text),
        el('div', { className: 'bar' },
          row.removed ? '' : button('Edit', () => editRow(row)),
          button(row.removed ? 'Keep' : 'Remove', () => { row.removed = !row.removed; changed(); }, row.removed ? '' : 'danger')))))]));
  };

  const askText = async (title, value, action, extra = []) => {
    const input = el('input', { value, enterKeyHint: 'done' });
    const problem = el('p', { className: 'bad' });
    const take = () => {
      const text = tidyText(input.value);
      const twice = groups.some((group) => group.rows.some((row) => !row.removed && row.text === text)) && text !== value;
      problem.textContent = textProblem(text) || (twice ? 'This text is already in the list.' : '');
      return problem.textContent ? undefined : text;
    };
    return ask(title, [el('label', {}, 'Text', input), ...extra, problem], [[action, take, 'main']]);
  };
  const editRow = async (row) => {
    const text = await askText('Edit text', row.text, 'Change');
    if (!text || text === row.text) return;
    row.text = text;
    changed();
  };
  const addText = async () => {
    const where = el('select', {}, ...groups.map((group, i) => el('option', { value: i }, group.heading || 'No heading')), el('option', { value: 'new' }, 'New heading'));
    const heading = el('input');
    const newHeading = el('label', { hidden: true }, 'Name of the heading', heading);
    where.onchange = () => { newHeading.hidden = where.value !== 'new'; };
    const text = await askText('New text', '', 'Add', [el('label', {}, 'Under', where), newHeading]);
    if (!text) return;
    let group = groups[where.value];
    if (!group) {
      const name = heading.value.replace(/^[#\s]+/, '').trim();
      group = groups.find((other) => other.heading === name);
      if (!group) groups.push(group = { heading: name, rows: [] });
    }
    group.rows.unshift({ text, removed: false });
    changed();
  };
  const saveTexts = async () => {
    const blob = new Blob([writeTexts(groups.map((group) => ({ heading: group.heading, texts: kept(group).map((row) => row.text) })))]);
    if (blob.size > MAX_TEXTS_BYTES) return say('That is more text than the box can keep. Remove some.', true);
    const saved = await work('Saving the texts', async () => {
      await card.write(TEXTS_FILE, blob, { replace: true, expected: opened.size });
      return true;
    });
    if (!saved) return;
    page.unsaved = false;
    await showTexts();
    say('Saved. The screen uses them as soon as nothing plays.');
  };

  draw();
  $('view').replaceChildren(
    el('h2', {}, 'Texts on the screen'),
    el('p', { className: 'quiet' }, opened.size
      ? 'They pass under "Hippy Safari" while nobody presses. All of them once in a random order, then again in another.'
      : 'The card has no list yet, so the box shows its built-in texts. They are gone from the screen once you save your own.'),
    el('div', { className: 'bar sticky' }, button('Add a text', addText), saveButton, count),
    list);
}

// The logs of the box: download, delete, or take a test session out.
import { card, boxTime, updateState } from './box.js';
import { download } from './files-view.js';
import { EVENT_NAMES, countText, describeEvent, groupVisits, isLogFile, matches, readLog, timeOf, writeLog } from './telemetry.js';
import { $, page, el, button, say, progressText, progress, work, ask, saveAs } from './ui.js';

const MAX_ROWS = 300;

export async function showTelemetry() {
  const logs = await work('Looking for logs', async () => {
    await updateState();
    return (await card.list('/logs')).filter((entry) => !entry.folder && isLogFile(entry.name)).map((entry) => entry.name);
  });
  if (!logs) return;
  $('view').replaceChildren(
    el('p', { className: 'quiet' }, 'One file per day. Everything you delete goes to the trash first.'),
    el('div', { className: 'bar' }, button('Download all', () => downloadLogs(logs), 'main'), button('Start over with empty telemetry', () => resetTelemetry(logs), 'danger')),
    logs.length ? el('ul', {}, ...logs.map((name) => el('li', { className: 'row' },
      el('div', {}, name === 'unsynced.json' ? 'Without a clock (unsynced.json)' : name.replace('.json', '')),
      el('div', { className: 'bar' },
        button('Download', async () => { const file = await download(`/logs/${name}`); if (file) saveAs(file, name); }),
        button('Remove entries', () => editLog(name)),
        button('Delete', async () => {
          if (await ask(`Delete ${name}?`, [el('p', {}, 'It goes to the trash.')], [['Delete', true, 'danger']]) !== true) return;
          await work('Deleting', () => card.toTrash(`/logs/${name}`));
          await showTelemetry();
        }, 'danger'))))) : el('p', {}, 'No telemetry yet.'));
}

// One file, the way the dashboard saves and opens it
async function downloadLogs(logs) {
  const texts = await work('Loading the logs', async () => {
    const all = [];
    for (const [i, name] of logs.entries()) {
      progressText(`Loading ${name}`);
      all.push(await card.readText(`/logs/${name}`));
      progress((i + 1) / logs.length);
    }
    return all;
  });
  if (texts) saveAs(new Blob([texts.map((text) => (text.endsWith('\n') || !text ? text : `${text}\n`)).join('')]), `hippy-safari-telemetry-${new Date(boxTime() * 1000).toISOString().slice(0, 10)}.json`);
  return Boolean(texts);
}

async function resetTelemetry(logs) {
  if (!logs.length) return say('There is nothing to delete.');
  const answer = await ask('Start over with empty telemetry?', [el('p', {}, `${logs.length} log files go to the trash. The dashboard stays.`)],
    [['Download, then delete', 'save', 'main'], ['Delete', 'delete', 'danger']]);
  if (!answer || (answer === 'save' && !await downloadLogs(logs))) return;
  await work('Deleting the logs', async () => {
    for (const [i, name] of logs.entries()) {
      await card.toTrash(`/logs/${name}`);
      progress((i + 1) / logs.length);
    }
  });
  await showTelemetry();
}

async function editLog(name) {
  const path = `/logs/${name}`;
  const open = () => work('Loading the log', async () => {
    const blob = await card.read(path, progress);
    return { rows: readLog(await blob.text()), size: blob.size };
  });
  let log = await open();
  if (!log) return;
  let removed = new Set();  // Lines, so they are found again when the box added some
  const steps = [];         // removed before each step, for Undo
  const picked = new Set();
  const opened = new Set();  // First line of the visits that show their lines
  const filter = { type: '', from: '', to: '' };
  let byVisit = true;
  const list = el('ul');
  const count = el('p', { className: 'quiet', role: 'status' });
  const left = () => log.rows.filter((row) => !removed.has(row.line) && matches(row, filter));
  const shown = () => (byVisit ? groupVisits(left()).flatMap((visit) => visit.rows) : left());
  const tick = (rows, on) => rows.forEach((row) => (on ? picked.add(row.line) : picked.delete(row.line)));

  const lineRow = (row) => el('li', {}, el('label', { className: 'pick' },
    el('input', { type: 'checkbox', checked: picked.has(row.line), onchange: (event) => { tick([row], event.target.checked); draw(); } }),
    el('span', { className: 'quiet' }, timeOf(row.event)), describeEvent(row)));
  const visitRow = (visit) => {
    const chosen = visit.rows.filter((row) => picked.has(row.line)).length;
    const key = visit.rows[0].line;
    const box = el('input', { type: 'checkbox', checked: chosen === visit.rows.length, onchange: () => { tick(visit.rows, box.checked); draw(); } });
    box.indeterminate = chosen > 0 && chosen < visit.rows.length;
    return el('li', {}, el('div', { className: 'row' },
      el('label', { className: 'pick' }, box, el('span', {}, el('b', {}, visit.from === visit.to ? visit.from : `${visit.from} to ${visit.to}`), ` ${countText(visit.rows)}`)),
      button(opened.has(key) ? 'Hide' : 'Look', () => { opened.has(key) ? opened.delete(key) : opened.add(key); draw(); })),
    opened.has(key) ? el('ul', { className: 'inner' }, ...visit.rows.map(lineRow)) : '');
  };

  const removeButton = button('Remove chosen', () => {
    steps.push(removed);
    removed = new Set([...removed, ...picked]);
    picked.clear();
    page.unsaved = true;
    draw();
  }, 'danger');
  const undoButton = button('Undo', () => {
    removed = steps.pop();
    page.unsaved = removed.size > 0;
    draw();
  });
  const saveButton = button('Save', () => saveLog(), 'main');
  const views = [['Visits', true], ['Single lines', false]].map(([label, value]) => button(label, () => { byVisit = value; picked.clear(); draw(); }));

  function draw() {
    const items = byVisit ? groupVisits(left()) : left();
    const chosenRows = log.rows.filter((row) => picked.has(row.line));
    count.textContent = `${items.length} ${byVisit ? 'visits' : 'lines'}${items.length > MAX_ROWS ? `, the first ${MAX_ROWS} are shown` : ''}.` +
      `${chosenRows.length ? ` Chosen: ${countText(chosenRows)}.` : ''}` +
      `${removed.size ? ` Removed, not saved yet: ${countText(log.rows.filter((row) => removed.has(row.line)))}.` : ''}`;
    list.replaceChildren(...items.slice(0, MAX_ROWS).map(byVisit ? visitRow : lineRow));
    removeButton.disabled = !picked.size;
    undoButton.disabled = !steps.length;
    saveButton.disabled = !removed.size;
    views[0].setAttribute('aria-pressed', byVisit);
    views[1].setAttribute('aria-pressed', !byVisit);
    typeLabel.hidden = byVisit;
    if (byVisit) type.value = filter.type = '';
  }
  // Another range or type hides lines. What nobody sees must not stay chosen.
  const setFilter = (key, value) => { filter[key] = value; picked.clear(); draw(); };
  const limit = (label, key) => el('label', {}, label, el('input', { type: 'time', onchange: (event) => setFilter(key, event.target.value) }));
  const type = el('select', { onchange: () => setFilter('type', type.value) }, el('option', { value: '' }, 'Everything'),
    ...Object.entries(EVENT_NAMES).map(([id, label]) => el('option', { value: id }, label)));
  const typeLabel = el('label', {}, 'Show', type);
  const leave = async () => {
    if (page.unsaved && await ask('Leave without saving?', [], [['Leave', true, 'danger']]) !== true) return;
    page.unsaved = false;
    await showTelemetry();
  };
  const saveLog = async () => {
    const saved = await work('Saving', async () => {
      for (let attempt = 1; ; attempt++) {
        try {
          await card.write(path, new Blob([writeLog(log.rows.filter((row) => !removed.has(row.line)))]), { replace: true, expected: log.size, onProgress: progress });
          return true;
        } catch (error) {
          if (error.status !== 409 || attempt === 3) throw error;
          const blob = await card.read(path);  // The box wrote new events meanwhile
          log = { rows: readLog(await blob.text()), size: blob.size };
        }
      }
    });
    if (!saved) return;
    page.unsaved = false;
    say('Saved. The old version is in the trash.');
    await showTelemetry();
  };
  draw();
  $('view').replaceChildren(
    el('h2', {}, name),
    el('p', { className: 'quiet' }, 'A visit is what people did without a break of more than 90 seconds. For a test session, set From and To, choose all and remove.'),
    el('div', { className: 'bar' }, ...views),
    el('div', { className: 'bar' }, limit('From', 'from'), limit('To', 'to'), typeLabel),
    el('div', { className: 'bar' },
      button('Choose all of these', () => { tick(shown(), true); draw(); }),
      button('Choose none', () => { picked.clear(); draw(); })),
    el('div', { className: 'bar sticky' }, removeButton, undoButton, saveButton, button('Back', leave), count),
    list);
}

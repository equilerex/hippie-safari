// Folders that only play at certain times.
import { card, TYPES, EGGS, boxTime, updateState } from './box.js';
import { joinPath, nameProblem } from './card.js';
import { DAYS, PRESETS, describeWindow, isOpenAt, presetSchedule, readSchedule, scheduleProblem, writeSchedule } from './schedule.js';
import { $, page, el, button, say, progress, work, ask } from './ui.js';

const MAX_TIMED_FOLDERS = 10;  // MAX_MODES_PER_TYPE in the firmware

async function readTimedFolders() {
  const places = [];
  for (const root of [TYPES, EGGS]) {
    const folders = (await card.list(root)).filter((entry) => entry.folder);
    for (const [i, { name }] of folders.entries()) {
      progress((root === EGGS ? 0.5 : 0) + i / folders.length / 2);
      const place = { path: joinPath(root, name), label: root === TYPES ? `Button ${i + 1}: ${name}` : `Egg: ${name}`, timed: [] };
      for (const inner of await card.list(place.path)) {
        if (!inner.folder || (root === TYPES && inner.name === 'default')) continue;
        const path = joinPath(place.path, inner.name);
        let config = null;
        try { config = JSON.parse(await card.readText(joinPath(path, 'config.json'))); } catch (error) { if (error.status && error.status !== 404) throw error; }
        place.timed.push({ name: inner.name, path, config });
      }
      places.push(place);
    }
  }
  return places;
}

export async function showSchedule() {
  const places = await work('Reading the times of every folder', async () => {
    await updateState();
    return readTimedFolders();
  });
  if (!places) return;
  const PLAY = { before: 'before the normal clips', after: 'after the normal clips', instead: 'instead of the normal clips' };
  $('view').replaceChildren(
    el('p', { className: 'quiet' }, 'Folders that only play at certain times. All times are the time of the box.'),
    el('div', { className: 'bar' }, button('New timed folder', () => newTimedFolder(places), 'main')),
    ...places.filter((place) => place.timed.length).flatMap((place) => [
      el('h2', {}, place.label),
      place.timed.length > MAX_TIMED_FOLDERS ? el('p', { className: 'notice' }, `The box only reads ${MAX_TIMED_FOLDERS} timed folders here.`) : '',
      el('ul', {}, ...place.timed.map((timed) => {
        const schedule = timed.config && readSchedule(timed.config);
        const problem = schedule ? scheduleProblem(schedule) : 'No times the box can read.';
        const status = problem ? el('span', { className: 'bad' }, 'Never plays') : isOpenAt(schedule, boxTime()) ? el('span', { className: 'open' }, 'Open now') : el('span', { className: 'quiet' }, 'Closed now');
        return el('li', { className: 'row' },
          el('div', {}, el('b', {}, timed.name), ' ', status,
            el('div', { className: 'quiet' }, problem || `${schedule.windows.slice(0, 3).map(describeWindow).join('; ')}${schedule.windows.length > 3 ? ` and ${schedule.windows.length - 3} more` : ''}. Plays ${PLAY[schedule.play]}.`)),
          el('div', { className: 'bar' }, button('Change times', () => changeTimes(timed)),
            button('Clips', () => { page.folder = timed.path; page.open('files'); })));
      }))]).filter(Boolean),
    places.some((place) => place.timed.length) ? '' : el('p', {}, 'No timed folders yet.'));
}

// The form changes schedule in place
function scheduleForm(schedule) {
  const form = el('div', { className: 'body' });
  const field = (label, type, value, onchange) => el('label', {}, label, el('input', { type, value, onchange: (event) => { page.unsaved = true; onchange(event.target.value); } }));
  const draw = () => {
    const play = el('select', { onchange: () => { schedule.play = play.value; page.unsaved = true; } },
      ...[['before', 'Before the normal clips'], ['after', 'After the normal clips'], ['instead', 'Instead of the normal clips']]
        .map(([value, label]) => el('option', { value, selected: schedule.play === value }, label)));
    form.replaceChildren(
      ...schedule.windows.map((window, i) => el('fieldset', { className: 'window' },
        el('legend', {}, { dates: 'Dates', days: 'Days of the week', daily: 'Every day' }[window.kind]),
        window.kind !== 'days' ? '' : window.days.some((day) => day.startsWith('test')) ? el('p', { className: 'days' }, 'Every odd minute, to try it out') : el('div', { className: 'days' }, ...DAYS.map((day) => el('label', { className: 'pick' },
          el('input', { type: 'checkbox', checked: window.days.includes(day), onchange: (event) => {
            page.unsaved = true;
            window.days = DAYS.filter((other) => (other === day ? event.target.checked : window.days.includes(other)));
          } }), day[0].toUpperCase() + day.slice(1, 3)))),
        field('From', window.kind === 'dates' ? 'datetime-local' : 'time', window.start, (value) => { window.start = value; }),
        field('To', window.kind === 'dates' ? 'datetime-local' : 'time', window.end, (value) => { window.end = value; }),
        button('Remove', () => { schedule.windows.splice(i, 1); draw(); }))),
      el('div', { className: 'bar' }, 'Add:',
        button('Every day', () => { schedule.windows.push({ kind: 'daily', start: '22:00', end: '06:00' }); draw(); }),
        button('Days of the week', () => { schedule.windows.push({ kind: 'days', days: [], start: '00:00', end: '23:59' }); draw(); }),
        button('Dates', () => { schedule.windows.push(...presetSchedule('event', boxTime()).windows); draw(); })),
      el('label', {}, 'These clips play', play),
      field('Priority. The higher one wins when several are open', 'number', schedule.priority, (value) => { schedule.priority = value === '' ? NaN : Number(value); }));
  };
  draw();
  return { form, draw };
}

async function changeTimes(timed) {
  const schedule = readSchedule(timed.config ?? {});
  const { form } = scheduleForm(schedule);
  const problem = el('p', { className: 'bad' });
  const take = () => {
    problem.textContent = scheduleProblem(schedule);
    return problem.textContent ? undefined : true;
  };
  while (await ask(`When ${timed.name} plays`, [form, problem], [['Save', take, 'main']])) {
    const saved = await work('Saving', async () => {
      await writeConfig(timed.path, writeSchedule(schedule, timed.config ?? {}));
      return true;
    });
    if (saved || !$('login').hidden) break;
  }
  page.unsaved = false;
  if ($('login').hidden) await showSchedule();
}

const writeConfig = (path, config) => card.write(joinPath(path, 'config.json'), new Blob([`${JSON.stringify(config, null, 2)}\n`]), { replace: true });

async function newTimedFolder(places) {
  let schedule = presetSchedule('night', boxTime());
  const holder = el('div');
  const name = el('input', { value: PRESETS[0].folder });
  const preset = el('select', { onchange: () => {
    name.value = PRESETS.find(({ id }) => id === preset.value).folder;
    schedule = presetSchedule(preset.value, boxTime());
    holder.replaceChildren(scheduleForm(schedule).form);
  } }, ...PRESETS.map(({ id, label }) => el('option', { value: id }, label)));
  holder.replaceChildren(scheduleForm(schedule).form);
  const picks = places.map((place) => ({ place, box: el('input', { type: 'checkbox' }) }));
  const problem = el('p', { className: 'bad' });
  const chosen = () => picks.filter(({ box }) => box.checked).map(({ place }) => place);
  const take = () => {
    const folderName = name.value.trim();
    const has = chosen().find((place) => place.timed.some((timed) => timed.name.toLowerCase() === folderName.toLowerCase()));
    problem.textContent = nameProblem(folderName) || (folderName.toLowerCase() === 'default' ? 'default is the folder of the normal clips.' : '') ||
      (chosen().length ? '' : 'Choose at least one button.') || (has ? `${has.label} already has this folder. Change its times instead.` : '') || scheduleProblem(schedule);
    return problem.textContent ? undefined : folderName;
  };
  const answer = await ask('New timed folder', [el('label', {}, 'When', preset), holder, el('label', {}, 'Name of the folder', name),
    el('fieldset', {}, el('legend', {}, 'Where'), ...picks.map(({ place, box }) => el('label', { className: 'pick' }, box, place.label))), problem],
  [['Create', take, 'main']]);
  page.unsaved = false;
  if (!answer) return;
  const targets = chosen();
  const made = await work('Making the folders', async () => {
    for (const [i, place] of targets.entries()) {
      progress(i / targets.length);
      const path = joinPath(place.path, answer);
      await card.makeFolder(path);
      await writeConfig(path, writeSchedule(schedule));
    }
    return true;
  });
  await showSchedule();
  if (made) say('Done. Open Clips to put clips into it.');
}

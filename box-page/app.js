import { DAYS, PRESETS, describeWindow, isOpenAt, presetSchedule, readSchedule, scheduleProblem, writeSchedule } from './schedule.js';
import { EVENT_NAMES, countText, describeEvent, groupVisits, isLogFile, matches, readLog, timeOf, writeLog } from './telemetry.js';
import { MAX_TEXTS_BYTES, TEXTS_FILE, readTexts, textProblem, tidyText, writeTexts } from './texts.js';
import { toClip } from './sound.js';
import { connectCard, folderOf, joinPath, nameOf, nameProblem, oldPlace, whyIgnored } from './card.js';

const $ = (id) => document.getElementById(id);
const TYPES = '/audio/types';
const EGGS = '/audio/easter-egg';
const MAX_TIMED_FOLDERS = 10;  // MAX_MODES_PER_TYPE in the firmware
const MAX_ROWS = 300;

let view = 'files';
let folder = '/audio';
let busy = false;
let boxAheadS = 0;
let lastTouchMs = Date.now();

const card = connectCard({ onOffline: (gone) => { if (gone) progressText('No answer. Keep the screen on and stay on the Wi-Fi of the box, even without internet. Trying again.'); } });
const boxTime = () => Math.floor(Date.now() / 1000) - new Date().getTimezoneOffset() * 60 + boxAheadS;

// Text always goes in as text: names and logs come from files
function el(tag, attributes = {}, ...children) {
  const element = document.createElement(tag);
  for (const [name, value] of Object.entries(attributes)) {
    if (name in element && name !== 'list') element[name] = value;
    else element.setAttribute(name, value);
  }
  element.append(...children.filter((child) => child !== '' && child !== null && child !== undefined));
  return element;
}
const button = (label, onclick, className = '') => el('button', { type: 'button', onclick, className }, label);

let messageTimer = 0;
function say(text, isBad = false) {
  clearTimeout(messageTimer);
  $('message').textContent = text;
  $('message').className = isBad ? 'bad' : '';
  $('message').hidden = false;
  messageTimer = setTimeout(() => { $('message').hidden = true; }, isBad ? 12000 : 4000);
}

function progressText(text) { $('progress').firstElementChild.textContent = text; }
function progress(share) { $('progress').lastElementChild.value = share; }

// One job at a time, the box has one connection. Shows what goes wrong.
async function work(text, job) {
  if (busy) return say('Wait until the box is done.', true);
  busy = true;
  progressText(text);
  $('progress').lastElementChild.removeAttribute('value');
  $('progress').hidden = false;
  try {
    return await job();
  } catch (error) {
    if (error.status === 401) showLogin();
    say(error.message, true);
    if (!('status' in error)) console.error(error);
  } finally {
    busy = false;
    $('progress').hidden = true;
  }
}

// Resolves with the value of the button that was pressed, null when closed
function ask(title, body, buttons) {
  const dialog = $('dialog');
  return new Promise((resolve) => {
    const answer = (value) => {
      dialog.onclose = null;
      dialog.close();
      resolve(value);
    };
    dialog.replaceChildren(el('h2', {}, title), el('div', { className: 'body' }, ...body),
      el('div', { className: 'bar' }, ...buttons.map(([label, value, className]) =>
        button(label, () => { const result = typeof value === 'function' ? value() : value; if (result !== undefined) answer(result); }, className)),
      button('Cancel', () => answer(null))));
    dialog.onclose = () => resolve(null);
    dialog.showModal();
  });
}

async function askName(title, value, action, extra = []) {
  const input = el('input', { value });
  const problem = el('p', { className: 'bad' });
  const take = () => {
    problem.textContent = nameProblem(input.value.trim());
    return problem.textContent ? undefined : input.value.trim();
  };
  return ask(title, [...extra, el('label', {}, 'Name', input), problem], [[action, take, 'main']]);
}

function save(blob, name) {
  const link = el('a', { href: URL.createObjectURL(blob), download: name });
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}

async function updateState() {
  const state = await card.state();
  $('restart').hidden = !state.changed;
  boxAheadS = state.ts - (Math.floor(Date.now() / 1000) - new Date().getTimezoneOffset() * 60);
  $('clock').hidden = Math.abs(boxAheadS) < 300;
  $('clock').textContent = `The clock of the box says ${new Date(state.ts * 1000).toISOString().slice(0, 16).replace('T', ' ')}, not the time of this device. Clips follow the box. Set it under Settings on the dashboard.`;
}

// ---- Files

const BUTTON_FOLDER = /^\/audio\/types\/[^/]+$/;

async function showFiles() {
  await work('Opening the folder', async () => {
    const entries = (await card.list(folder)).filter((entry) => folder !== '/' || !['upload.part', 'clip-list.txt'].includes(entry.name));
    await updateState();
    const inTrash = folder === '/trash' || folder.startsWith('/trash/');
    const parts = folder.split('/').filter(Boolean);
    const crumbs = [button('Card', () => openFolder('/'))];
    parts.forEach((part, i) => crumbs.push('/', button(part, () => openFolder(`/${parts.slice(0, i + 1).join('/')}`))));

    const upload = el('input', { type: 'file', multiple: true, hidden: true, onchange: () => uploadFiles([...upload.files]) });
    const rows = entries.map((entry, i) => fileRow(entry, folder === TYPES && entry.folder ? `button ${entries.slice(0, i + 1).filter((other) => other.folder).length}` : ''));
    const clips = entries.filter((entry) => /\.wav$/i.test(entry.name));
    const ignored = clips.length && !inTrash ? whyIgnored(folder) : '';
    $('view').replaceChildren(
      el('div', { className: 'bar crumbs' }, ...crumbs),
      inTrash
        ? el('div', { className: 'bar' }, folder === '/trash' && entries.length ? button('Empty the trash', emptyTrash, 'danger') : '')
        : el('div', { className: 'bar' }, button('Upload', () => upload.click(), 'main'), upload, button('New folder', newFolder),
          folder === '/' ? '' : button('Trash', () => openTrash())),
      ignored ? el('p', { className: 'notice' }, `Not played: ${ignored}`) : '',
      clips.some((entry) => entry.name.startsWith('._')) ? el('p', { className: 'notice' }, 'Files that start with ._ are leftovers of a Mac. The box takes them for clips. Delete them.') : '',
      clips.length > 250 ? el('p', { className: 'notice' }, 'A button can hold 255 clips over all its folders.') : '',
      entries.length ? el('ul', {}, ...rows) : el('p', { className: 'quiet' }, inTrash ? 'The trash is empty.' : 'Nothing here yet. Upload something or drop files here.'));
  });
}

function openFolder(path) {
  folder = path;
  return showFiles();
}

async function openTrash() {
  const root = await work('Opening the trash', () => card.list('/'));
  if (!root) return;
  if (root.some((entry) => entry.name === 'trash')) openFolder('/trash');
  else say('The trash is empty.');
}

const shownName = (path) => (folderOf(path) === '/trash' ? nameOf(path).replace(/^\d+~/, '') : nameOf(path));

function fileRow(entry, hint) {
  const path = joinPath(folder, entry.name);
  const details = el('div', { className: 'details', hidden: true });
  const row = el('li', {},
    el('button', { type: 'button', onclick: () => (entry.folder ? openFolder(path) : toggleDetails(path, details)) },
      el('span', { ariaHidden: 'true' }, entry.folder ? '📁' : /\.wav$/i.test(entry.name) ? '🔊' : '📄'), shownName(path),
      hint ? el('span', { className: 'quiet' }, hint) : ''));
  if (entry.folder) row.append(el('div', { className: 'details' }, ...actions(path, true)));
  else row.append(details);
  return row;
}

function actions(path, isFolder) {
  const bar = el('div', { className: 'bar' });
  if (path.startsWith('/trash/')) {
    if (folderOf(path) === '/trash') bar.append(button('Put back', () => restore(path)));
    return [bar];
  }
  if (['/audio', '/logs', '/trash', TYPES, EGGS].includes(path)) return [];
  bar.append(button('Rename', () => rename(path, isFolder)), button('Move', () => moveTo(path)),
    button('Delete', () => remove(path, isFolder), 'danger'));
  return [bar];
}

async function toggleDetails(path, details) {
  if (!details.hidden) {
    details.hidden = true;
    return;
  }
  const isClip = /\.wav$/i.test(path);
  const size = await work('Looking at the file', () => card.size(path));
  if (size === undefined) return;
  const seconds = Math.max(0, size - 44) / 44100;
  const [bar] = actions(path, false);
  const mine = bar ?? el('div', { className: 'bar' });
  mine.prepend(...[
    isClip ? button('Play', async () => {
      const sound = await download(path);
      if (!sound) return;
      const player = el('audio', { controls: true, src: URL.createObjectURL(new Blob([sound], { type: 'audio/wav' })) });
      details.querySelector('audio')?.remove();
      details.append(player);
      player.play().catch(() => {});
    }) : '',
    button('Download', async () => { const file = await download(path); if (file) save(file, shownName(path)); }),
    /\.(json|txt|md|html|js|csv)$/i.test(path) && size < 400000 && !path.startsWith('/trash/') ? button('Edit', () => editText(path)) : '',
  ].filter(Boolean));
  details.replaceChildren(el('p', { className: 'quiet' }, isClip ? `About ${Math.floor(seconds / 60)}:${String(Math.round(seconds % 60)).padStart(2, '0')}, ` : '',
    size < 100000 ? `${Math.ceil(size / 1000)} KB` : `${(size / 1000000).toFixed(1)} MB`), mine);
  details.hidden = false;
}

const download = (path) => work(`Loading ${shownName(path)}`, () => card.read(path, progress));

async function uploadFiles(files) {
  const wanted = files.filter((file) => !file.name.startsWith('.'));
  if (!wanted.length) return;
  const target = folder;
  const failed = [];
  let done = 0;
  await work('Preparing', async () => {
    const taken = new Map((await card.list(target)).map((entry) => [entry.name.toLowerCase(), entry]));
    let always = null;
    for (const [i, file] of wanted.entries()) {
      try {
        const isSound = /^(audio|video)\//.test(file.type) || /\.(wav|mp3|m4a|aac|ogg|opus|flac|webm|mp4)$/i.test(file.name);
        let name = isSound ? `${file.name.replace(/\.[^.]+$/, '')}.wav` : file.name;
        const problem = nameProblem(name);
        if (problem) throw new Error(problem);
        const count = wanted.length > 1 ? `${i + 1} of ${wanted.length}: ` : '';
        let replace = false;
        if (taken.has(name.toLowerCase())) {
          let choice = always;
          if (!choice) {
            const all = el('input', { type: 'checkbox' });
            choice = await ask(`${name} is already there`, [el('p', {}, 'A replaced file goes to the trash.'),
              wanted.length > i + 1 ? el('label', { className: 'pick' }, all, 'The same for all others') : ''],
            [['Replace', 'replace', 'main'], ['Keep both', 'both'], ['Skip', 'skip']]);
            if (all.checked) always = choice;
          }
          if (!choice || choice === 'skip') continue;
          replace = choice === 'replace';
          if (!replace) {
            const [, stem, ending] = name.match(/^(.*?)(\.[^.]*)?$/);
            let number = 2;
            while (taken.has(`${stem} ${number}${ending ?? ''}`.toLowerCase())) number++;
            name = `${stem} ${number}${ending ?? ''}`;
          }
        }
        let body = file;
        if (isSound) {
          progressText(`${count}Making ${name} fit the box`);
          body = await toClip(file).catch(() => { throw new Error('This browser cannot read the sound.'); });
        }
        progressText(`${count}Sending ${name}`);
        await card.write(joinPath(target, name), body, { replace, onProgress: progress });
        progressText(`${count}Sending ${name}`);
        taken.set(name.toLowerCase(), { name });
        done++;
      } catch (error) {
        failed.push(`${file.name}: ${error.message}`);
        if (error.status === 401 || error.status === 0 || error.status === 507) break;
      }
    }
  });
  await showFiles();
  if (failed.length) await ask(`${failed.length} not uploaded`, failed.map((line) => el('p', {}, line)), []);
  else if (done) say(done === 1 ? 'Uploaded.' : `${done} files uploaded.`);
}

async function newFolder() {
  const notes = folder === TYPES ? [el('p', {}, 'Every folder here is a button. They follow the alphabet, so a new one can move the others to another button.')] : [];
  const name = await askName('New folder', '', 'Create', notes);
  if (!name) return;
  await work('Making the folder', () => card.makeFolder(joinPath(folder, name)));
  await showFiles();
}

async function rename(path, isFolder) {
  const notes = [];
  if (BUTTON_FOLDER.test(path)) notes.push('Buttons follow the alphabet. A new name can put the clips on another button.');
  if (/^\/audio\/types\/[^/]+\/default$/i.test(path)) notes.push('The normal clips of a button must be in a folder named default.');
  if (/^\/audio\/easter-egg\/[^/]+$/.test(path)) notes.push('The name of this folder says which gesture plays it. Another name switches the egg off.');
  if (/\.wav$/i.test(path)) notes.push('The statistics so far stay under the old name.');
  const name = await askName(`Rename ${nameOf(path)}`, nameOf(path), 'Rename', notes.map((note) => el('p', {}, note)));
  if (!name || name === nameOf(path)) return;
  await work('Renaming', () => card.move(path, joinPath(folderOf(path), name)));
  await showFiles();
}

async function moveTo(path) {
  let target = folderOf(path);
  const list = el('ul');
  const where = el('p', { className: 'quiet' });
  const show = async (next) => {
    target = next;
    where.textContent = target;
    list.replaceChildren(el('li', {}, 'Loading'));
    const entries = await card.list(next).catch((error) => { say(error.message, true); return []; });
    list.replaceChildren(
      ...(next === '/' ? [] : [el('li', {}, button('Up', () => show(folderOf(next))))]),
      ...entries.filter((entry) => entry.folder && entry.name !== 'trash' && joinPath(next, entry.name) !== path)
        .map((entry) => el('li', {}, button(entry.name, () => show(joinPath(next, entry.name))))));
  };
  show(target);
  const answer = await ask(`Move ${nameOf(path)}`, [where, list], [['Move here', () => target, 'main']]);
  if (!answer || answer === folderOf(path)) return;
  await work('Moving', () => card.move(path, joinPath(answer, nameOf(path))));
  await showFiles();
}

async function remove(path, isFolder) {
  const notes = [el('p', {}, `${isFolder ? 'The folder and everything in it go' : 'The file goes'} to the trash. You can put it back from there.`)];
  if (BUTTON_FOLDER.test(path)) notes.push(el('p', {}, 'The buttons after this one then get the clips of the next folder.'));
  if (await ask(`Delete ${nameOf(path)}?`, notes, [['Delete', true, 'danger']]) !== true) return;
  await work('Deleting', () => card.toTrash(path));
  await showFiles();
}

async function restore(path) {
  await work('Putting it back', async () => {
    const changes = await card.readText('/card-changes.txt').catch(() => '');
    const place = oldPlace(changes, path) || joinPath('/audio', shownName(path));
    await card.move(path, place);
    say(`Back in ${folderOf(place)}`);
  });
  await showFiles();
}

async function emptyTrash() {
  if (await ask('Empty the trash?', [el('p', {}, 'This cannot be undone.')], [['Delete for good', true, 'danger']]) !== true) return;
  let count = 0;
  const clear = async (path) => {
    for (const entry of await card.list(path)) {
      const inner = joinPath(path, entry.name);
      if (entry.folder) await clear(inner);
      await card.purge(inner);
      progressText(`Emptying the trash, ${++count} done`);
    }
  };
  await work('Emptying the trash', () => clear('/trash'));
  await showFiles();
}

async function editText(path) {
  const opened = await work('Opening the file', async () => {
    const blob = await card.read(path);
    return { text: await blob.text(), size: blob.size };
  });
  if (!opened) return;
  const area = el('textarea', { value: opened.text, spellcheck: false });
  const problem = el('p', { className: 'bad' });
  const take = () => {
    if (path.endsWith('.json') && !path.startsWith('/logs/')) {
      try { JSON.parse(area.value); } catch (error) { problem.textContent = `Not valid JSON: ${error.message}`; return undefined; }
    }
    return area.value;
  };
  // The box says no when it cannot read it. The text stays open then.
  area.oninput = () => { unsaved = true; };
  while (true) {
    const answer = ask(nameOf(path), [area, problem], [['Save', take, 'main']]);
    const text = await answer;
    if (text === null) break;
    const saved = await work('Saving', async () => {
      try {
        await card.write(path, new Blob([text]), { replace: true, expected: opened.size });
        return true;
      } catch (error) {
        problem.textContent = error.message;
        throw error;
      }
    });
    if (saved) {
      say('Saved.');
      break;
    }
    if (!$('login').hidden) break;
  }
  unsaved = false;
  await showFiles();
}

// ---- Schedule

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

async function showSchedule() {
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
            button('Clips', () => { view = 'files'; folder = timed.path; render(); })));
      }))]).filter(Boolean),
    places.some((place) => place.timed.length) ? '' : el('p', {}, 'No timed folders yet.'));
}

// The form changes schedule in place
function scheduleForm(schedule) {
  const form = el('div', { className: 'body' });
  const field = (label, type, value, onchange) => el('label', {}, label, el('input', { type, value, onchange: (event) => { unsaved = true; onchange(event.target.value); } }));
  const draw = () => {
    const play = el('select', { onchange: () => { schedule.play = play.value; unsaved = true; } },
      ...[['before', 'Before the normal clips'], ['after', 'After the normal clips'], ['instead', 'Instead of the normal clips']]
        .map(([value, label]) => el('option', { value, selected: schedule.play === value }, label)));
    form.replaceChildren(
      ...schedule.windows.map((window, i) => el('fieldset', { className: 'window' },
        el('legend', {}, { dates: 'Dates', days: 'Days of the week', daily: 'Every day' }[window.kind]),
        window.kind !== 'days' ? '' : window.days.some((day) => day.startsWith('test')) ? el('p', { className: 'days' }, 'Every odd minute, to try it out') : el('div', { className: 'days' }, ...DAYS.map((day) => el('label', { className: 'pick' },
          el('input', { type: 'checkbox', checked: window.days.includes(day), onchange: (event) => {
            unsaved = true;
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
  unsaved = false;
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
  unsaved = false;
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

// ---- Telemetry

async function showTelemetry() {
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
        button('Download', async () => { const file = await download(`/logs/${name}`); if (file) save(file, name); }),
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
  if (texts) save(new Blob([texts.map((text) => (text.endsWith('\n') || !text ? text : `${text}\n`)).join('')]), `hippy-safari-telemetry-${new Date(boxTime() * 1000).toISOString().slice(0, 10)}.json`);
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
    unsaved = true;
    draw();
  }, 'danger');
  const undoButton = button('Undo', () => {
    removed = steps.pop();
    unsaved = removed.size > 0;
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
    if (unsaved && await ask('Leave without saving?', [], [['Leave', true, 'danger']]) !== true) return;
    unsaved = false;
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
    unsaved = false;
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

// ---- Texts on the screen

async function showTexts() {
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
    unsaved = true;
    draw();
  };
  const draw = () => {
    const total = groups.reduce((sum, group) => sum + kept(group).length, 0);
    count.textContent = `${total} ${total === 1 ? 'text' : 'texts'}${unsaved ? ', not saved yet' : ''}`;
    saveButton.disabled = !unsaved;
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
    unsaved = false;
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

// ---- Page

let unsaved = false;

function render() {
  for (const tab of document.querySelectorAll('nav button')) {
    if (tab.dataset.view === view) tab.setAttribute('aria-current', 'page');
    else tab.removeAttribute('aria-current');
  }
  return { files: showFiles, schedule: showSchedule, telemetry: showTelemetry, texts: showTexts }[view]();
}

function showLogin() {
  $('desk').hidden = true;
  $('login').hidden = false;
  $('password').focus();
}

async function enter() {
  $('login').hidden = true;
  $('desk').hidden = false;
  await render();
}

$('login').onsubmit = async (event) => {
  event.preventDefault();
  const isIn = await work('Opening', async () => {
    await card.login($('password').value);
    return true;
  });
  if (!isIn) return;
  $('password').value = '';
  await enter();
};

for (const tab of document.querySelectorAll('nav button')) {
  tab.onclick = async () => {
    if (busy) return say('Wait until the box is done.', true);
    if (unsaved && await ask('Leave without saving?', [], [['Leave', true, 'danger']]) !== true) return;
    unsaved = false;
    view = tab.dataset.view;
    render();
  };
}

$('restartNow').onclick = async () => {
  if (unsaved && await ask('Restart without saving?', [], [['Restart', true, 'danger']]) !== true) return;
  await work('The box restarts. If your phone leaves the Wi-Fi, join it again.', async () => {
    await card.restart();
    await new Promise((resolve) => setTimeout(resolve, 6000));
    for (let attempt = 0; attempt < 40; attempt++) {
      try {
        if ((await fetch('/health', { cache: 'no-store', signal: AbortSignal.timeout?.(3000) })).ok) return;
      } catch { /* Not back yet */ }
      await new Promise((resolve) => setTimeout(resolve, 1500));
    }
    throw new Error('The box does not answer yet. Join its Wi-Fi again and reload this page.');
  });
  unsaved = false;
  showLogin();
};

for (const name of ['dragover', 'drop', 'dragleave']) {
  document.addEventListener(name, (event) => {
    if (name === 'dragleave' && event.relatedTarget) return;
    event.preventDefault();
    const canDrop = view === 'files' && !$('desk').hidden && !folder.startsWith('/trash') && event.dataTransfer?.types.includes('Files');
    $('view').classList.toggle('dropping', name === 'dragover' && canDrop);
    if (name === 'drop' && canDrop && !busy) uploadFiles([...event.dataTransfer.files]);
  });
}

for (const name of ['pointerdown', 'keydown']) document.addEventListener(name, () => { lastTouchMs = Date.now(); });
// The box restarts by itself 5 minutes after the last request. Not while somebody fills in a form.
setInterval(() => {
  if (!busy && !document.hidden && !$('desk').hidden && Date.now() - lastTouchMs < 10 * 60000) card.state().catch(() => {});
}, 60000);
addEventListener('beforeunload', (event) => { if (busy || unsaved) event.preventDefault(); });

card.state().then(enter, showLogin);

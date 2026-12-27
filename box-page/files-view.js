// Folders and files of the card.
import { card, TYPES, EGGS, updateState } from './box.js';
import { folderOf, joinPath, nameOf, nameProblem, oldPlace, whyIgnored } from './card.js';
import { toClip } from './sound.js';
import { $, page, el, button, say, progressText, progress, work, ask, askName, saveAs } from './ui.js';

let playing = null;  // The player of the clip heard last

const BUTTON_FOLDER = /^\/audio\/types\/[^/]+$/;

export async function showFiles() {
  await work('Opening the folder', async () => {
    const entries = (await card.list(page.folder)).filter((entry) => page.folder !== '/' || !['upload.part', 'clip-list.txt'].includes(entry.name));
    await updateState();
    const inTrash = page.folder === '/trash' || page.folder.startsWith('/trash/');
    const parts = page.folder.split('/').filter(Boolean);
    const crumbs = [button('Card', () => openFolder('/'))];
    parts.forEach((part, i) => crumbs.push('/', button(part, () => openFolder(`/${parts.slice(0, i + 1).join('/')}`))));

    const upload = el('input', { type: 'file', multiple: true, hidden: true, onchange: () => uploadFiles([...upload.files]) });
    const rows = entries.map((entry, i) => fileRow(entry, page.folder === TYPES && entry.folder ? `button ${entries.slice(0, i + 1).filter((other) => other.folder).length}` : ''));
    const clips = entries.filter((entry) => /\.wav$/i.test(entry.name));
    const ignored = clips.length && !inTrash ? whyIgnored(page.folder) : '';
    $('view').replaceChildren(
      el('div', { className: 'bar crumbs' }, ...crumbs),
      inTrash
        ? el('div', { className: 'bar' }, page.folder === '/trash' && entries.length ? button('Empty the trash', emptyTrash, 'danger') : '')
        : el('div', { className: 'bar' }, button('Upload', () => upload.click(), 'main'), upload, button('New folder', newFolder),
          page.folder === '/' ? '' : button('Trash', () => openTrash())),
      ignored ? el('p', { className: 'notice' }, `Not played: ${ignored}`) : '',
      clips.some((entry) => entry.name.startsWith('._')) ? el('p', { className: 'notice' }, 'Files that start with ._ are leftovers of a Mac. The box takes them for clips. Delete them.') : '',
      clips.length > 250 ? el('p', { className: 'notice' }, 'A button can hold 255 clips over all its folders.') : '',
      entries.length ? el('ul', {}, ...rows) : el('p', { className: 'quiet' }, inTrash ? 'The trash is empty.' : 'Nothing here yet. Upload something or drop files here.'));
  });
}

function openFolder(path) {
  page.folder = path;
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
  const path = joinPath(page.folder, entry.name);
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
      // A clip is some MB, and the browser keeps it until it is let go
      URL.revokeObjectURL(playing?.src);
      playing?.remove();
      playing = player;
      details.append(player);
      player.play().catch(() => {});
    }) : '',
    button('Download', async () => { const file = await download(path); if (file) saveAs(file, shownName(path)); }),
    /\.(json|txt|md|html|js|csv)$/i.test(path) && size < 400000 && !path.startsWith('/trash/') ? button('Edit', () => editText(path)) : '',
  ].filter(Boolean));
  details.replaceChildren(el('p', { className: 'quiet' }, isClip ? `About ${Math.floor(seconds / 60)}:${String(Math.round(seconds % 60)).padStart(2, '0')}, ` : '',
    size < 100000 ? `${Math.ceil(size / 1000)} KB` : `${(size / 1000000).toFixed(1)} MB`), mine);
  details.hidden = false;
}

export const download = (path) => work(`Loading ${shownName(path)}`, () => card.read(path, progress));

export async function uploadFiles(files) {
  const wanted = files.filter((file) => !file.name.startsWith('.'));
  if (!wanted.length) return;
  const target = page.folder;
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
  const notes = page.folder === TYPES ? [el('p', {}, 'Every folder here is a button. They follow the alphabet, so a new one can move the others to another button.')] : [];
  const name = await askName('New folder', '', 'Create', notes);
  if (!name) return;
  await work('Making the folder', () => card.makeFolder(joinPath(page.folder, name)));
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
  area.oninput = () => { page.unsaved = true; };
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
  page.unsaved = false;
  await showFiles();
}

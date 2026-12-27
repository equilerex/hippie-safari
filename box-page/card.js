// The routes of the box (docs/box-files-api.md)
export const PIECE_BYTES = 45 * 1436;  // Whole blocks of the web server on the box. It waits when the last one is not full
const TRIES = 15;

export class CardError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}

const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

export function joinPath(folder, name) {
  return folder === '/' ? `/${name}` : `${folder}/${name}`;
}
export const nameOf = (path) => path.slice(path.lastIndexOf('/') + 1);
export const folderOf = (path) => path.slice(0, path.lastIndexOf('/')) || '/';

// onOffline(true) while the Wi-Fi is gone and it tries again
export function connectCard({ base = '', onOffline = () => {}, pauseMs = 2000 } = {}) {
  async function answerOf(response) {
    if (response.ok) return response;
    const { error } = await response.json().catch(() => ({}));
    throw new CardError(response.status, error ?? `The box answered ${response.status}`);
  }

  // Only what can safely run twice may be tried again
  async function again(action) {
    for (let attempt = 1; ; attempt++) {
      try {
        const result = await action(attempt);
        onOffline(false);
        return result;
      } catch (error) {
        if (error instanceof CardError || attempt === TRIES) {
          onOffline(false);
          throw error instanceof CardError ? error : new CardError(0, 'The box does not answer. Are you still on its Wi-Fi?');
        }
        onOffline(true);
        await wait(pauseMs);
      }
    }
  }

  const get = (route, query = {}) => again(async () => {
    const response = await answerOf(await fetch(`${base}/files/${route}?${new URLSearchParams(query)}`, { signal: AbortSignal.timeout?.(30000) }));
    return { response, body: route === 'get' ? await response.arrayBuffer() : await response.json() };
  });

  async function post(route, values = {}) {
    let response;
    try {
      response = await fetch(`${base}/files/${route}`, { method: 'POST', body: new URLSearchParams(values) });
    } catch {
      throw new CardError(0, 'The box did not answer. Look at the folder before you try again.');
    }
    await answerOf(response);
  }

  async function read(path, onProgress = () => {}) {
    const pieces = [];
    let from = 0;
    let size = 0;
    do {
      const { response, body } = await get('get', { path, from });
      size = Number(response.headers.get('X-Size'));
      if (body.byteLength === 0 && from < size) throw new CardError(0, 'The card stopped in the middle of the file');
      pieces.push(body);
      from += body.byteLength;
      onProgress(size ? from / size : 1);
    } while (from < size);
    return new Blob(pieces);
  }

  // expected: size of the file when it was opened, so nothing written since then is lost
  async function write(path, blob, { replace = false, expected, onProgress = () => {} } = {}) {
    for (let attempt = 1; ; attempt++) {
      try {
        await sendPieces(blob, onProgress);
        break;
      } catch (error) {  // 500: the card missed a write and the box dropped the upload
        if (error.status !== 500 || attempt === 3) throw error;
        await wait(pauseMs);
      }
    }
    await post('commit', { path, size: blob.size, ...(replace && { replace: 1 }), ...(expected !== undefined && { expected }) });
  }

  async function sendPieces(blob, onProgress) {
    let offset = 0;
    do {
      offset = await again(async (attempt) => {
        if (attempt > 1) {  // Some of the last piece may have arrived
          const { uploadSize } = await (await answerOf(await fetch(`${base}/files/state`))).json();
          if (uploadSize > offset && uploadSize <= Math.min(blob.size, offset + PIECE_BYTES)) return uploadSize;
          if (uploadSize < offset) offset = 0;
        }
        const response = await fetch(`${base}/files/piece`, {
          method: 'PUT',
          headers: { 'X-Offset': offset, 'Content-Type': 'application/octet-stream' },
          body: blob.slice(offset, offset + PIECE_BYTES),
        });
        return (await (await answerOf(response)).json()).size;
      });
      onProgress(blob.size ? offset / blob.size : 1);
    } while (offset < blob.size);
  }

  // The box sends the compressed copy to phones, so the dashboard opens faster. It works without one.
  async function writeWithCopy(path, blob, options) {
    await write(path, blob, options);
    if (!/^\/logs\/[^/]+\.(html|js)$/i.test(path) || !globalThis.CompressionStream) return;
    const packed = await new Response(blob.stream().pipeThrough(new CompressionStream('gzip'))).blob();
    await write(`${path}.gz`, packed, { replace: true });
  }

  return {
    login: (password) => post('login', { password }),
    state: async () => (await get('state')).body,
    space: async () => (await get('space')).body,
    list: async (path) => (await get('list', { path })).body.sort((a, b) => b.folder - a.folder || a.name.localeCompare(b.name, 'en', { numeric: true })),
    size: async (path) => (await get('info', { path })).body.size,
    read,
    readText: async (path) => (await read(path)).text(),
    write: writeWithCopy,
    move: (from, to) => post('move', { from, to }),
    makeFolder: (path) => post('mkdir', { path }),
    toTrash: (path) => post('delete', { path }),
    purge: (path) => post('purge', { path }),
    restart: () => post('apply'),
    pause: () => post('pause'),
  };
}

// Old place of something in the trash, from the text of /card-changes.txt. Empty when unknown.
export function oldPlace(changes, trashPath) {
  const line = changes.split('\n').findLast((text) => text.split('\t')[1] === 'trash' && text.split('\t')[3] === trashPath);
  return line ? line.split('\t')[2] : '';
}

// Why the box would not play a clip in this folder. Empty when it does.
export function whyIgnored(folder) {
  const parts = folder.split('/').slice(1);
  if (parts[0] !== 'audio') return 'The box only plays clips under /audio.';
  if (parts[1] === 'types' && parts.length !== 4) return 'Clips of a button go into its default folder or a timed folder.';
  if (parts[1] === 'easter-egg' && parts.length !== 3 && parts.length !== 4) return 'Clips of an easter egg go into the folder of that egg.';
  if (parts[1] !== 'types' && parts[1] !== 'easter-egg') return 'The box only plays clips under types and easter-egg.';
  return '';
}

// The same rules as CardPath::isGoodNewPath, with a reason
export function nameProblem(name) {
  if (!name) return 'Give it a name.';
  if (/[\\/:*?"<>|\u0000-\u001f\u007f]/.test(name)) return 'These do not work in a name: \\ / : * ? " < > |';
  if (/^\s|[\s.]$/.test(name)) return 'A name cannot start with a space or end with a space or a dot.';
  if (new TextEncoder().encode(name).length > 90) return 'The name is too long.';
  return '';
}

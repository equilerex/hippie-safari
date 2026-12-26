// Like and dislike for the clip that plays or played last, with its rating.
// Every press is stored. The server counts people (one per browser) and taps.
// Votes go to the server only, never near the firmware.
const VISITOR_KEY = 'hippie.visitor';
const VOTES_KEY = 'hippie.votes';

// '/audio/easter-egg/HAMMER_SINGLE/The Jackhammer' -> 'Easter egg · Hammer single · The Jackhammer'
export function clipTitle(key) {
  const name = key.slice(key.lastIndexOf('/') + 1);
  const egg = /^\/audio\/easter-egg\/([^/]+)\//.exec(key)?.[1].toLowerCase().replaceAll('_', ' ');
  if (!egg) return name;
  const type = egg === 'sos morse' ? 'SOS morse' : egg[0].toUpperCase() + egg.slice(1);
  return `Easter egg \u00b7 ${type} \u00b7 ${name}`;
}

export const countText = (count) => (count
  ? `${count.people} · ${count.taps} ${count.taps === 1 ? 'tap' : 'taps'}`
  : '');

function read(key) {
  try {
    return localStorage.getItem(key);
  } catch {
    return null;
  }
}
function write(key, value) {
  try {
    localStorage.setItem(key, value);
  } catch {
    // Private mode: the vote is saved on the server, only the highlight is lost
  }
}

let visitor = '';
function visitorId() {
  visitor ||= read(VISITOR_KEY) ?? '';
  if (!/^[0-9a-f]{32}$/.test(visitor)) {
    // getRandomValues, unlike randomUUID, also works over plain http on the LAN
    visitor = Array.from(crypto.getRandomValues(new Uint8Array(16)), (b) => b.toString(16).padStart(2, '0')).join('');
    write(VISITOR_KEY, visitor);
  }
  return visitor;
}
function savedVotes() {
  try {
    return JSON.parse(read(VOTES_KEY)) ?? {};
  } catch {
    return {};
  }
}

export function createVotePanel({ endpoint, box, name, plays, buttons, showMessage, onFailed }) {
  const mine = savedVotes();  // Entries for removed clips stay: the file may return
  const ratings = new Map();  // clip key -> counts from the server
  let current = null;
  let pinned = null;
  let queue = Promise.resolve();  // One request at a time, so counts arrive in order

  // Without an endpoint the buttons are gone. With one, their space is kept.
  if (!endpoint) box.remove();

  function show() {
    box.hidden = !current;
    if (!current) return;
    name.textContent = current.name;
    const rating = ratings.get(current.key);
    plays.textContent = rating?.plays ? `${rating.plays} ${rating.plays === 1 ? 'play' : 'plays'}` : '';
    for (const button of buttons) {
      const { vote } = button.dataset;
      const count = rating?.[`${vote}s`];
      button.setAttribute('aria-pressed', String(mine[current.key] === vote));
      button.querySelector('.count').textContent = countText(count);
      button.setAttribute('aria-label', `${vote === 'like' ? 'Like' : 'Dislike'} ${current.name}`
        + (count ? `. ${count.people} people, ${count.taps} taps` : ''));
    }
  }

  async function request(url, options) {
    const response = await fetch(url, { ...options, cache: 'no-store', signal: AbortSignal.timeout(8000) });
    if (!response.ok) throw new Error(response.status === 404 ? 'gone' : 'failed');
    return response.json();
  }

  function fetchRating(clip) {
    queue = queue.then(async () => {
      try {
        ratings.set(clip.key, await request(`${endpoint}?clip=${encodeURIComponent(clip.key)}`));
        show();
      } catch (error) {
        if (error.message !== 'gone') onFailed?.();
      }
    });
  }

  function send(clip, vote) {
    queue = queue.then(async () => {
      try {
        ratings.set(clip.key, await request(endpoint, {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ clip: clip.key, hash: clip.hash, vote, visitor: visitorId() }),
        }));
        mine[clip.key] = vote;
        write(VOTES_KEY, JSON.stringify(mine));
        showMessage(`Saved your ${vote}: ${clip.name}`);
      } catch (error) {
        if (error.message !== 'gone') onFailed?.();
        showMessage(error.message === 'gone' ? 'That clip is no longer on the card.' : 'Vote not saved. Try again.');
      }
      show();
    });
  }

  for (const button of buttons) {
    // The target is fixed when the press starts, whatever starts playing meanwhile
    const pin = () => { pinned = current; };
    button.addEventListener('pointerdown', pin);
    button.addEventListener('keydown', (event) => {
      if (!event.repeat && (event.key === 'Enter' || event.key === ' ')) pin();
    });
    button.addEventListener('click', () => {
      const clip = pinned ?? current;
      pinned = null;
      if (clip && endpoint) send(clip, button.dataset.vote);
    });
  }

  return {
    setClip(clip) {
      current = clip;
      show();
      if (clip && endpoint) fetchRating(clip);
    },
  };
}

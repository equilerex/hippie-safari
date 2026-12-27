// Like and dislike for the clip that plays or played last, with its rating.
// Every press is stored. The server counts people (one per browser) and taps.
// Votes go to the server only, never near the firmware.
import { randomHex, readObject, readText, writeObject, writeText } from './storage.js?v=8301ecf3';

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

let visitor = '';
function visitorId() {
  visitor ||= readText(VISITOR_KEY) ?? '';
  if (!/^[0-9a-f]{32}$/.test(visitor)) {
    visitor = randomHex(16);
    writeText(VISITOR_KEY, visitor);
  }
  return visitor;
}

export function createVotePanel({ endpoint, box, name, plays, buttons, showMessage, onFailed }) {
  let mine = readObject(VOTES_KEY);  // Entries for removed clips stay: the file may return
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
    if (!response.ok) throw Object.assign(new Error(`Answered ${response.status}`), { isGone: response.status === 404 });
    return response.json();
  }

  function fetchRating(clip) {
    queue = queue.then(async () => {
      if (clip !== current) return;  // Pressed on meanwhile. A vote must not wait for these
      try {
        ratings.set(clip.key, await request(`${endpoint}?clip=${encodeURIComponent(clip.key)}`));
        show();
      } catch (error) {
        if (!error.isGone) onFailed?.();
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
        mine = { ...mine, ...readObject(VOTES_KEY), [clip.key]: vote };  // The Tracks page saves here too
        writeObject(VOTES_KEY, mine);
        showMessage(`Saved your ${vote}: ${clip.name}`);
      } catch (error) {
        if (!error.isGone) onFailed?.();
        showMessage(error.isGone ? 'That clip is no longer on the card.' : 'Vote not saved. Try again.');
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

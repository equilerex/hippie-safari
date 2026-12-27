// What the page of the web version does itself: sound, play again and votes, without a browser.
import assert from 'node:assert/strict';
import test from 'node:test';
import { createPlayer, REPLAY } from '../../../web/js/audio.js';
import { createPlayback } from '../../../web/js/playback.js';
import { createVotePanel } from '../../../web/js/votes.js';

const settle = () => new Promise((resolve) => setTimeout(resolve, 5));
const clip = (name) => ({ path: `/audio/types/01_a/default/${name}.wav`, url: `${name}.mp3`, sourceHash: name });

function openPlayback() {
  const page = { calls: [], shown: null, text: '', stopButton: {}, player: {} };
  page.playback = createPlayback({
    createPlayer: (hooks) => Object.assign(page.player, hooks, {
      play: (sound, id) => { page.calls.push(['play', sound.sourceHash, id]); hooks.onPlaying(true); },
      stop: () => { page.calls.push(['stop']); hooks.onPlaying(false); },
    }),
    stopButton: page.stopButton,
    showText: (...lines) => { page.text = lines.join(' ').trim(); },
    onClipChange: (now) => { page.shown = now?.name ?? null; },
    onFailed: () => page.calls.push(['failed']),
  });
  page.playback.attach({
    clipEnded: (id) => page.calls.push(['ended', id]), clipFailed: (id) => page.calls.push(['clipFailed', id]),
    showReplay: (name) => page.calls.push(['replay', name]), stop: () => page.calls.push(['firmware stop']),
  });
  // As the firmware does it: the clip is announced, then it sounds
  page.start = (name, id) => { page.playback.onClip(clip(name)); page.player.play(clip(name), id); };
  page.end = (id) => { page.player.onPlaying(false); page.player.onEnded(id); };
  page.fail = (id) => { page.player.onPlaying(false); page.player.onFailed(id, new Error('no')); };
  return page;
}

test('play again plays the clip whose name is shown, also after one that did not load', () => {
  const page = openPlayback();
  page.start('One', 1);
  page.end(1);
  page.start('Broken', 2);
  assert.equal(page.shown, 'Broken');
  page.fail(2);
  assert.equal(page.shown, 'One');
  page.calls.length = 0;
  page.playback.toggle();
  assert.deepEqual(page.calls, [['replay', 'One.wav'], ['play', 'One', REPLAY]]);
});

test('a replay that fails leaves the clip and tells the firmware nothing', () => {
  const page = openPlayback();
  page.start('One', 1);
  page.end(1);
  page.start('Two', 2);
  page.end(2);
  page.playback.onDisplay('Hippy Safari', '');
  page.playback.toggle();
  assert.equal(page.text, 'Again: Two');
  page.calls.length = 0;
  page.fail(REPLAY);
  assert.equal(page.shown, 'Two', 'votes would go to another clip');
  assert.equal(page.text, 'Hippy Safari');
  assert.deepEqual(page.calls, [['replay', ''], ['failed']]);
});

test('the button stops the firmware while it plays, and its own replay by itself', () => {
  const page = openPlayback();
  page.playback.toggle();
  assert.deepEqual(page.calls, []);
  page.start('One', 1);
  page.playback.toggle();
  assert.deepEqual(page.calls.at(-1), ['firmware stop']);
  page.end(1);
  page.playback.toggle();
  assert.match(page.stopButton.textContent, /Stop/);
  page.playback.toggle();
  assert.deepEqual(page.calls.at(-1), ['replay', '']);
  assert.match(page.stopButton.textContent, /Play again/);
});

test('the silence that unlocks the sound is not a clip that failed', (t) => {
  const listeners = {};
  t.after(() => { delete globalThis.Audio; });
  globalThis.Audio = class {
    addEventListener(type, run) { listeners[type] = run; }
    play() { return Promise.reject(new Error('blocked')); }
    pause() {}
  };
  const failed = [];
  const player = createPlayer({ onEnded: () => {}, onFailed: (id) => failed.push(id) });
  player.unlock();
  listeners.error();
  assert.deepEqual(failed, []);
});

function openVotes(t, answer) {
  const saved = new Map();
  const page = { saved, requests: [], messages: [] };
  const before = globalThis.fetch;
  globalThis.localStorage = { getItem: (key) => saved.get(key) ?? null, setItem: (key, value) => saved.set(key, value) };
  globalThis.fetch = async (url, options) => {
    page.requests.push(options.method ? JSON.parse(options.body).vote : decodeURIComponent(url.split('=')[1]));
    return answer(options);
  };
  t.after(() => { globalThis.fetch = before; delete globalThis.localStorage; });
  page.button = { dataset: { vote: 'like' }, on: {}, count: {}, setAttribute() {}, querySelector: () => page.button.count, addEventListener: (type, run) => { page.button.on[type] = run; } };
  page.panel = createVotePanel({
    endpoint: '/votes', box: {}, name: {}, plays: {}, buttons: [page.button],
    showMessage: (text) => page.messages.push(text), onFailed: () => {},
  });
  return page;
}
const counts = { likes: { people: 1, taps: 1 }, dislikes: { people: 0, taps: 0 }, plays: 1 };
const works = async () => ({ ok: true, json: async () => counts });

test('a vote keeps the ones another tab saved meanwhile', async (t) => {
  const page = openVotes(t, works);
  page.saved.set('hippie.votes', JSON.stringify({ other: 'dislike' }));
  page.panel.setClip({ key: 'one', hash: 'h', name: 'One' });
  page.button.on.click();
  await settle();
  assert.deepEqual(JSON.parse(page.saved.get('hippie.votes')), { other: 'dislike', one: 'like' });
});

test('a vote does not wait for the ratings of clips that were pressed away', async (t) => {
  const waiting = [];
  const page = openVotes(t, () => new Promise((resolve) => waiting.push(resolve)));
  for (const key of ['one', 'two', 'three', 'four']) {
    page.panel.setClip({ key, hash: 'h', name: key });
    await settle();
  }
  page.button.on.click();
  for (let i = 0; i < 4; i++) {
    waiting.shift()?.(await works());
    await settle();
  }
  assert.deepEqual(page.requests, ['one', 'four', 'like']);
});

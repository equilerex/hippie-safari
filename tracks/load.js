// Fills the page: the clips and their texts, then the votes and the notes.
import { markRaw } from 'vue'
import { readClips, readTexts } from './api.js?v=8301ecf3'
import { loadNotes } from './notes.js?v=8301ecf3'
import { play, state } from './state.js?v=8301ecf3'
import { refreshVotes } from './votes.js?v=8301ecf3'

function describe({ hash, keys, url }, texts) {
  const { title = keys[0].split('/').at(-1), voice = 'Other', group = '', text = '' } = texts[hash] ?? {}
  const track = { voice: voice || 'Other', file: url, made: 0, change: '', hash, keys }
  // The newest event comes last, its folder counts
  const card = { file: keys.at(-1).replace('/audio/', '') }
  return { name: hash, title, group, card, text, direction: '', voice: track.voice, tracks: [track], versions: [track] }
}
export async function start() {
  try {
    const [clips, texts] = await Promise.all([readClips(), readTexts()])
    const scripts = clips.map((clip) => describe(clip, texts))
    state.loaded = markRaw([...Map.groupBy(scripts, ({ voice }) => voice)].map(([document, own]) => ({ document, scripts: own.map((script) => ({ ...script, document })) })).sort((a, b) => b.scripts.length - a.scripts.length))
    if (!state.loaded.some(({ document }) => document === state.open)) state.open = state.loaded[0]?.document ?? ''
    const asked = new URLSearchParams(location.search).get('clip')
    // A clip that moved to another folder since is found by its file name
    const named = (end) => state.loaded.flatMap((one) => one.scripts).find(({ tracks }) => tracks[0].keys.some((key) => key.endsWith(end)))
    const wanted = asked && (named(`/audio/${asked}`) ?? named(`/${asked.split('/').at(-1)}`))
    if (wanted) { state.open = wanted.document; state.wanted = wanted.name; play(wanted.title, wanted.voice, wanted.tracks[0]) }
  } catch { state.error = 'The clips could not be loaded. Reload the page to try again.' }
  state.loading = false
  await Promise.all([refreshVotes(), loadNotes()])
}

// The published page's own state. It has the names that the shared components of app/ use, and only listening and voting.
import { computed, markRaw, reactive, watch } from 'vue'
import { canVote, readClips, readNotes, readStored, readTexts, readVotes, sendNote, sendVote, visitorId, writeStored } from './api.js'
import { validSpeed } from './config.js'
import { describeDocuments, groupByCardFolder } from './scripts.js'

const STORED = { open: 'listen.open', mine: 'hippie.votes', speed: 'hippie.speed', nextDelay: 'listen.next-delay', password: 'listen.notes-password', unsent: 'listen.unsent-notes' } // votes and speed belong to the page with the box too
// Seconds between the end of a track and the start of the next one. off: it stops after every track
export const NEXT_DELAYS = [{ seconds: 'off', name: 'Off' }, { seconds: 0, name: 'At once' }, ...[1, 2, 3, 5, 10].map((seconds) => ({ seconds, name: `After ${seconds} s` }))]
const NONE = { likes: { people: 0, taps: 0 }, dislikes: { people: 0, taps: 0 } }

export const state = reactive({
  loaded: [], // one entry per voice, in the shape of the workshop's documents
  loading: true,
  error: '',
  offline: '', // votes cannot be saved now
  canVote,
  open: readStored(STORED.open, ''),
  wanted: '', // hash of the clip that the address asks for with ?clip=types/<folder>/<mode>/<name>
  speed: validSpeed(readStored(STORED.speed, 1)),
  nextDelay: readStored(STORED.nextDelay, 2),
  noteClicks: 0, // goes up with every press on a Note button in the list, the player pauses then
  playing: null, // { title, voice, file, made, hash, keys }
  mine: readStored(STORED.mine, {}), // path of a clip on the box -> 'like' or 'dislike', the latest one
  canNote: false, // the password was right
  password: '',
  notes: {}, // hash of a clip -> { text, clip }, and while it is on its way { sent, failed }
  votes: {}, // hash of a clip -> { likes: { people, taps }, dislikes: { people, taps } }

  documents: computed(() => describeDocuments(state.loaded, {})),
  recordings: computed(() => state.loaded.flatMap(({ scripts }) => scripts.map(({ title, tracks }) => ({ ...tracks[0], title })))),
})
watch(() => state.speed, (speed) => writeStored(STORED.speed, speed))
watch(() => state.nextDelay, (seconds) => writeStored(STORED.nextDelay, seconds))
watch(() => state.open, (open) => writeStored(STORED.open, open))

export const countsOf = (hash) => state.votes[hash] ?? NONE
export const myVote = ({ keys }) => keys.map((key) => state.mine[key]).find(Boolean)

const visitor = visitorId()
const OFFLINE = 'Votes cannot be saved right now. The clips still play.'
let sending = Promise.resolve() // one at a time, so the last press is the last one saved
let waiting = 0

async function refreshVotes() {
  if (!canVote) return
  try { state.votes = await readVotes(); state.offline = '' } catch { state.offline = OFFLINE }
}
// Every press counts as a tap. The latest press is what the person thinks.
export function vote({ hash, keys }, choice) {
  waiting++
  sending = sending.then(async () => {
    try {
      await sendVote({ clip: keys[0], hash, vote: choice, visitor })
      // Read again first: the page with the box may be open too.
      state.mine = { ...readStored(STORED.mine, {}), ...Object.fromEntries(keys.map((key) => [key, choice])) }
      writeStored(STORED.mine, state.mine)
      if (--waiting === 0) await refreshVotes()
    } catch { waiting = Math.max(0, waiting - 1); state.offline = 'Your vote was not saved. Try again in a moment.' }
  })
}

const NO_NOTE = { text: '' }
export const noteOf = ({ hash }) => state.notes[hash] ?? NO_NOTE
// What has not arrived is kept in the browser, so a lost connection loses no text.
const keepUnsent = () => writeStored(STORED.unsent, Object.fromEntries(Object.entries(state.notes).filter(([, { sent }]) => sent === false)))
export function saveNote({ hash, keys }, text) {
  state.notes[hash] = { text, clip: keys[0], sent: false }
  keepUnsent()
  sending = sending.then(() => deliverNote(hash))
}
async function deliverNote(hash) {
  const { text, clip, sent = true } = state.notes[hash] ?? {}
  if (sent) return
  let failed = false
  try { await sendNote(state.password, { hash, clip, text }) } catch (error) { failed = true; if (error.status === 401) lockNotes() }
  if (state.notes[hash]?.text !== text) return // changed meanwhile, that one is next in line
  if (!failed && !text) delete state.notes[hash]
  else state.notes[hash] = { text, clip, sent: !failed, failed }
  keepUnsent()
}

// Turns the fields for the notes on. Returns what went wrong, or nothing.
export async function openNotes(password) {
  try { state.notes = { ...await readNotes(password), ...readStored(STORED.unsent, {}) } } catch (error) {
    if (error.status !== 401) return 'The notes cannot be reached right now. Try again in a moment.'
    lockNotes()
    return 'Wrong password.'
  }
  state.password = password
  state.canNote = true
  writeStored(STORED.password, password)
  Object.keys(state.notes).forEach((hash) => { sending = sending.then(() => deliverNote(hash)) })
}
export function lockNotes() {
  state.canNote = false
  state.password = ''
  writeStored(STORED.password, '')
}

export const play = (title, voice, track) => { state.playing = { ...track, title, voice } }
// The next one in the order of the list.
export function nextScript() {
  const scripts = state.documents.find(({ document }) => document === state.open)?.scripts ?? []
  const list = groupByCardFolder(scripts).flatMap(({ members }) => members)
  return list[list.findIndex(({ name }) => name === state.playing?.hash) + 1]
}
export function playNext() {
  const next = nextScript()
  if (next) play(next.title, next.voice, next.tracks[0])
}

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
  refreshVotes()
  const password = readStored(STORED.password, '')
  if (!canVote) return
  if (password && !await openNotes(password)) return
  try { state.notes = await readNotes() } catch { /* the votes tell that the server is away */ }
}

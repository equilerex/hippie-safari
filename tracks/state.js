// The published page's own state. It has the names that the shared components of app/ use, and only listening and voting.
import { computed, reactive, watch } from 'vue'
import { canVote, readStored, writeStored } from './api.js?v=8301ecf3'
import { validSpeed } from './config.js?v=8301ecf3'
import { describeDocuments } from './scripts.js?v=8301ecf3'

export const STORED = { open: 'listen.open', mine: 'hippie.votes', speed: 'hippie.speed', nextDelay: 'listen.next-delay', password: 'listen.notes-password', unsent: 'listen.unsent-notes' } // votes and speed belong to the page with the box too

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

export const play = (title, voice, track) => { state.playing = { ...track, title, voice } }

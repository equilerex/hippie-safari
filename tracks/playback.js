// Which track comes after this one, and when.
import { groupByCardFolder } from './scripts.js?v=8301ecf3'
import { play, state } from './state.js?v=8301ecf3'

// Seconds between the end of a track and the start of the next one. off: it stops after every track
export const NEXT_DELAYS = [{ seconds: 'off', name: 'Off' }, { seconds: 0, name: 'At once' }, ...[1, 2, 3, 5, 10].map((seconds) => ({ seconds, name: `After ${seconds} s` }))]

// In the order of the list the track is from, also while another voice is open.
export function nextScript() {
  const { voice, hash } = state.playing ?? {}
  const scripts = state.documents.find(({ document }) => document === voice)?.scripts ?? []
  const list = groupByCardFolder(scripts).flatMap(({ members }) => members)
  return list[list.findIndex(({ name }) => name === hash) + 1]
}
export function playNext() {
  const next = nextScript()
  if (next) play(next.title, next.voice, next.tracks[0])
}

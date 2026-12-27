// The clips and votes of the Hippie Safari site this page is part of. Nothing here can change a clip.
import config from '../config.js?v=8301ecf3'

async function request(url, options) {
  const response = await fetch(url, { cache: 'no-cache', signal: AbortSignal.timeout(15000), ...options })
  if (!response.ok) throw Object.assign(new Error(`Request failed (${response.status})`), { status: response.status })
  return response.json()
}

// Every published clip once: { hash, keys, url }. keys: its paths on the box, which is what votes are saved under.
export async function readClips() {
  const events = await request('../events.json')
  const lists = await Promise.all(events.map(({ id }) => request(`../generated/${id}.json`)))
  const clips = new Map()
  for (const { path, url, sourceHash } of lists.flatMap((list) => list.clips)) {
    const key = path.replace(/\.(wav|mp3)$/i, '')
    const clip = clips.get(sourceHash) ?? { hash: sourceHash, keys: [], url: `../${url}` }
    if (!clip.keys.includes(key)) clip.keys.push(key)
    clips.set(sourceHash, clip)
  }
  return [...clips.values()]
}
export const readTexts = () => request('texts.json')
export const canVote = Boolean(config.api)
export const readVotes = async () => (await request(`${config.api}recordings`, { cache: 'no-store' })).recordings
export const sendVote = (vote) => request(`${config.api}votes`, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(vote) })

// Everybody reads the notes, only the password writes. An empty text removes the note.
const withPassword = (password) => password ? { 'x-notes-password': password } : {}
export const readNotes = async (password) => (await request(`${config.api}notes`, { cache: 'no-store', headers: withPassword(password) })).notes
export const sendNote = (password, note) => request(`${config.api}notes`, { method: 'POST', headers: { 'content-type': 'application/json', ...withPassword(password) }, body: JSON.stringify(note) })

export const audioUrl = ({ file }) => file

export function readStored(key, fallback) {
  try { return JSON.parse(localStorage.getItem(key)) ?? fallback } catch { return fallback }
}
export function writeStored(key, value) {
  try { localStorage.setItem(key, JSON.stringify(value)) } catch { /* the page works without it */ }
}
// The same visitor as on the page with the box, so one person counts once. Stored as plain text there.
export function visitorId() {
  let visitor = ''
  try { visitor = localStorage.getItem('hippie.visitor') ?? '' } catch { /* private window */ }
  if (!/^[0-9a-f]{32}$/.test(visitor)) {
    visitor = Array.from(crypto.getRandomValues(new Uint8Array(16)), (byte) => byte.toString(16).padStart(2, '0')).join('')
    try { localStorage.setItem('hippie.visitor', visitor) } catch { /* private window */ }
  }
  return visitor
}

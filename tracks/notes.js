// Remarks about clips. Everybody reads them, writing needs the password.
import { canVote, readNotes, readStored, sendNote, writeStored } from './api.js?v=8301ecf3'
import { state, STORED } from './state.js?v=8301ecf3'

const NO_NOTE = { text: '' }
let sending = Promise.resolve() // one at a time, so the last text is the last one saved

export const noteOf = ({ hash }) => state.notes[hash] ?? NO_NOTE
// What has not arrived is kept in the browser, so a lost connection loses no text.
const keepUnsent = () => writeStored(STORED.unsent, Object.fromEntries(Object.entries(state.notes).filter(([, { sent }]) => sent === false)))
export function saveNote({ hash, keys }, text) {
  state.notes[hash] = { text, clip: keys[0], sent: false }
  keepUnsent()
  sendUnsent()
}
// Also the ones that failed before
const sendUnsent = () => Object.keys(state.notes).forEach((hash) => { sending = sending.then(() => deliverNote(hash)) })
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
  sendUnsent()
}
export function lockNotes() {
  state.canNote = false
  state.password = ''
  writeStored(STORED.password, '')
}

// For everybody. With the password of the last visit they can be changed at once.
export async function loadNotes() {
  if (!canVote) return
  const password = readStored(STORED.password, '')
  if (password && !await openNotes(password)) return
  try { state.notes = await readNotes() } catch { /* the votes tell that the server is away */ }
}

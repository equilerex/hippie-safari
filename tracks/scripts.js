// What the page works out from the library and the run. No Vue and no requests here, src/page-scripts.test.js tests it.
const keyOf = ({ document, name }) => `${document}/${name}`
const RUN_ORDER = ['making', 'waiting', 'failed', 'done']

// A track finished in this run shows before the list is read again.
// readAt: when the list was read. What was finished before that is in the list, or was deleted since.
function withFresh(tracks, items, readAt) {
  const fresh = items.filter(({ track }) => track?.made > readAt).map(({ voice, track }) => ({ voice, ...track }))
  return [...tracks.filter(({ voice }) => !fresh.some((track) => track.voice === voice)), ...fresh]
}

// Adds to every script what the page needs to know about it:
// recorded: it has a track in its own voice. made: that track speaks the words of now.
// missing: it can be made, and is not recorded. Another voice picked for one run changes none of this.
// state: a key of STATE_NAMES. problem: why it failed, or why the checks doubt it.
export function describeDocuments(documents, { items = [], running = false, review = [], readAt = 0 }) {
  const inRun = Map.groupBy(items, keyOf)
  const doubts = new Map(review.map((entry) => [keyOf(entry), entry.problem]))
  return documents.map((document) => {
    const scripts = document.scripts.map((script) => {
      const key = keyOf({ document: document.document, name: script.name })
      const own = inRun.get(key) ?? []
      const tracks = running ? withFresh(script.tracks, own, readAt) : script.tracks
      const inVoice = tracks.filter(({ voice }) => voice === script.voice)
      const recorded = inVoice.length > 0
      const missing = !recorded && Boolean(script.voice) && !script.cutOff
      const made = inVoice.some(({ change }) => change !== 'words')
      const inRunAs = RUN_ORDER.find((state) => own.some((item) => item.state === state))
      const state = script.cutOff ? 'cutOff'
        : running && ['making', 'waiting'].includes(inRunAs) ? inRunAs
        : inRunAs === 'failed' ? 'failed'
        : doubts.has(key) ? 'review'
        : made ? 'done' : recorded ? 'older' : 'none'
      const problem = own.find(({ error }) => error)?.error ?? doubts.get(key)
      return { ...script, document: document.document, tracks, missing, recorded, made, state, problem }
    })
    return { ...document, scripts, recorded: scripts.filter((script) => script.recorded).length }
  })
}

// Scripts in the order of the card: the button folders 01, 02, 03, then the easter eggs by name, then what has no folder.
// A clip that was moved by hand counts where it is now. groups: what the document calls them.
const KINDS = ['types', 'easter-egg', '']
export function groupByCardFolder(scripts) {
  const placeOf = ({ card, group }) => {
    const [kind, name] = (card?.file ?? card?.folder ?? '').split('/')
    return KINDS.includes(kind) && name ? { kind, name } : { kind: '', name: group || 'No folder on the card' }
  }
  const byFolder = Map.groupBy(scripts, (script) => Object.values(placeOf(script)).join('/'))
  return [...byFolder].map(([key, members]) => ({ key, ...placeOf(members[0]), members, groups: [...new Set(members.map(({ group }) => group).filter(Boolean))] }))
    .sort((a, b) => KINDS.indexOf(a.kind) - KINDS.indexOf(b.kind) || (a.kind ? a.name.localeCompare(b.name, 'en', { numeric: true }) : 0))
}

const oneLine = (text) => text.replace(/\s+/g, ' ').trim()

// Texts with more than one recording: the same script in two documents, or one script in several voices. The newest recording comes first.
// Clips that are only on the card are left out: this view deletes recordings, and those live in output/.
// key changes when a recording is added or made again, so what the user said about the old ones no longer counts.
export function findVariants(documents) {
  const groups = Map.groupBy(documents.flatMap(({ scripts }) => scripts), ({ name, text }) => `${name}\n${oneLine(text)}`)
  return [...groups.values()].flatMap((scripts) => {
    const recordings = scripts.flatMap(({ document, name, voice, versions }) => versions.filter((version) => version.document === document && !version.onCard)
      .map((version) => ({ ...version, name, inOwnVoice: version.voice === voice }))).sort((a, b) => b.made - a.made)
    if (recordings.length < 2) return []
    const [{ name, title, direction, text }] = scripts
    return [{ key: recordings.map(({ file, made }) => `${file}@${Math.round(made)}`).join('|'), name, title, direction, text, recordings, documents: [...new Set(recordings.map(({ document }) => document))].sort().join(' and ') }]
  })
}

const duration = (seconds) => seconds < 90 ? `${Math.round(seconds)} s` : `${Math.round(seconds / 60)} min`
export const clock = (seconds) => `${Math.floor(seconds / 60)}:${String(Math.floor(seconds % 60)).padStart(2, '0')}`

// The run that is going, or the last one. What is being made comes first. Null when there was none.
export function summarizeRun(job, now) {
  const items = Object.values(job.items ?? {})
  if (!items.length) return null
  const running = job.state === 'running'
  const count = (state) => items.filter((item) => item.state === state).length
  const [done, failed] = [count('done'), count('failed')]
  const left = items.length - done - failed
  const seconds = Math.max(0, (now - job.started) / 1000)
  const parts = [`${done} of ${items.length} made`]
  if (failed) parts.push(`${failed} failed`)
  if (!running && left) parts.push(`${left} not made`)
  if (running && done && left) parts.push(`about ${duration(seconds / done * left)} left`)
  return {
    running, total: items.length, finished: done + failed, summary: parts.join(', '), time: clock(seconds),
    step: job.label ? `${job.label}${job.total ? `, ${job.done} of ${job.total}` : ''}` : '',
    items: items.sort((a, b) => RUN_ORDER.indexOf(a.state) - RUN_ORDER.indexOf(b.state)),
  }
}

// A name for a copy of a script that no other script has yet.
export function freeName(title, documents) {
  const used = new Set(documents.flatMap(({ scripts }) => scripts.map(({ name }) => name.toLowerCase())))
  const base = title.replace(/ v\d+$/, '')
  let version = 2
  while (used.has(`${base} v${version}`.toLowerCase())) version++
  return `${base} v${version}`
}

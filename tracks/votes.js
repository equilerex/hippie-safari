// Like and dislike. The page with the box saves the same way, under the same names in the browser.
import { canVote, readStored, readVotes, sendVote, visitorId, writeStored } from './api.js?v=8301ecf3'
import { state, STORED } from './state.js?v=8301ecf3'

const NONE = { likes: { people: 0, taps: 0 }, dislikes: { people: 0, taps: 0 } }
export const countsOf = (hash) => state.votes[hash] ?? NONE
export const myVote = ({ keys }) => keys.map((key) => state.mine[key]).find(Boolean)

const visitor = visitorId()
const OFFLINE = 'Votes cannot be saved right now. The clips still play.'
let sending = Promise.resolve() // one at a time, so the last press is the last one saved
let waiting = 0

export async function refreshVotes() {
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

import { state } from '../state.js?v=8301ecf3'
import { countsOf, myVote, vote } from '../votes.js?v=8301ecf3'

const CHOICES = [{ id: 'like', name: 'Like', count: 'likes' }, { id: 'dislike', name: 'Dislike', count: 'dislikes' }]

// Counts read like on the page with the box: people · taps. Pressing again adds a tap.
export default {
  props: ['track', 'title'],
  data: () => ({ choices: CHOICES, state }),
  computed: {
    mine() { return myVote(this.track) },
    counts() { return countsOf(this.track.hash) },
  },
  methods: {
    vote,
    shown: ({ people, taps }) => taps > people ? `${people} · ${taps} taps` : `${people}`,
  },
  template: /* html */ `
  <span v-if="state.canVote" class="votes" role="group" :aria-label="'Votes for ' + title">
    <button v-for="{ id, name, count } in choices" :key="id" type="button" class="votes__key" :class="'votes__key--' + id" :aria-pressed="mine === id" :aria-label="name + ' ' + title + '. ' + counts[count].people + ' people, ' + counts[count].taps + ' taps'" :title="name" @click="vote(track, id)">
      <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M2 21h4V9H2v12Zm20-11a2 2 0 0 0-2-2h-6.3l1-4.6v-.3a1.5 1.5 0 0 0-.4-1L13.2 1 6.6 7.6A2 2 0 0 0 6 9v10a2 2 0 0 0 2 2h9a2 2 0 0 0 1.8-1.2l3-7.1a2 2 0 0 0 .2-.7v-2Z"/></svg>{{ shown(counts[count]) }}
    </button>
  </span>`,
}

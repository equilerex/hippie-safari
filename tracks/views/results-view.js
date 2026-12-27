// What everybody voted, so it is clear what to remove and what to keep.
import { state } from '../state.js?v=8301ecf3'
import { countsOf } from '../votes.js?v=8301ecf3'

const ORDERS = [{ id: 'remove', name: 'Most disliked', sign: 1 }, { id: 'keep', name: 'Most liked', sign: -1 }]

export default {
  data: () => ({ state, orders: ORDERS, order: 'remove', search: '' }),
  computed: {
    rows() {
      const { sign } = ORDERS.find(({ id }) => id === this.order)
      const wanted = this.search.trim().toLowerCase()
      return state.recordings.map((recording) => {
        const { likes, dislikes } = countsOf(recording.hash)
        return { ...recording, votes: likes.taps + dislikes.taps, people: likes.people - dislikes.people, taps: likes.taps - dislikes.taps }
      })
        .filter(({ votes, title, voice }) => votes > 0 && `${title} ${voice}`.toLowerCase().includes(wanted))
        .sort((a, b) => sign * (a.people - b.people || a.taps - b.taps) || b.votes - a.votes)
    },
  },
  template: /* html */ `
  <div class="view view--single">
    <section class="panel variants" aria-label="Results">
      <header class="panel__head">
        <div class="segments" role="group" aria-label="Order"><button v-for="{ id, name } in orders" :key="id" type="button" :aria-pressed="order === id" @click="order = id">{{ name }}</button></div>
        <input v-model="search" class="scripts__search" type="search" placeholder="Find a title or voice" aria-label="Find a title or voice">
      </header>
      <ul class="scripts__list">
        <li v-for="recording in rows" :key="recording.hash" class="script script__row">
          <play-button :track="recording" :title="recording.title" :voice="recording.voice" />
          <span class="row__name">{{ recording.title }}</span>
          <vote-buttons :track="recording" :title="recording.title" />
        </li>
        <li v-if="!rows.length" class="empty">{{ search ? 'No voted track has this in it.' : 'No votes yet. Listen under Scripts and like or dislike a track.' }}</li>
      </ul>
    </section>
  </div>`,
}

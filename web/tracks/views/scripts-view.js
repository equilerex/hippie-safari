// Listen to one voice and vote.
import DocumentList from '../components/document-list.js'
import { nextTick } from 'vue'
import { groupByCardFolder } from '../scripts.js'
import { myVote, state } from '../state.js'

const voteOn = ({ tracks }) => tracks.map(myVote)
const FILTERS = [
  { id: 'all', name: 'All', fits: () => true },
  { id: 'open', name: 'Not voted', fits: (script) => voteOn(script).includes(undefined) },
  { id: 'like', name: 'Liked', fits: (script) => voteOn(script).includes('like') },
  { id: 'dislike', name: 'Disliked', fits: (script) => voteOn(script).includes('dislike') },
]

export default {
  components: { DocumentList },
  data: () => ({ state, search: '', filter: 'all', expanded: '' }),
  computed: {
    document() { return state.documents.find(({ document }) => document === state.open) },
    scripts() { return this.document?.scripts ?? [] },
    filters() { return FILTERS.map((filter) => ({ ...filter, count: this.scripts.filter(filter.fits).length })) },
    shown() {
      const wanted = this.search.trim().toLowerCase()
      const { fits } = FILTERS.find(({ id }) => id === this.filter)
      return this.scripts.filter((script) => fits(script) && script.title.toLowerCase().includes(wanted))
    },
    groups() { return groupByCardFolder(this.shown) },
  },
  watch: { 'state.open'() { this.search = ''; this.filter = 'all'; this.expanded = ''; this.$refs.list?.scrollTo(0, 0) } },
  async mounted() {
    if (!state.wanted) return
    this.expanded = state.wanted
    await nextTick()
    document.getElementById(`clip-${state.wanted}`)?.scrollIntoView({ block: 'center' })
  },
  template: /* html */ `
  <div class="view view--with-rail">
    <document-list title="Voices" find="Find a voice" />
    <div v-if="document" class="work">
      <header class="work__head"><div><h2 class="work__name">{{ document.document }}</h2><p class="soft">{{ scripts.length }} tracks</p></div></header>
      <section class="panel scripts" aria-label="Scripts">
        <header class="panel__head">
          <div class="segments" role="group" aria-label="Show">
            <button v-for="{ id, name, count } in filters" :key="id" type="button" :aria-pressed="filter === id" @click="filter = id">{{ name }} <span class="count">{{ count }}</span></button>
          </div>
          <input v-model="search" class="scripts__search" type="search" placeholder="Find a title" aria-label="Find a title">
        </header>
        <div ref="list" class="scripts__list">
          <section v-for="{ key, kind, name, groups: named, members } in groups" :key="key" class="folder" :class="{ 'folder--egg': kind === 'easter-egg', 'folder--none': !kind }">
            <h3 class="group">{{ name }}<span class="group__named">{{ named.filter((group) => group !== name).join(', ') }}</span><span class="count">{{ members.length }}</span></h3>
            <ul>
              <li v-for="script in members" :id="'clip-' + script.name" :key="script.name" class="script" :class="{ 'is-open': expanded === script.name }">
                <div class="script__row">
                  <button type="button" class="script__title" :aria-expanded="expanded === script.name" @click="expanded = expanded === script.name ? '' : script.name">{{ script.title }}</button>
                  <span class="script__actions">
                    <span v-for="track in script.tracks" :key="track.hash" class="take">
                      <play-button :track="track" :title="script.title" :voice="track.voice" /><vote-buttons :track="track" :title="script.title" />
                    </span>
                  </span>
                </div>
                <div v-if="expanded === script.name" class="script__detail">
                  <p class="script__text">{{ script.text || 'The text of this clip is not known.' }}</p>
                </div>
              </li>
            </ul>
          </section>
          <p v-if="!shown.length" class="empty">{{ search ? 'No title has this in it.' : 'Nothing here. Every track of this voice is under All.' }}</p>
        </div>
      </section>
    </div>
  </div>`,
}

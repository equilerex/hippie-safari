import { createApp } from 'vue'
import NextDelay from './components/next-delay.js?v=8301ecf3'
import NotesLogin from './components/notes-login.js?v=8301ecf3'
import PanelBox from './components/panel-box.js?v=8301ecf3'
import PlayButton from './components/play-button.js?v=8301ecf3'
import PlayerDeck from './components/listen-deck.js?v=8301ecf3'
import SpeedSlider from './components/speed-slider.js?v=8301ecf3'
import StatusLight from './components/status-light.js?v=8301ecf3'
import VoteButtons from './components/vote-buttons.js?v=8301ecf3'
import { start } from './load.js?v=8301ecf3'
import { state } from './state.js?v=8301ecf3'
import ResultsView from './views/results-view.js?v=8301ecf3'
import ScriptsView from './views/scripts-view.js?v=8301ecf3'
import { myVote } from './votes.js?v=8301ecf3'

// A new view needs a line here. Its id is the address after #.
const views = [
  { id: 'scripts', name: 'Scripts', component: ScriptsView },
  { id: 'results', name: 'Results', component: ResultsView },
]
const viewInAddress = () => views.find(({ id }) => id === location.hash.slice(1))?.id ?? views[0].id

const app = createApp({
  components: { NextDelay, NotesLogin, PlayerDeck, SpeedSlider },
  data: () => ({ state, view: viewInAddress() }),
  computed: { voted() { return state.recordings.filter(myVote).length } },
  created() {
    this.views = views
    window.addEventListener('hashchange', () => { this.view = viewInAddress() })
    start()
  },
  template: /* html */ `
  <header class="hud">
    <h1 class="hud__name">Hippie Safari tracks</h1>
    <speed-slider />
    <next-delay />
    <nav class="hud__nav" aria-label="Views">
      <a v-for="{ id, name } in views" :key="id" class="key key--small" :href="'#' + id" :aria-current="view === id ? 'page' : undefined">
        <status-light :state="view === id ? 'making-steady' : 'none'" />{{ name }}
      </a>
    </nav>
    <notes-login v-if="state.canVote" />
    <p class="hud__run"><a href="../index.html">Play the box</a><a href="https://github.com/equilerex/hippie-safari">GitHub</a>You voted on {{ voted }} of {{ state.recordings.length }}</p>
  </header>
  <div class="notices">
    <p v-if="state.error" class="notice notice--bad" role="alert">{{ state.error }}</p>
    <p v-if="state.offline" class="notice" role="status">{{ state.offline }}</p>
  </div>
  <main><p v-if="state.loading" class="empty">Loading the clips</p><component :is="component" v-for="{ id, component } in views" v-else v-show="view === id" :key="id" /></main>
  <player-deck />`,
})
Object.entries({ StatusLight, PanelBox, PlayButton, VoteButtons }).forEach(([name, component]) => app.component(name, component))
app.mount('#app')

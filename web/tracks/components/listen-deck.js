import { audioUrl } from '../api.js'
import { playNext, state } from '../state.js'

export default {
  data: () => ({ state }),
  watch: {
    'state.playing': {
      flush: 'post', // the player is on the page only after the first track was chosen
      handler() {
        this.$refs.audio.src = audioUrl(state.playing)
        this.$refs.audio.play().catch(() => {}) // failed() tells why
      },
    },
  },
  methods: { playNext, failed() { state.error = `"${state.playing.title}" could not be played. Reload the page and try again.` } },
  template: /* html */ `
  <footer v-if="state.playing" class="deck">
    <div class="deck__track"><strong>{{ state.playing.title }}</strong><span class="soft">{{ state.playing.voice }}</span></div>
    <audio ref="audio" controls @error="failed"></audio>
    <div class="deck__end"><vote-buttons :track="state.playing" :title="state.playing.title" /><button type="button" class="key key--small" @click="playNext">Next</button></div>
  </footer>`,
}

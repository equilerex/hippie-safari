import { audioUrl } from '../api.js'
import { noteOf, playNext, state } from '../state.js'
import { applySpeed, keepSpeed } from './speed-slider.js'
import NoteField from './note-field.js'

export default {
  components: { NoteField },
  data: () => ({ state, noting: false }),
  watch: {
    'state.speed'() { applySpeed(this.$refs.audio) },
    'state.playing': {
      flush: 'post', // the player is on the page only after the first track was chosen
      handler() {
        this.$refs.audio.src = audioUrl(state.playing)
        applySpeed(this.$refs.audio)
        this.$refs.audio.play().catch(() => {}) // failed() tells why
      },
    },
  },
  methods: { applySpeed, keepSpeed, noteOf, playNext, failed() { state.error = `"${state.playing.title}" could not be played. Reload the page and try again.` } },
  template: /* html */ `
  <footer v-if="state.playing" class="deck">
    <div class="deck__track"><strong>{{ state.playing.title }}</strong><span class="soft">{{ state.playing.voice }}</span></div>
    <audio ref="audio" controls @loadedmetadata="applySpeed($refs.audio)" @ratechange="keepSpeed($refs.audio)" @error="failed"></audio>
    <div class="deck__end"><vote-buttons :track="state.playing" :title="state.playing.title" /><button v-if="state.canNote" type="button" class="key key--small" :aria-expanded="noting" @click="noting = !noting">Note</button><button type="button" class="key key--small" @click="playNext">Next</button></div>
    <p v-if="!(noting && state.canNote) && noteOf(state.playing).text" class="script__own-note">{{ noteOf(state.playing).text }}</p>
    <note-field v-if="noting && state.canNote" :key="state.playing.hash" :track="state.playing" :title="state.playing.title" />
  </footer>`,
}

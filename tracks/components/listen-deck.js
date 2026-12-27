import { audioUrl } from '../api.js?v=8301ecf3'
import { noteOf } from '../notes.js?v=8301ecf3'
import { nextScript, playNext } from '../playback.js?v=8301ecf3'
import { state } from '../state.js?v=8301ecf3'
import { applySpeed, keepSpeed } from './speed-slider.js?v=8301ecf3'
import NoteField from './note-field.js?v=8301ecf3'

const isWriting = () => Boolean(document.activeElement?.closest('.note-field'))

export default {
  components: { NoteField },
  data: () => ({ state, noting: false, secondsLeft: null }), // secondsLeft: until the next track starts by itself
  watch: {
    'state.speed'() { applySpeed(this.$refs.audio) },
    'state.nextDelay'() { this.stay() },
    'state.noteClicks'() { this.pause() },
    'state.playing': {
      flush: 'post', // the player is on the page only after the first track was chosen
      handler() {
        this.stay()
        this.noting = false
        this.$refs.audio.src = audioUrl(state.playing)
        applySpeed(this.$refs.audio)
        this.$refs.audio.play().catch(() => {}) // failed() tells why
      },
    },
  },
  beforeUnmount() { this.stay() },
  methods: {
    applySpeed, keepSpeed, noteOf, playNext,
    failed() { state.error = `"${state.playing.title}" could not be played. Reload the page and try again.` },
    pause() {
      this.stay()
      this.$refs.audio?.pause()
    },
    stay() {
      clearInterval(this.timer)
      this.secondsLeft = null
    },
    ended() {
      this.stay()
      if (state.nextDelay === 'off' || this.noting || isWriting() || !nextScript()) return
      this.secondsLeft = state.nextDelay
      if (!this.secondsLeft) return playNext()
      this.timer = setInterval(() => {
        if (isWriting()) return this.stay()
        if (--this.secondsLeft <= 0) playNext()
      }, 1000)
    },
    // Opening the note stops the track, closing it carries on from there
    toggleNote() {
      const { audio } = this.$refs
      this.noting = !this.noting
      if (this.noting) {
        this.carryOn = !audio.paused || this.secondsLeft !== null
        this.pause()
      } else if (!this.carryOn) return
      else if (audio.ended) this.$nextTick(this.ended) // the field is gone by then, so nobody is writing
      else if (audio.paused) audio.play().catch(() => {})
    },
  },
  template: /* html */ `
  <footer v-if="state.playing" class="deck">
    <div class="deck__track"><strong>{{ state.playing.title }}</strong><span class="soft">{{ state.playing.voice }}</span></div>
    <audio ref="audio" controls @loadedmetadata="applySpeed($refs.audio)" @ratechange="keepSpeed($refs.audio)" @play="stay" @ended="ended" @error="failed"></audio>
    <div class="deck__end">
      <vote-buttons :track="state.playing" :title="state.playing.title" />
      <button v-if="state.canNote" type="button" class="key key--small" :aria-expanded="noting" @click="toggleNote">Note</button>
      <button v-if="secondsLeft !== null" type="button" class="key key--small" @click="stay">Stop</button>
      <button type="button" class="key key--small" @click="playNext">{{ secondsLeft === null ? 'Next' : 'Next in ' + secondsLeft }}</button>
    </div>
    <p v-if="!(noting && state.canNote) && noteOf(state.playing).text" class="script__own-note">{{ noteOf(state.playing).text }}</p>
    <note-field v-if="noting && state.canNote" :key="state.playing.hash" :track="state.playing" :title="state.playing.title" />
  </footer>`,
}

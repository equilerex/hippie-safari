import { play, state } from '../state.js?v=8301ecf3'

// Plays one recording in the player at the bottom of the page.
export default {
  props: ['track', 'title', 'voice'],
  computed: { isPlaying() { return state.playing?.file === this.track.file && state.playing.made === this.track.made } },
  methods: { play },
  template: /* html */ `
  <button type="button" class="play" :class="{ 'is-playing': isPlaying }" :aria-label="'Play ' + title + ', ' + voice" @click="play(title, voice, track)">
    <svg viewBox="0 0 10 10" aria-hidden="true"><path d="M2 1 9 5 2 9Z"/></svg><slot>{{ voice }}</slot>
  </button>`,
}

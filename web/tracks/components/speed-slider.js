import { SPEED } from '../config.js'
import { state } from '../state.js'

// How fast recordings play here. The files stay as they are, and the browser keeps the pitch.
export default {
  data: () => ({ state, limits: SPEED }),
  template: /* html */ `
  <label class="speed">Speed
    <input v-model.number="state.speed" type="range" :min="limits.min" :max="limits.max" :step="limits.step"><output>{{ state.speed }}x</output>
  </label>`,
}

// audio: the element that plays. Call it after a new source is set too, a load resets the rate.
export function applySpeed(audio) {
  if (!audio) return
  audio.defaultPlaybackRate = state.speed
  audio.playbackRate = state.speed
}

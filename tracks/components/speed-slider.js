import { SPEED, validSpeed } from '../config.js?v=8301ecf3'
import { state } from '../state.js?v=8301ecf3'

// How fast recordings play here. The files stay as they are, and the browser keeps the pitch.
export default {
  data: () => ({ state, limits: SPEED }),
  computed: { filled() { return `${100 * (state.speed - SPEED.min) / (SPEED.max - SPEED.min)}%` } },
  template: /* html */ `
  <label class="speed"><span class="speed__name">Speed <output>{{ state.speed }}x</output></span>
    <input v-model.number="state.speed" type="range" :min="limits.min" :max="limits.max" :step="limits.step" :style="{ '--filled': filled }">
  </label>`,
}

// audio: the element that plays. Call it after a new source is set too, a load resets the rate.
export function applySpeed(audio) {
  if (!audio) return
  audio.defaultPlaybackRate = state.speed
  audio.playbackRate = state.speed
}

// The player of the browser has a speed menu of its own. What is chosen there counts for the next tracks too.
export function keepSpeed(audio) {
  state.speed = validSpeed(audio.playbackRate)
}

import { NEXT_DELAYS } from '../playback.js'
import { state } from '../state.js'

// How long the player waits before it starts the next track by itself.
export default {
  data: () => ({ state, delays: NEXT_DELAYS }),
  template: /* html */ `
  <label class="next-delay"><span>Next track</span>
    <select v-model="state.nextDelay"><option v-for="{ seconds, name } in delays" :key="name" :value="seconds">{{ name }}</option></select>
  </label>`,
}

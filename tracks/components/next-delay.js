import { NEXT_DELAYS } from '../playback.js?v=8301ecf3'
import { state } from '../state.js?v=8301ecf3'

// How long the player waits before it starts the next track by itself.
export default {
  data: () => ({ state, delays: NEXT_DELAYS }),
  template: /* html */ `
  <label class="next-delay"><span>Next track</span>
    <select v-model="state.nextDelay"><option v-for="{ seconds, name } in delays" :key="name" :value="seconds">{{ name }}</option></select>
  </label>`,
}

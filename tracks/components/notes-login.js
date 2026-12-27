import { lockNotes, openNotes } from '../notes.js?v=8301ecf3'
import { state } from '../state.js?v=8301ecf3'

// Notes are for the people who sort the clips. The password is the one of the files page of the box.
export default {
  data: () => ({ state, asking: false, password: '', problem: '', busy: false }),
  methods: {
    lockNotes,
    async ask() { this.asking = true; await this.$nextTick(); this.$refs.field.focus() },
    async open() {
      this.busy = true
      this.problem = await openNotes(this.password) ?? ''
      this.busy = false
      if (!this.problem) { this.asking = false; this.password = '' }
    },
  },
  template: /* html */ `
  <button v-if="state.canNote" type="button" class="link" @click="lockNotes">Stop writing notes</button>
  <form v-else-if="asking" class="notes-login" @submit.prevent="open">
    <input ref="field" v-model="password" type="password" autocomplete="current-password" required placeholder="Password" aria-label="Password for the notes">
    <button type="submit" class="key key--small" :disabled="busy">Write notes</button>
    <span v-if="problem" class="notes-login__problem" role="alert">{{ problem }}</span>
  </form>
  <button v-else type="button" class="link" @click="ask">Write notes</button>`,
}

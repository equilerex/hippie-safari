import { noteOf, saveNote } from '../notes.js?v=8301ecf3'

const SAVE_AFTER = 1500 // after the last key

// A remark about a clip, for whoever sorts them later. Saves by itself.
export default {
  props: ['track', 'title'],
  data() { return { text: noteOf(this.track).text } },
  computed: {
    saved() { return noteOf(this.track) },
    status() { return this.text.trim() !== this.saved.text ? '' : this.saved.failed ? 'Not sent yet, it is kept here' : this.saved.sent === false ? 'Saving' : this.saved.text ? 'Saved' : '' },
  },
  // Also typed in the other field for this clip, in the list or at the player
  watch: { 'saved.text'(text) { if (document.activeElement !== this.$refs.field) this.text = text } },
  mounted() { if (!this.text) this.$refs.field.focus({ preventScroll: true }) },
  beforeUnmount() { this.save() },
  methods: {
    typed() {
      clearTimeout(this.timer)
      this.timer = setTimeout(this.save, SAVE_AFTER)
    },
    save() {
      clearTimeout(this.timer)
      if (this.text.trim() !== this.saved.text) saveNote(this.track, this.text.trim())
    },
  },
  template: /* html */ `
  <label class="field note-field"><span>Note <span class="soft" role="status">{{ status }}</span></span>
    <textarea ref="field" v-model="text" rows="2" maxlength="1500" :aria-label="'Note about ' + title" placeholder="Wrong group, belongs in Naughty" @input="typed" @blur="save"></textarea>
  </label>`,
}

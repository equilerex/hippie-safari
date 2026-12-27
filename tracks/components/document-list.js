import { state } from '../state.js?v=8301ecf3'

export default {
  props: { title: { type: String, default: 'Documents' }, find: { type: String, default: 'Find a document' }, none: { type: String, default: 'No documents yet. Put a .md file in narrations/.' } },
  data: () => ({ state, search: '' }),
  computed: {
    shown() {
      const wanted = this.search.trim().toLowerCase()
      return state.documents.filter(({ document }) => document.toLowerCase().includes(wanted))
    },
  },
  template: /* html */ `
  <panel-box class="documents" :title="title" :count="state.documents.length">
    <input v-model="search" type="search" :placeholder="find" :aria-label="find">
    <ul class="documents__list">
      <li v-for="{ document, scripts, recorded } in shown" :key="document">
        <button type="button" class="documents__item" :aria-current="document === state.open || undefined" @click="state.open = document">
          <status-light :state="recorded === scripts.length ? 'done' : 'none'" />
          <span class="documents__name">{{ document }}</span>
          <span class="count" :title="recorded + ' of ' + scripts.length + ' recorded'">{{ recorded }}/{{ scripts.length }}</span>
        </button>
      </li>
    </ul>
    <p v-if="!shown.length" class="empty">{{ search ? 'Nothing has this in its name.' : none }}</p>
  </panel-box>`,
}

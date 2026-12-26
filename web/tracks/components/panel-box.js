// A panel with a title bar. Slots: head (right side of the title bar), default.
export default {
  props: ['title', 'count'],
  template: /* html */ `
  <section class="panel">
    <header class="panel__head">
      <h2 class="panel__title">{{ title }}</h2>
      <span v-if="count !== undefined" class="count">{{ count }}</span>
      <div class="panel__tools"><slot name="head"></slot></div>
    </header>
    <div class="panel__body"><slot></slot></div>
  </section>`,
}

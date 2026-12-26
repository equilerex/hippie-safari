// The light in front of a name. It says nothing to a screen reader, so put the state in words beside it.
export default {
  props: { state: { type: String, default: 'none' } },
  template: /* html */ `<span class="light" :class="'light--' + state" aria-hidden="true"></span>`,
}

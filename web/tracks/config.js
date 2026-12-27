// Fixed values of the page. Names, states and the order live here, not in the components.

// Must match SINGLE_RUNS in src/single.js.
export const SINGLE_RUNS = 'Single runs'

// A document with remade scripts, until npm run fold or a pick on the page puts them in the main one. The server uses this too.
export const isRegen = (document) => /-regen(-|$)/i.test(document)

// The order documents are made in until the user makes another one. Other voices and mixed documents come last.
export const VOICE_ORDER = ['david', 'glados', 'steve', 'god']

// How often the page asks how far a run is, in milliseconds.
export const POLL = { running: 1000, idle: 4000 }

// What the browser keeps between visits.
export const STORED = { view: 'documents-view', plan: 'missing-plan', keptBoth: 'variants-kept', draft: 'single-draft', speed: 'playback-speed' }

// How fast recordings play on the page. Never changes a file. Every speed in the menu of the browser's player fits in here.
export const SPEED = { min: 0.25, max: 2.5, step: 0.05 }
export const validSpeed = (value) => Math.min(SPEED.max, Math.max(SPEED.min, Number(value) || 1))

// Every state a script can be in. The colour of each light is .light--<state> in styles.css.
export const STATE_NAMES = {
  making: 'Making now', waiting: 'Waiting', failed: 'Failed', cutOff: 'Cut off',
  review: 'To review', done: 'Made', older: 'Older text', none: 'Not made',
}

// How a recording differs from the script as it is now.
export const CHANGE_NAMES = { words: 'older text', direction: 'older direction', unknown: 'text not recorded' }

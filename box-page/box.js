// The box behind the page: its card, its clock, and whether it still plays old clips.
import { connectCard } from './card.js';
import { $, progressText } from './ui.js';

export const card = connectCard({ onOffline: (gone) => { if (gone) progressText('No answer. Keep the screen on and stay on the Wi-Fi of the box, even without internet. Trying again.'); } });

export const TYPES = '/audio/types';
export const EGGS = '/audio/easter-egg';

// The box keeps local time, written as if it were UTC
let boxAheadS = 0;
const localTime = () => Math.floor(Date.now() / 1000) - new Date().getTimezoneOffset() * 60;
export const boxTime = () => localTime() + boxAheadS;

export async function updateState() {
  const state = await card.state();
  $('restart').hidden = !state.changed;
  boxAheadS = state.ts - localTime();
  $('clock').hidden = Math.abs(boxAheadS) < 300;
  $('clock').textContent = `The clock of the box says ${new Date(state.ts * 1000).toISOString().slice(0, 16).replace('T', ' ')}, not the time of this device. Clips follow the box. Set it under Settings on the dashboard.`;
}

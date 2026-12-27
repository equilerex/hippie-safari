// Which event's clips are on the card. The link wins (?event=id), then the last
// choice, then the newest event, which is the last one in events.json.
import { readText, writeText } from './storage.js?v=8301ecf3';

const EVENT_KEY = 'hippie.event';

export function chooseEvent(events, search, remembered) {
  const byId = (id) => events.find((event) => event.id === id);
  return byId(new URLSearchParams(search).get('event')) ?? byId(remembered) ?? events.at(-1);
}

export const rememberedEvent = () => readText(EVENT_KEY);
export const rememberEvent = (id) => writeText(EVENT_KEY, id);

export function eventUrl(href, id) {
  const url = new URL(href);
  url.searchParams.set('event', id);
  return url.href;
}

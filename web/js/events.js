// Which event's clips are on the card. The link wins (?event=id), then the last
// choice, then the newest event, which is the last one in events.json.
const EVENT_KEY = 'hippie.event';

export function chooseEvent(events, search, remembered) {
  const byId = (id) => events.find((event) => event.id === id);
  return byId(new URLSearchParams(search).get('event')) ?? byId(remembered) ?? events.at(-1);
}

export function rememberedEvent() {
  try {
    return localStorage.getItem(EVENT_KEY);
  } catch {
    return null;
  }
}

export function rememberEvent(id) {
  try {
    localStorage.setItem(EVENT_KEY, id);
  } catch {
    // Private mode: the link still holds the choice
  }
}

export function eventUrl(href, id) {
  const url = new URL(href);
  url.searchParams.set('event', id);
  return url.href;
}

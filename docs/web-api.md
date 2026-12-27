# Web API

What the web version needs from a server. Locally `scripts/web/api.mjs` provides it. The published page calls whatever address is in `web/config.public.js`. Empty there means no votes, no telemetry, no Telemetry button.

Any server has to accept requests from the page's origin (CORS, including the `OPTIONS` preflight for JSON) and reject writes from other origins.

| Route | Request | Answer |
|---|---|---|
| `GET status` | | 200 when votes and telemetry can be saved. Anything else, or no answer, shows the offline notice |
| `GET votes?clip=<key>` | | `{ likes: {people, taps}, dislikes: {people, taps}, plays }`. 404 for an unknown clip |
| `GET recordings` | | `{ recordings: { <hash>: { likes: {people, taps}, dislikes: {people, taps} } } }`, every vote at once for `tracks/` |
| `POST votes` (JSON) | `{ clip, hash, vote, visitor }`, vote is `like` or `dislike` | Same as GET, after saving |
| `GET notes` | | `{ notes: { <hash>: { text, clip, changed } } }`. With the header `X-Notes-Password` it checks that too: 401 when wrong |
| `POST notes` (JSON) | Header `X-Notes-Password`, 401 without the right one. `{ hash, clip, text }`, an empty `text` removes the note | `{ saved }` |
| `POST telemetry` (text/plain holding JSON) | `{ event, session, up, lines }`, up to 100 log lines | `{ saved }` |
| `GET telemetry?event=<id>` | | JSON for the dashboard: names once in a map, ids in the rows, only the fields it reads, newest days up to 8 MB of log. Gzip when the browser accepts it. Format: `scripts/web/telemetry-pack.mjs` |

- **`clip`**: SD path without extension, `/audio/types/02_plainClothes/default/01_off_duty_hippy`. Must exist in a published `generated/<event>.json`.
- **`hash`**: `sourceHash` of the recording that played. Votes on an earlier recording of the same path are counted apart. Rules: `tally()` in `scripts/web/vote-store.mjs`.
- **`visitor`**: 32 hex characters, random, stays in the browser. **`session`**: 8, random, lasts one page load. It only keeps visits at the same time apart, and the dashboard gets a number instead.
- **Notes** are about clips, written on `tracks/` after a login and readable by everybody. One per clip. The password is the one of the files page of the box. After a change of `local.ini`: `npm run notes:password` in `jookoi-pages-data`. `npm run web:notes` lists all notes with title and place.
- **`plays`**: log lines `evt` 2 and 11 for that clip, over all events. "Play again" is not logged and does not count.
- **Telemetry lines** are the firmware's own format ([telemetry.md](telemetry.md)). Never store them as received: anyone can post. `cleanLine()` keeps known fields only, sets `ts` to the real time (the page can move the box's clock, then the box time is kept in `boxTs`) and adds `sid`, the session.
- **Limits**: 2 KB per vote, 64 KB per telemetry post, 120 writes a minute per address. No addresses are stored.

`scripts/web/tests/votes.test.mjs` tests all of this against the local server.

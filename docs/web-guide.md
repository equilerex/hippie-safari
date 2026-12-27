# Web version guide

Start here after a long break. Run `npm run safari`: it shows the current state, explains each step and asks before it changes anything. Its Help menu shows the sections below.

## What this is

The Hippie Safari box in a browser, at <https://safari.jookoi.com>. It runs the same firmware code as the real box, so buttons, clip order and easter eggs behave the same.

- Your SD card folders on this computer hold the original WAV clips. They are only read, never changed.
- "Sync" makes small MP3 copies of them in `web/generated/`.
- "Publish" puts the page and those copies on GitHub Pages. Everything published can be downloaded by anyone.

## I have new or changed clips

1. Put the WAV files in the event's folder, laid out like the SD card: `audio/types/<button>/default/` and so on.
2. Run `npm run safari` and pick "Update the website".
3. Look through the list of changes, say yes, and wait for "It is live".

The clips are not stored in git, so this only works on the computer that has the folders.

## I changed code or texts

Commit and push to `main`. GitHub tests it and publishes it by itself, with the clips that are already online. Watch it under Actions in the GitHub repo.

To try it first: `npm run web`, then open the address it prints. It also works from a phone on the same Wi-Fi.

## I want to add an event

An event is one folder with exactly what was on its SD card.

1. Run `npm run safari` and pick "Add an event". It adds a line to `web/events.json`.
2. Commit and push `web/events.json`. Otherwise the next automatic publish leaves the event out.
3. Pick "Update the website".

The last event in the list is the one visitors see first. Link to one with `?event=<id>`. Renamed a folder? Change `folder` in `web/events.json`, nothing else.

## Votes, plays and telemetry

GitHub Pages cannot save anything. A small server at `data.jookoi.com` does that, from its own repo `jookoi-pages-data`. Its address is in `web/config.public.js`. When that is empty, the page has no vote buttons. When the server is down, the page says so and the clips still play.

A change to what page and server send each other goes out on both sides, one right after the other: `npm run deploy` in `jookoi-pages-data`, then publish the page here.

Page views are in Plausible, under `equilerex.github.io`, page `/hippie-safari/`.

## Something is broken

| Problem | Try |
|---|---|
| Page does not open | "Check that everything works" in the menu. GitHub needs a few minutes after a publish |
| Domain does not work | Linode, Domains, jookoi.com: a CNAME record `safari` pointing to `equilerex.github.io`. GitHub repo, Settings, Pages: custom domain `safari.jookoi.com` |
| Missing `ffmpeg` | `winget install ffmpeg`, then a new terminal |
| "ArduinoJson not found" | `pio pkg install -e native` |
| Emscripten missing | `npm run setup:wasm` |
| New computer | `npm install`, the three lines above, and copy the event folders over |

## Where things are

| What | Where |
|---|---|
| Events and their folders | `web/events.json` |
| The page | `web/` ([CONTEXT.md](../web/CONTEXT.md)) |
| The commands | `scripts/web/` |
| The published copy | branch `gh-pages`, one commit, replaced every time |
| Automatic publishing | `.github/workflows/web-tests.yml` |

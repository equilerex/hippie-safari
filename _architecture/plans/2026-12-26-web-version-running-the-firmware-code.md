# Web version running the firmware code

Session: 26-12-2026 19:54. Status: in progress.

<!-- Headings below are a starting point, not a checklist. Keep what this plan needs, drop the
     rest, add your own. Short is fine. Tone and density: references/examples.md.
     Status by convention: draft, ready, in progress, done. Delete this comment. -->

**Approach:** compile the firmware's own C++ to WebAssembly, as Glitch Glimmer does. No rules are rewritten in JavaScript. `InteractionCoordinator` already runs without hardware in the native tests, so the page only replaces the buttons, clock, SD card, speaker and display.

## Steps
1. **Pull first. Done.** `feature/revert-back-to-original-ux` is now level with origin (`f660d54`): `prepend` for New Year clips and the frozen clock fix. 109 native tests pass.
2. **C++ side (`web/firmware/`).** One entry file wires the real modules like `SystemManagerImpl` does. A small `SD.h` stand-in reads a file list, so folder scanning, `config.json` and `safari-conf.json` also use firmware code.
3. **Shared button map.** Move the chip/port map out of `SystemManagerImpl.cpp` so board and web use the same one.
4. **Build.** `npm run setup:wasm` and `npm run wasm`, adapted from Glitch Glimmer, same pinned Emscripten 6.0.9. Reuses the SDK installed in the Glitch Glimmer repo, because drive D has only 10 GB free. The compiled output is gitignored.
5. **Sync.** `npm run web:sync -- "E:\"` mirrors a card or folder (default `_jookoi-new-sd`, read only) into mono MP3 at 32 kbps, 22050 Hz, LAME best quality, no metadata, filters, loudness change or trimming. `--bitrate` 16, 24, 32 or 48, `--keep-wav`, `--dry-run`, `--force`. MP3 wins over a WAV of the same name, and is copied unless above the target. It refuses a missing `audio/types` or removing more than half of the clips. The firmware scan accepts `.mp3` only in the web build.
6. **Page.** Plain HTML/JS, your photo as background, 10 round hotspots stored as percentages in `hotspots.json`. `?edit=1` lets you drag them, for later photos. The secret button is a small icon at the bottom.
7. **Display.** The "now playing" text appears over the OLED in the photo.
8. **Votes.** Like and dislike, with ratings, for the clip that plays or played last.
9. **Publish.** `npm run web:publish` pushes a static bundle to `gh-pages`.

## Buttons
- Every finger sends its own down, hold and release to the firmware. It decides click, hold or easter egg.
- On phones the photo is taller than the screen allows, so you drag sideways to pan. Touches that start on a button never scroll.
- A mouse can only hold one button, so keys `1` to `0` work as the 10 buttons and `E` as the secret one.
- Some phones stop at 5 touches, so the 10-button eggs need a keyboard or tablet there.

## Time panel (slides out)
- Date and time picker, plus "back to now". The clock jumps directly: the firmware checks the time on each press, so no speeding up is needed.
- Shortcuts are built from the `config.json` windows, for example "New Year's Eve", "New Year", "Borderland Friday". Each lists the buttons it changes, as decided by the firmware. New folders on the card add shortcuts by themselves.
- Times are treated as local wall time, like the board. WebAssembly `localtime()` uses the browser's timezone, which would shift every window, so the web build maps it to `gmtime()`. The Node test runs under three timezones.
- A window whose folder has no clips is left out of the shortcut's button list, because it plays the default clips.

## Checks
- A Node test runs the WASM build: press A, B, A; an easter egg; a jump into New Year and back. GitHub Actions builds and runs it on every push, so a firmware change that breaks the web version shows up.
- The existing 109 native tests must still pass, and the board firmware must still build.
- Then a manual check in desktop Chrome and on a real phone for multi-touch and sound.

## Votes

The page shows the clip's rating as people and taps. People is one per browser with its latest choice, taps is every press. `GET /api/votes?clip=` reads it, `POST /api/votes` appends `{time, visitor, clip, vote, hash}` to `web-votes/votes.jsonl` (gitignored, never rewritten) and returns the new rating. `clip` is the SD path without extension, `hash` is of the source file. Healing on read:

- New clip: votable at once. Removed: kept, listed as missing, counts again on return.
- Old path gone and exactly one clip has the same hash: votes follow. More matches: missing.
- Same path, other hash: earlier presses are counted apart.

The published page has an empty endpoint: no ratings or vote buttons. A hosted vote backend is not chosen or built.

## Publishing

`web:publish` copies an allowlist (page, photo, hotspots, wasm, manifest, its MP3s, `.nojekyll`) to the gitignored `web-publish/` and force pushes one fresh commit to `gh-pages` from a temporary git repo, so the checkout is untouched. It fails over 900 MB, over 95 MB per file, on WAV, on a missing file or on a local path in the manifest. No deploy workflow: the clips are not in git.

## Decisions

1. **Buttons left to right are the SD type folders in order.** `hotspots.json` holds positions only.
2. **Publishing to GitHub Pages was asked for.** It makes every clip downloadable, including Naughty.

## Deliverables

- [x] Branch level with origin, native test baseline
- [x] Shared button map, `isClipFileName()` in both scans, `.mp3` behind a build flag
- [x] WASM build and Node test
- [x] Sync script
- [x] Page: photo, hotspots, multi-touch, keyboard, OLED text, edit mode
- [x] Time panel with shortcuts from `config.json`
- [x] Votes with self healing report
- [x] Publish script, dry run checked
- [x] GitHub Actions job (not yet run on GitHub)
- [ ] First publish and GitHub Pages setting
- [ ] Manual check on desktop and a phone

- [x] Events with `?event=`, shared MP3 store, About page with gallery, Stop button, changing paper titles

## Fold-out

How the web build shares firmware code and what it replaces: `_architecture/ARCHITECTURE.md`. Commands: `README.md`. Gotchas (timezone, touch, audio): `web/CONTEXT.md`.

## Implementation deviations

- Pressing the same vote again no longer removes it: it counts as another tap.
- `web:audio` became `web:sync`, and the default went from 48 to 32 kbps after listening.
- The firmware sees the source file names from the manifest (`.wav`), and only the `url` points at the MP3. Clip order is the same as on the board.
- The shared map is `src/ButtonPinMap.cpp`. It is not in the native test filter: the test support defines the same globals.
- The next opening of a recurring window is found by asking `isTimeWindowActive()` minute by minute, so no window rule is in JavaScript.
- `localtime` is overridden by a function in the web entry file, not by a macro.
- The build calls `em++` directly from Node, without Git Bash. It adds system libraries to the cache of the reused Glitch Glimmer SDK.
- `01_intro/new-year` got clips during the work, so the New Year shortcut lists intro too.
- Web scripts are in `scripts/web/`.

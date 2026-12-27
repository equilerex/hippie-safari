# Changelog

Changes to the box, the web version and the dashboard. Dates are the days they were made. Add every new feature or fix under Unreleased.

## Unreleased

### Added

- 26 new drawings on the waiting screen: safari animals, creatures from the taxidermist, trophy heads, an explorer, a robot vacuum cleaner with and without a cat, and the Man. They take turns with 80 of the old animals, most of them never shown before.
- Dashboard: **Period** at the top chooses what is counted. The box opens with Melting Point, 28 December 12:00 to the end of 3 January, so tests are left out. The log files keep them. On the website the period is in the address, for a reload or a link.
- `npm run box:sync` makes the clips on the box the same as the card folder on this computer, over Wi-Fi. Moved clips are renamed, only new ones are sent.
- The clock of the box corrects itself when a phone joins the Wi-Fi and the welcome page opens, or when somebody opens the dashboard. Differences over 10 minutes are left for the button that sets the clock.
- The title melts into a puddle now and then, and pulls itself together again.
- The shrug has its own sound. The first and the last button together are now an easter egg of their own, `SHRUG`, that starts as soon as both are let go.

### Changed

- Tracks page: the next track starts by itself, 2 seconds after the last one ended. "Next track" at the top changes the wait or turns it off. A Note button pauses the track.
- Tracks page: a speed chosen in the menu of the player stays for the next tracks. The slider goes down to 0.25x.
- Tracks page: everybody can read the notes. Writing them still needs the password.
- An upload to the box stops the clip that plays, instead of making it stutter.
- The shrugging Jesus shrugs until the clip ends.
- `npm run box:check` tells how full the card is.
- The old pig, dog, sheep and snail are gone from the waiting screen.
- Tracks page: a link to GitHub. The next track comes from the voice that plays, also while you look at another one.
- The page that opens when you join the Wi-Fi only gives the address for your normal browser. How to look at saved telemetry is on the dashboard.

### Fixed

- Files page: one failed write no longer says that the card is full. The file is sent again by itself.
- Web version: when a clip did not load, "Play again" and the votes could go to another clip than the name shown.
- Web version: a vote no longer waits for the ratings of clips pressed before, and no longer overwrites votes made on the Tracks page in another tab.
- Web version: a blocked sound at the first touch no longer says that a clip could not be loaded.
- Tracks page: a note that could not be sent goes out with the next one.
- Dashboard: it says so when the list of events cannot be loaded, instead of staying empty.

## 2026-12-27: Settings at the box, waiting screen, notes

### Added

- Volume and talking speed at the box: hold the secret button for 3 s, then the first four buttons change them. The screen shows both.
- Every volume change is logged with the old and the new level, and whether it was made at the box or on the page. Speed changes too.
- 151 new texts for the waiting screen. They are in `splashes.txt` on the card, and the files page has a tab to add, change and remove them.
- The screen says when somebody works on the box: slogans and a timer while files are copied to or from it, and the start time during an update. It ends by itself, and the buttons go on working.
- The dashboard on the box links to the welcome page, and that one to the online version and GitHub.
- Dashboard: the clips heard to the end, as totals or over time.
- Dashboard: easter eggs made with a combination of buttons have a bar of their own, one layer per kind. They are counted apart from the secret button.
- Dashboard: all clips, button by button, with how often each was started and heard to the end. Clips that never played are listed too.
- Tracks page: notes about clips, in the list and at the player, behind the password of the files page. `npm run web:notes` lists all of them.
- Shrugs (the first and the last button together) are logged and counted on the dashboard.
- Dashboard: volume over time, a list of all changes, and the longest time a button was held in each session.

### Changed

- Dashboard: the buttons have the names on the box, in its order, also those nobody pressed.
- The two lines of the waiting screen move on their own: the animal parade and the wave take turns at the top, texts and a single animal at the bottom, after pauses of different lengths, 10 seconds at most.
- Now and then, and right after the start, the logo fades out and something looks back from the dark: a pair of eyes, one that winks, a cat, a chameleon, a predator or HAL 9000.
- Web version: the side panel closes when a special event or another time is picked.
- The web version shows the real screen of the box: the same code draws it, with all animations.
- A play button that moves instead of the word "Playing".
- The logo, the animals and long clip names start and stop softly.
- The waiting screen shows every text once in a random order before any comes again, also over a restart.

### Fixed

- Dashboard: the secret button was missing in the chart of the buttons, and clips of the secret button and the eggs in all numbers of clips heard to the end.
- Dashboard: a button that was pressed but played nothing since a restart was called "Button 9" instead of by its name.
- `npm run box -- <folder>` did not start.

## 2026-12-27: Files page, livelier screen, safer updates

### Added

- Files page at `/files` on the box, behind a password and linked from the dashboard.
- Files page: list, read, edit, upload, download, move and delete files. Deleted files go to a trash first.
- Files page converts sound files for the box.
- Files page: schedules for clip folders from presets, without writing `config.json` by hand.
- Files page removes the telemetry of one visit, with undo.
- `npm run box:check` and `npm run box:flash` scripts.
- The name of the easter egg is shown on the screen.
- Hourly log line with memory, sound gaps and clock drift.
- Waiting screen with funny lines, animal parades, a visitor that hops and a wave through the logo.
- Shrugging Jesus drawing when the first and last buttons are pressed together.
- Speed and volume are shown on the screen after start.

### Changed

- Long text scrolls on the screen in a loop, drawn on the second core so sound is not blocked.
- The dashboard and its chart scripts are sent compressed, so they load faster.
- The clock is set from the RTC chip every hour.
- The web build refuses file editing, so the files page is not in the web version.

### Fixed

- Uploads no longer wait 5 s per 64 KB piece.
- `Problem: SD card` stayed on the screen after the card recovered. It clears now.
- The SD card was refused after a restart in the middle of a read. A busy card is tried again.
- The screen recovers from lost data on the display bus.
- An update no longer cuts off a clip or a log line: `box:flash` has the box stop and save first.
- A slow phone that loads the dashboard no longer freezes buttons and sound.

## 2026-12-27: Tracks page, saved clip list, talking speed

### Added

- Tracks page on the web version lists every clip with its text and votes.
- Clips on the dashboard link to the Tracks page.
- Talking speed up to 2.5x on the web version.
- The web version remembers which clip comes next on each button.
- The box saves its clip list on the card and starts from it within 5 s, while it checks the card in the background.
- The screen shows the progress while the box starts.
- Volume and talking speed (1x to 2x) set from the dashboard and the welcome page on the box.
- The box remembers which clip comes next on each button, also after a power cut.
- The dashboard can set the clock of the box.
- The box restarts by itself when it freezes.
- Telemetry files from the box open on the live dashboard.
- Timed folders for easter eggs, with the same mode rules as button folders.
- `append` mode adds clips at the end of the list instead of in front.
- Hover state on the box buttons and menus of the web version.

### Changed

- The amplifier turns off between clips.
- Dashboard restyled and telemetry shrunk: names once in a map, end lines no longer repeat the start clip, visit id is 8 characters.
- Votes and telemetry of the published web page go to data.jookoi.com.
- While a replacing mode is open, the prepend and append modes of its button are ignored.
- Default volume raised to 0.9.
- Speed slider restyled.
- Special events button and page restyled.
- Wi-Fi of the box is open to visitors without a password, because the dashboard only reads.
- Clip texts on the Tracks page updated for the regrouped card.

### Fixed

- Default clips go on where they were left when a timed folder opens, so long lists reach their late clips.
- A published web page could load with an old script for 10 minutes. Published files now carry a version.

## 2026-12-26: Web version

### Added

- The web version runs the firmware code, compiled to WebAssembly behind a photo of the box. Buttons, clip order and easter eggs follow the box's rules.
- The web version shows special event times, likes, play counts, telemetry and an about page.
- `npm run safari` for guided update, publish, checks and help.
- Pushes to `main` publish the web version to safari.jookoi.com, with the clips already online.

### Changed

- Special events on the web version are grouped by moment.
- The dashboard also reads the web version's logs.

## 2026-12-23: New Year clips that play before the defaults

### Added

- A mode folder with `"prepend": true` plays its clips before `default/` instead of replacing them.

### Changed

- The clock follows the running system clock, set from the RTC at boot, so time windows open and close without a restart.
- Every button starts from its first clip when a prepend window opens or closes.
- Log entries include the clip's folder, so clips with the same file name stay apart. The dashboard reads old and new logs.

## 2026-12-20: Secret button no longer blocks other buttons

### Changed

- Secret button clips no longer lock out the other buttons, so quick clicks go through.

## 2026-12-19: Gesture easter eggs and host tests

### Added

- `DESCENDING_SWEEP` easter egg with its own clips folder.
- Host tests for buttons, easter eggs, playback and log flushing run without the board.

### Changed

- Easter eggs are read as gestures: sweeps up and down the buttons, SOS in Morse, hammer, chaos burst and holds. The fixed time windows per pattern are gone.
- Logs keep raw button and easter egg events only. The dashboard builds sessions from idle gaps.
- The dashboard has seven views and still opens old logs.

### Fixed

- The hold-all, SOS Morse and chaos eggs were blocked by other gestures and could not fire.
- A quick release right after an egg no longer replaces the egg.
- A button released within 50 ms of a press no longer stays held.

## 2026-12-12: Logging after boot, health signals

### Added

- Hourly heartbeat line in the log, and a `/health` page with logger counters.
- Boot self-test.
- The screen shows a marker when logging is degraded.
- The dashboard flags gaps in the heartbeat.
- `npm test` runs the native unit tests.

### Changed

- Log timestamps come from the RTC clock, which is set at boot.

### Fixed

- Logging stayed dead through a whole event after boot, so events piled up in RAM. Quiet periods now flush the log.

## 2026-07-23: On-site fixes

### Changed

- Buttons are read from three PCF8574 expander chips. A missing chip only disables its own buttons.

### Fixed

- Buttons beyond the first ones no longer stay silent when their content was found.
- The screen no longer flips to standby on the tick after a clip ends.

## 2026-07-05: Interrupt buttons, easter eggs and log dashboard

### Added

- Easter eggs from button patterns: taps, holds and mashing. Normal clicks are locked out for 3 s after an egg.
- Analytics dashboard that runs in the browser without a server: pick the log files from the SD card and see clips, variants, modes and sessions in charts. CSV export.
- The box serves its logs over a web server.
- DS3231 real-time clock for the time windows. The screen shows the name of the clip playing.

### Changed

- Button clips start on release, not on press.
- Log writes wait for a quiet window: 5 s after audio stops and 5 s without button input.
- Logs carry a session id and the intent of each session (engaged, exploring, rejected or error).

### Fixed

- Button presses are read by interrupt, so rapid clicks interrupt the clip and are not lost.
- Reading I2C inside the button interrupt caused watchdog timeouts. The read now runs in the main loop.

## 2026-07-03: First firmware on the box

### Added

- First firmware for the ESP32 audio box: plays WAV clips per button from folders on the SD card.
- Mode folders with a `config.json` time window: a single event, a day-specific window or a daily window.
- Logs are written to daily files, `/logs/YYYY-MM-DD.json`.
- Easter egg folder for bonus clips.

### Changed

- Buttons use GPIO 5, 18 and 23. GPIO 36, 13 and 19 were unreliable.

### Fixed

- Clip paths include the mode folder, so playback finds the file.

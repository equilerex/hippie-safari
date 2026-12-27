# Edit the SD card over Wi-Fi

Session: 27-12-2026 08:17. Status: in progress.

## Context

Changing a clip, a date or a log means opening the box and taking the card out. The owner wants a page on the box that does it from a phone or laptop: browse, play, download, upload, delete, rename, make folders, edit `config.json` through a form, manage telemetry.

The box already serves a dashboard from `/logs`. It has no route that lists, writes or deletes files.

## The page

`http://192.168.4.1/files`, linked from the dashboard under Settings. Three tabs.

| Tab | Does |
|---|---|
| Files | Folder tree with breadcrumbs. Play, download, upload (several at once, drag and drop), delete, rename, move, new folder, delete folder with contents, trash with restore. JSON and text open in an editor |
| Schedule | Every timed folder per button and egg, whether it is open now by the box clock, and a form to change it |
| Telemetry | Log files per day. Download one or all, delete one, remove chosen lines, reset everything. All of it goes through the trash |

### Files

- Uploads are checked for 22050 Hz, 16-bit PCM WAV. Anything else the browser can decode (MP3, M4A, stereo, 44.1 kHz) is converted in the browser with `OfflineAudioContext` before sending. The box never converts.
- An upload with an existing name asks: replace, keep both, skip.
- Listing shows names only. Size and length appear when a file is tapped: reading them opens each file, and that took 71 s for 615 clips.
- Warnings, not blocks: renaming or adding a button folder (order decides the button), renaming a clip (its old statistics stay under the old name), clips placed where the box ignores them, 256 or more clips on one button, more than 10 timed folders on one button (the firmware ignores the rest).
- Names: no `\ / : * ? " < > |`, no control characters, no dot or space at the end, 90 characters at most (telemetry cuts `var` at 96). `01.wav` and `01.WAV` are the same file on this card.
- `._name.wav` files from a Mac are skipped on upload and shown as junk when present: the box takes them for clips.
- Names and log text go into the page as text, never as HTML.
- Leaving the page during an upload or with unsaved edits asks first. After a break in the connection the page retries by itself and says what to do: keep the screen on, stay on the Wi-Fi although it has no internet.
- Replacing a dashboard file that `index.html` asks for with `?v=` needs the new `index.html` too, or phones keep the old one for a year. The page says so.
- Blocked: deleting `/audio`, `/audio/types`, `/audio/easter-egg`, `/logs` and the dashboard's own files. Replacing dashboard files is allowed, so a new dashboard can be sent over Wi-Fi.

### Schedule form

Presets fill in the form, everything stays editable:

| Preset | Writes |
|---|---|
| Every night | Daily, 23:00 to 05:59 |
| Certain weekdays | `days` plus times |
| Weekend | Friday evening to Sunday night |
| One event | Start and end date with time |
| New Year | 31 December, or 1 to 3 January, of the coming turn of the year |
| Test | Odd minutes, priority 999 |

- Then: play instead of, before or after the normal clips. Priority. More windows can be added.
- "New timed folder" takes a name, a preset and one or more buttons. It makes the folder and `config.json` on each.
- A weekday range past midnight is written as two windows. As one window the firmware would play Friday 00:00 to 06:00, not Saturday morning.
- Times are box time and are handled as text, never through a time zone of the phone. "Coming turn of the year" and "open now" use `/clock`. The page warns when phone and box differ by over 5 minutes.
- Refused, because the firmware would silently never open such a folder: end before start, no window at all, negative priority, dates that do not parse.
- The box checks every `config.json` with its own `ModeConfigParser` before it goes into place, and `safari-conf.json` with its loader. So a raw edit cannot save a file the box cannot read.
- Unknown keys in an existing file are kept. A raw JSON view is there too. Broken JSON or a file over 8192 bytes cannot be saved. The firmware parses into 4096 bytes, so the page also stops at the window count that is tested to fit.

### Telemetry

- The box writes its waiting events to the card before a log is downloaded, edited or deleted.
- Editing is by visit (a run of presses without a 90 s break, whole clips only) or by line: filter by time, choose, remove, undo, save. Main use: cutting test presses before an event. Raw edit exists for the rest.
- Commit fails with 409 if the box added lines since the file was opened (`expectedSize`). The page reloads and reapplies the removal.
- Reset moves the dated logs and `unsynced.json` to the trash after offering a download. Dashboard files and `keymap.json` stay.

## Access

The Wi-Fi is open on purpose, so anyone in range could delete every clip. The page needs a password, the dashboard does not.

- Compiled in as `FILES_PASSWORD`. `platformio.ini` holds a public default, the uncommitted `local.ini` (`extra_configs`) overrides it. `local.ini.example` shows the format. Not `.env`: that file is for Graphify.
- PlatformIO copies build flags into `compile_commands.json` and `.vscode/c_cpp_properties.json`. Both are ignored by git and must stay so.
- A build with the default password says so in the serial log at boot.
- Login sets a random session cookie (`HttpOnly`, `SameSite=Strict`), kept in RAM, ends after 30 minutes without use or at a restart. One wrong try blocks logins for 2 s. A new login ends the old session, so only one person edits at a time.
- File routes answer only for the box's own address, like the welcome page redirect checks it. Downloads go out as attachments with `nosniff` and `no-store`.
- Known limit: open Wi-Fi without encryption, so somebody recording the radio traffic could read the password.

## File work beside clips

Owner's call: files are edited with the box out of use, so a clip may stutter during a transfer. No waiting for clips, no pause mode. What stays is what protects the card and keeps the box normal when nobody edits.

- **Transfers go in pieces** of 64 KB per request, up and down. Buttons and sound are served between the 1 KB parts through `keepPlaying`. A lost connection continues from the size the box already has, and other phones get their turn between pieces.
- **Nothing else touches the card during a piece.** `InteractionCoordinator::setCardBusy(true)` makes `tick()` skip the log flush, the logger's remount and the standby recovery. Without it `SD.end()` or a full re-initialization could run inside a file request, while its file is open.
- **Delete, move and commit under `/audio` stop a playing clip first**, then make their card call without `keepPlaying` in between. FatFs has no file locks here (`CONFIG_FATFS_FS_LOCK 0`): removing a file that is being played would damage data.
- **Idle cost is zero:** no task, no timer, no open file. The only state is the session, the change flag and one path.

Remaining worst case: a phone that leaves the Wi-Fi in the middle of a piece blocks the loop up to about 2 s for an upload (1 s read timeout in `WebServer`, twice) and up to 10 s for a download (`WiFiClient` write retries). A press in that moment can be missed. The dashboard has the same download case today. For downloads, check that the socket is writable before each part and give up after 1 s, and use that in `serveLogsFile()` too.

## Firmware

New `FileRoutes` (routes, session, SD calls) and `CardPath` (pure path and name rules, host-tested). `WebServerManagerImpl` only registers them.

| Route | Does |
|---|---|
| `POST /files/login` | Password to cookie |
| `GET /files/list?path=` | `[{name, dir}]`, sent in parts |
| `GET /files/get?path=&from=` | 64 KB from that position, total size in a header |
| `GET /files/info?path=` | Size |
| `PUT /files/piece` | Adds up to 64 KB to `/upload.part`. `X-Offset` must equal its size, 0 starts over. Answers the new size, also after a mismatch |
| `POST /files/commit` | Path and full size. Checks size and JSON, moves an existing file to the trash, puts the new one in place |
| `POST /files/move`, `/files/mkdir` | One file or folder |
| `POST /files/delete` | Moves a file or whole folder to `/trash` |
| `POST /files/purge` | Really deletes one file or one empty folder, only inside `/trash` |
| `POST /files/apply` | Restart to read the changed clips |

- **Delete is a move to `/trash`**, one quick call even for a full folder. Restore moves it back, unless the name is taken. Only "Empty trash" removes data. The page walks the folders for that, shows progress and can be stopped. The trash never empties itself.
- A trashed item is named `<number>~<name>`. Its old path is in `/card-changes.txt`, written before the move. Without that line, restore asks where to.
- **A folder must not be moved into itself.** FatFs does not check that, the folder would be lost with everything in it. `CardPath` refuses it, and any path with `..`.
- Moving never overwrites. A taken name is an error, except when only upper and lower case change.
- The page is embedded in flash, gzipped (`board_build.embed_files`). It still works when the card's dashboard is broken, and can repair it. Flash has room: 1.36 of 3 MB used.
- `/upload.part` is in the card root, where the clip scan never looks. A power cut never leaves half a clip under a real name. The worst case is the old version in the trash and the new one still in `/upload.part`. At login the page then offers to finish, or to restore the old one. One upload at a time.
- A full card shows as a short write: the piece is refused, `/upload.part` removed, the page says to empty the trash.

### Applying changes

The box reads its clip list at boot and compares it with the card once after boot. A later change would go unnoticed.

- The first change to a clip, clip folder or `config.json` first cancels a running card check (new `cancelCardCheck()`: it holds a folder open), then deletes `/clip-list.txt`, then makes the change. In that order a power cut always leads to a fresh scan.
- The page shows "Restart the box to use the changes, about 15 s". Nobody can use the box during those seconds.
- Without a tap the box restarts itself after 5 minutes without file requests and presses. The page reports every minute while it is visible, so nobody loses an open form, until the session ends. That automatic restart never cuts off a clip, the button does.
- Before a restart: flush the log queue, save unsaved volume and speed. Clip positions are already in flash, by name.
- Afterwards the page asks `/health` until the box answers and asks for the password again. A phone may have to rejoin the Wi-Fi by hand.
- Until the restart, pressing a deleted clip gives silence and one `error` line in the log. It does not stop the box.
- A card without any clip puts the box in standby, where it re-initializes every 5 s until it finds one. The page still works then. `setCardBusy` keeps the two apart, and that case needs its own check on the box.
- `/safari-conf.json` needs the restart too. Volume and speed are merged into the file when a slider moves, so an edit of other keys survives.

### Library gotchas

- With a raw body, `WebServer` does not parse `?arguments` before the first callback: `server.arg()` holds the previous request. Hence the headers.
- The raw callback runs before any login check of the normal handler. It has to check session and size itself and write nothing.
- A refused upload is still read to its end, so a visitor could keep the box busy with a huge one. `shutdown()` on the socket ends it. `client().stop()` only drops a copy.
- `Cookie`, `X-Offset` must be registered with `collectHeaders()`.
- `server.uri()` is not URL-decoded.
- `SD.rename()` works on folders. `SD.rmdir()` only on empty ones.
- `flushQueue()` returns true without writing when logging is suspended. Check that the queue is empty before a log is edited or deleted.

## Card and computer drift apart

The next copy of `output/audio/` over the card brings back what was changed on the box. The box adds one line per change to `/card-changes.txt` (time, action, old and new path), and the page can download it. Merging back stays manual.

## Limits

- Reading runs at 116 KB/s: a 1.8 MB clip takes about 15 s to download. Write speed is not measured yet. All 1.1 GB would take over 2.5 hours, so copying a whole card stays a computer job.
- A clip may stutter during a transfer. Accepted.
- A clip plays in the page after it has loaded, up to 15 s.
- The window that pops up when a phone joins the Wi-Fi often cannot upload or download. The page says to open the address in the normal browser.
- No free space display: computing it can block the box. Left out.
- Recording in the page is not possible, browsers allow the microphone only over HTTPS. Record in the phone's own app and upload.

## Deliverables

- [x] 1. Way back: working firmware is in `D:/repos/Serenity/backup/hippie-safari-firmware`. The card's logs still have to be copied before the first test on the box
- [x] 2. `CardPath` and `setCardBusy` with host tests, `FileRoutes`, trash, `freeHeap` in `/health`, password from `local.ini`, clip list reset, restart
- [x] 3. Local stand-in for the box: Node server with the same routes on a copy of a card folder. The page is built and tested against it
- [x] 4. Files tab, with conversion
- [x] 5. Telemetry tab
- [x] 6. Schedule tab. Tests feed every preset's `config.json` to the WebAssembly firmware and check when it opens
- [ ] 7. On the box:
  - Buttons and clips work as before with nobody on the page
  - From a phone: upload a clip, restart, hear it. Delete and restore a folder. Change a schedule. Edit and reset telemetry
  - Press a button during an upload: the box keeps running, the file is complete
  - Cut the power during an upload: the box starts normally
  - Wrong password is refused

No measuring program and no tests for rare browser or multi-user cases (owner's call). Look at upload speed during 7 and change the piece size if it is slow.

Usable after 4. Each step is its own commit.

## Fold-out

- `docs/box-files-api.md`: routes and error codes
- `_architecture/ARCHITECTURE.md`: `FileRoutes` and `CardPath`, how a card change is applied, library gotchas
- `sd-card-sample/README.md`: how to use the page
- `README.md`: `local.ini` when building
- `src/WebServerManagerImpl.cpp`: the comment saying what visitors can change

## Implementation deviations

- The page has its own Settings link on the dashboard, so the card needs the new `logs/index.html`.
- `config.json` in raw form is edited in the Files tab, the Schedule tab only has the form.
- No limit for the number of windows in the page: the box refuses a file its parser cannot hold.
- No CRC: size, offset and the CRC of the SD protocol are enough.
- `sendToPhone()` serves buttons while a slow phone takes nothing, instead of giving up after 1 s.
- One commit for page, schedule and telemetry: they share one bundle.

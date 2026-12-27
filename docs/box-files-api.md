# Files page of the box

`http://192.168.4.1/files` changes the SD card over Wi-Fi: clips, folders, times and telemetry. The page is `box-page/` (one `*-view.js` per tab), packed into the firmware by `scripts/embed-files-page.py`. The routes are `src/FileRoutes.cpp`.

`npm run box` opens the page on a computer with a stand-in for the box and a made-up card, password `hippie-safari`. `scripts/box/serve.mjs` repeats the routes in JavaScript: change both.

## Checking the real box

1. Collect the changes, then `npm test` and `npm run test:web`. Everything but hardware is found there.
2. `npm run box:flash`, once. It has the box stop the sound, save its log and let go of the card (`POST /files/pause`), flashes, sets the clock and checks. A plain `pio run -t upload` can cut off the card in the middle of a read and loses what the log had not written.
3. `npm run box:sync` shows how the clips on the box differ from `_jookoi-new-sd/audio`, `npm run box:sync go` makes them the same and restarts the box. The folder is always right, the box never changes it.
4. `npm run box:check transfer` only after a change to `FileRoutes.cpp` or `card.js`.
5. Something is slow or fails only on the box: find the cause first, then add a test for it that runs without the box.

Memory, sound gaps and clock drift over hours are in the hourly log line ([telemetry](telemetry.md)). Opening the serial port or flashing restarts the box and ends such a run.

## Password

`local.ini`, not in git, sets it at build time ([local.ini.example](../local.ini.example)). Without that file it is the public default in `platformio.ini`, and the serial log says so at boot. The Wi-Fi is open and not encrypted, so do not use a password from elsewhere.

## Routes

All of them except the page and the login need the cookie of the login. One session at a time, it ends after 30 minutes or with a restart. Errors are `{ "error": "text for the user" }`.

| Route | Request | Answer |
|---|---|---|
| `POST /files/login` | `password` | 401 wrong, 429 within 2 s of a wrong one |
| `GET /files/state` | | `{ ts, changed, uploadSize }`. `changed`: a restart is needed |
| `GET /files/space` | | `{ total, used }` of the card in bytes |
| `GET /files/list` | `path` | `[{ name, folder }]`. No sizes, they would open every file |
| `GET /files/info` | `path` | `{ size }` |
| `GET /files/get` | `path`, `from` | 64 KB from there, whole size in `X-Size` |
| `PUT /files/piece` | Header `X-Offset`, body up to 64 KB. Best a multiple of 1436 bytes, the box waits 0.15 s for the rest of a block. The first part of a file stops the clip that plays | `{ size }` of `/upload.part`. 409 when the offset does not fit, 500 when the card missed a write (send the file again from its start), 507 when it is full |
| `POST /files/commit` | `path`, `size`, optional `replace=1`, `expected` | Puts the upload in place. 409 name taken or file changed (`expected` is its size when opened), 422 when the box cannot read a config or settings file |
| `POST /files/move` | `from`, `to` | Never overwrites |
| `POST /files/mkdir` | `path` | |
| `POST /files/delete` | `path` | Moves a file or folder to `/trash/<number>~<name>` |
| `POST /files/purge` | `path` in the trash | Deletes one file or one empty folder for good |
| `POST /files/apply` | | Restarts the box |

`/card-changes.txt` has a line for every change: time, action, old path, new path. The page finds the old place of something in the trash there.

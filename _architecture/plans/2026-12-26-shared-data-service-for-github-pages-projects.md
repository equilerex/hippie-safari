# Shared data service for GitHub Pages projects

Session: 26-12-2026 20:33. Status: in progress. Repo: `D:\repos\Serenity\jookoi-pages-data` (local, uncommitted). PocketBase approved by the owner 2026-12-26.

Handoff for a new repo, `jookoi-pages-data`. GitHub Pages serves files only, so any project there that saves something needs a server. One service for all of them. Hippie Safari is the first user.

## Recommendation

**PocketBase on the jookoi.com server, at `https://data.jookoi.com`.** One program with a SQLite database, REST API, admin page, rate limits and backups. Latest release seen: v0.40.6 (2026-10-23). It is before 1.0, so pin the version and read the notes before updating.

| Option | Why not |
|---|---|
| Own Node service | Every new project would need new code, and there is no admin page |
| Supabase, Firebase, Cloudflare D1 | Another account, data leaves the own server |
| Plausible (`thezoo.jookoi.com`) | Keep it for page views. It cannot store votes or give data back per item |
| The server that runs Plausible | Little free memory, and kept separate on purpose |

A subdomain, not `jookoi.com/data`: PocketBase's docs advise it, because the admin login lives in browser storage that every app on the same domain can read.

## What goes where

| Need | Use |
|---|---|
| Page views, referrers | Plausible, already running |
| "Something happened" in any project | Shared `events` table, no server code per project |
| A project's own rules or tables | Own hook file, own migration |

## Repo contents

- `pb_migrations/`: tables as code. `pb_hooks/`: routes as code. Both committed, never edited only on the server.
- `deploy/`: systemd unit, nginx site, `deploy.mjs` modelled on `JooKoi-frontpage-to-the-open-web/scripts/deploy-jookoi.mjs`. Server address, user and key path stay in a gitignored `.local/` file.
- `README.md`: how to add a project. `pb_data/` (the database) is gitignored and never overwritten by a deploy.

## Shared part

- As built: see `README.md` in the new repo. Adding a project is one row in `projects`, no deploy.
- All tables: API rules locked (superusers only). Pages go through the routes, never straight to a table.

## Hippie Safari part

Implements `docs/web-api.md` in the hippie-safari repo, under `https://data.jookoi.com/api/p/hippie-safari/`. Then the page needs no code change.

- No own tables. Rows in the shared `events` table: kind `vote` and kind `log`.
- Port `tally()`, `cleanLine()` and `playedClip()` from `scripts/web/{vote-store,api,plays}.mjs`. Same tests, run against the new server.
- Clip list: fetch the published `generated/<event>.json` files and cache them 10 minutes. Keep the last good copy when a fetch fails.
- `scripts/web/votes-report.mjs` reads local files today. Add an export route for superusers, or a `--from` option.

## Steps

1. [x] (GitHub repo not created yet) Create the private repo. Run PocketBase locally on Windows with the tables and routes.
2. [x] Run the hippie-safari API tests against it. Open the local page with `config.js` pointing to it.
3. [ ] Server check: free RAM and disk, nginx config test, port 8090 unused, how TLS certificates are issued.
4. [ ] **Owner:** DNS record `data` for `jookoi.com` in Linode Cloud Manager, pointing at the jookoi.com server.
5. [ ] Install under `/srv/pages-data` with its own system user (the docs' example runs as root, don't). Listen on `127.0.0.1:8090`, nginx in front with TLS.
6. [ ] **Owner:** create the superuser, password in the password manager. Turn on two-step login.
7. [ ] Settings: rate limits on, real address read from `X-Real-IP`, address logging off, daily backups with 14 kept. Restrict superuser logins by address if the owner's is fixed.
8. [ ] Copy backups off the server. Restore one locally once, or it does not count as a backup.
9. [ ] Set `api` in hippie-safari `web/config.public.js`, publish, vote and play on the live page, check the rows arrive.

## Traps

- PocketBase allows every origin by default. Check `Origin` in the routes. That stops other websites, not scripts, so limits and size caps matter too.
- Each JS hook handler runs on its own and cannot see variables outside it. Shared code goes in a file loaded with `require` inside the handler.
- Default body limit is 32 MB. Set 64 KB on these routes, in nginx too.
- Telemetry arrives as `text/plain`, so read the raw body and parse it.
- Everything a page can read is public, including the Hippie Safari telemetry. It holds random ids only.

## Decisions for the owner

1. Name `data.jookoi.com`, or another one? Needed at step 4.

## Fold-out

New repo's `README.md`. In hippie-safari: `docs/web-api.md`, `web/CONTEXT.md`.

## Implementation deviations

- One shared `events` table (project, kind, key, value, visitor, data) also for Hippie Safari, because the owner wants it to work for many projects without new code.
- Deploy script, service file and nginx config are written but have never run against a server. The systemd limits are untested.
- `votes-report.mjs` still reads local files only.

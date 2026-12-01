# Node matchmaking service

Run `npm install`, then `npm start`. The service listens only on `127.0.0.1:8787` (set `PORT=0` for a test port) and stores both matchmakers in one SQLite file at `DB_PATH` (default `./matchmaking.sqlite`). On startup it applies `../matchmaking/schema.sql` and `../tagnet-worker/schema.sql`, then loads `../matchmaking/worker.js` (1v1) and `../tagnet-worker/worker.js` (2v2, mounted under `/tag`). BT4's `/v1/tag` is handled in memory by `bt4-tag.js` (no schema).

One public URL: `https://dragonnetandroid.duckdns.org`. Routing is by pathname prefix, with no rewrite: `/v1/tag` goes to BT4's in-memory Tag Team service, `/tag/v1/*` goes to the 2v2 worker, everything else to the 1v1 worker. The 2v2 worker dispatches on the part after `/tag`, but `keyGate` verifies the original pathname (`/tag/v1/quick`, etc.), exactly what the game signs. Put Caddy in front for HTTPS and proxy to loopback; add no `rewrite` or `uri strip_prefix`.

The 1v1 queue already filters by `v` (`waitingRooms`, `/v1/queues`) and rejects a join of another version, so BT4 (`v=140001`) never matches BT3: no separate database or `/bt4` prefix is needed.

`GET /tag/v1/ws?code=&key=` is the BT3 room relay: the Node process authenticates the room key against SQLite, then passes binary TagLink packets only between that room's owner and members. It allows one socket per owner/member tag (a replacement closes the old socket), 20 sockets per room and four per source IP; frames are capped at 2048 bytes. The relay pings every 30 seconds and drops an endpoint that does not pong by the next pass; its sweep closes sockets for rooms that disappeared or expired. Caddy's ordinary `reverse_proxy` passes WebSocket upgrades and must preserve the `/tag` prefix.

`POST /tag/v1/relay` is separate TURN fallback support and remains unchanged. Without TURN/Metered settings it returns `{noRelay: ...}`.

Environment (`/etc/dragonnet-matchmaking.env`, `root:root` mode `0600`, `DB_PATH` writable by user `dragon`):
- 1v1: `BUILD_KEYS`, `REQUIRE_KEY`, `MIN_RELEASE`, `LATEST_RELEASE`, `ADMIN_KEY`.
- 2v2: `BUILD_KEYS` (the same secret), `TAG_REQUIRE_KEY` (start at `count`: results are counted, nobody is refused), `TAG_ALLOWED_VERSIONS` (e.g. `5`), `TAG_MAX_MEMBERS` (default 19).
- geolocation: `GEO_DB` (default `/var/lib/dragonnet/dbip-city.mmdb`); without it `request.cf` is empty and "auto" waits longer.

Run the 2v2 checks with `cd port/tagnet-worker && node test.mjs` (Node 22+, uses `node:sqlite`).

Run the Node relay integration check with `npm run test:tag-relay`. It creates a temporary SQLite database and verifies four authenticated WebSocket clients, targeted owner/member routing, an invalid-key 404, text-frame discard and replacement of a duplicate connection.

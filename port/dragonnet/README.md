# Dragon Net: the matchmaking service for Android and Switch

The service Dragon Rage (Android) and DBT-NX (Switch) play online through, apart from the PC port's: a new release of
the PC port does not stop it. It is DBT-NX's Worker (rooms, quick match, Ranked, general chat, players online; by
Unknown, MIT) with one change: it serves several **netcode versions** at once and keeps them apart.

## Versions

Every request carries `v`, the game's netcode version. `ALLOWED_VERSIONS` lists the ones this service takes:

| `v` | Games |
|---|---|
| `40001` | DBT-NX before its merge with the PC port's 0.1.37 |
| `5001` | Dragon Net: Dragon Rage 0.8+ and DBT-NX after the merge. `NET_VERSION * 1000 + DRNET_SIM`: the PC port's netcode (5, of 0.1.37) and the simulation version (1) |
| `140001` | BT4 (Dragon Rage's BT4decomp build): its 1 vs 1 rooms and quick match, and its TAG TEAM rooms (`/v1/tag`) |

Games of different versions never meet: rooms, quick-match queues and Ranked searches only pair the same `v`.
Profiles (Elo, wins, losses), the general chat and the count of players online are shared.

`DRNET_SIM` (`port/src/gs/net_dragon.h`) goes up only when something that decides a fight changes (the PC port's
releases mostly do not: menus, text, video). Then both games move to the new `v` together, and the old one can stay
in `ALLOWED_VERSIONS` until its players have updated.

## The official server

`https://mitigo-rooms.minetivacraft.workers.dev` (the Tenkaichi3DecompAndroidOnline fork's Worker): Dragon Rage and DBT-NX both point there. It needs this
code (below) for Ranked, the chat and the players online, and `ALLOWED_VERSIONS` with `5001`.

## Updating a Worker to this one (Cloudflare dashboard)

1. D1 console of the Worker's database: run the applicable additive migrations once, including
   `ranked-migrate-version.sql` and `ranked-migrate-series.sql` (the latter adds server-owned series IDs and
   idempotent per-match series results; existing profile/rating/match history is retained), and `tag-schema.sql`.
2. Replace the Worker's code with `worker.js`, `ranked.js`, `chat.js`, `presence.js`, `tag.js` and the new `versions.js`
   (with wrangler: `wrangler deploy` with `wrangler-ranked.example.jsonc` as a model).
3. Variable `ALLOWED_VERSIONS` = `40001,5001` (the old `ALLOWED_VERSION` is read only when this one is missing).
   `RANKED_ENABLED` = `1`, `CHAT_ENABLED` = `1`, `MIN_RELEASE` = `0`.

A new database: `schema.sql`, `ranked-schema.sql`, `chat-schema.sql`, `presence-schema.sql`, `tag-schema.sql`.

## TAG TEAM rooms (BT4, `tag.js`)

BT4's online TAG TEAM (BT4decomp's participant-hosted rooms: 2 vs 2, 5 vs 5, six-player Free for All, up to ten games,
humans and CPUs) meets here: Dragon Rage's Android build always, a PC build when `BT4_TAG_DRAGONNET` or `BT3_MATCH_URL`
names this service. One endpoint, `POST /v1/tag {v, key, op, args}`, with BT4decomp's room operations (`create`,
`join`, `queue`, `cancel`, `get`, `lease`, `leave`, `signal`, `counts`) and `poll` in place of Supabase's pushes;
`tag.js` says what each takes and answers.

- **Only admission and the WebRTC negotiation** (offers, answers, ICE candidates) pass here. The room is run by its
  owner's game; every other game talks to it directly (WebRTC data channels). No gameplay, input, chat or voice.
- **Version `140001`** (BT4, as its 1 vs 1): rooms and quick queues pair one version only, so BT3's games (`5001`)
  never meet them. A Worker that serves BT4 lists it: `ALLOWED_VERSIONS` = `40001,5001,140001` (or whatever it has, plus
  `140001`). `/v1/tag` always checks the version.
- **Players** are a random key the game makes for each session; only its SHA-256 is kept. A room lasts five minutes
  after its owner's last lease (the owner leases every minute and when a fight starts or ends: a room in a fight takes
  nobody new); a quick search two minutes after the game last asked; a message until it is polled (five minutes at
  most). Peer numbers go 1 to 10 and are not reused: a room that has had ten players is full.
- **Limits**: per player and minute, BT4decomp's (`create` 6, `join` 30, `queue` 12, `lease` 12, `signal` 240...);
  per address, 20 rooms made an hour, 4 open at a time, 30 wrong codes an hour; polls are counted in memory (300 a
  minute a player, 3,000 a minute an address) so that a poll writes nothing. A request is at most 20,000 bytes.
- **Polling**: a game polls every quarter second while it negotiates or is being admitted (a few seconds), every second
  while it owns a lobby or waits in a quick queue, every fifteen seconds otherwise (a player in a lobby, everyone in a
  fight: nobody can join then). A room of four games makes about 4,300 requests an hour while its lobby is open and
  about 1,000 an hour while it fights (polls and the owner's lease); a poll is two small queries and writes nothing
  unless messages were waiting.

### Updating a Worker for TAG TEAM

1. D1 console of the Worker's database: run `tag-schema.sql` once (new tables `tag_rooms`, `tag_members`,
   `tag_queue`, `tag_inbox`; nothing else changes).
2. Add `tag.js` to the Worker's files and replace `worker.js` (it routes `/v1/tag` and prunes old rooms in its
   scheduled run).
3. Variable `ALLOWED_VERSIONS`: add `140001`.

Without the tables `/v1/tag` answers 503 and everything else works as before.

## Tests

`node test.mjs`, `node ranked-test.mjs`, `node ranked-rematch-test.mjs`, `node ranked-series-local-test.mjs`, `node chat-test.mjs`,
`node presence-test.mjs`, `node dragonnet-test.mjs`, `node tag-test.mjs` (Node 22: `node:sqlite`, no other package).

---

**Resumen (ES):** servidor oficial: `https://mitigo-rooms.minetivacraft.workers.dev` (el Worker del fork Tenkaichi3DecompAndroidOnline); Dragon
Rage y DBT-NX apuntan ahí. Es el servicio de DBT-NX con un cambio: acepta varias versiones de netcode (`ALLOWED_VERSIONS`, p. ej.
`40001,5001`) y nunca empareja versiones distintas (salas, partida rápida y Clasificatoria). Perfiles, Elo, chat y
contador se comparten. Para actualizar: ejecutar `ranked-migrate-version.sql` y `ranked-migrate-series.sql` en D1, subir los cinco `.js` y poner
`ALLOWED_VERSIONS`. La versión `5001` = netcode 5 del PC 0.1.37 + simulación 1; solo cambia cuando cambia algo que
decide la pelea, no con cada versión del PC.

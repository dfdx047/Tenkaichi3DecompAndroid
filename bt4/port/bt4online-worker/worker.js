// BT4 Android online service (Dragon Rage): the Ranked rooms (rooms.js, Dragon Net's rooms code) and the players'
// profiles, Ranked medals, weekly seasons and permanent careers (profile.js, seasons.js), one Worker and one D1 database
// (binding DB). The game: port/src/gs/net_match.c (the Ranked queue's rooms) and port/src/gs/bt4_profile.c (the profile).
// The cron (wrangler.jsonc "triggers"): seasons that are over are closed and archived, agreeing reports left open are
// settled, old reports pruned.
import rooms from "./rooms.js";
import { PROFILE_PATHS, profileFetch, schema, maintain, sweep } from "./profile.js";

let roomsReady = false;
async function roomsSchema(env) {
    if (roomsReady) return;
    // Fast path: if rooms + profile schema are already initialized, avoid DDL writes on every cold start.
    try {
        const ver = await env.DB.prepare("SELECT v FROM meta WHERE k = 'rooms_schema_ver'").first();
        if (ver && Number(ver.v) >= 2) {
            await schema(env);
            roomsReady = true;
            return;
        }
    } catch {
        // Fresh database: fall through to create rooms tables.
    }
    await env.DB.batch([
        env.DB.prepare("CREATE TABLE IF NOT EXISTS rooms (code TEXT PRIMARY KEY, made INTEGER NOT NULL, version INTEGER NOT NULL, ip TEXT NOT NULL, host_key TEXT NOT NULL, join_key TEXT, host_name TEXT NOT NULL, join_name TEXT, host_addrs TEXT NOT NULL, join_addrs TEXT, queue TEXT, who TEXT, lobby INTEGER, loc TEXT, join_region TEXT)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS rooms_made ON rooms (made)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS rooms_ip ON rooms (ip)"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS watchers (key TEXT PRIMARY KEY, code TEXT NOT NULL, made INTEGER NOT NULL, name TEXT NOT NULL, addrs TEXT NOT NULL)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS watchers_code ON watchers (code, made)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS watchers_made ON watchers (made)"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS used (what TEXT NOT NULL, slot INTEGER NOT NULL, n INTEGER NOT NULL, PRIMARY KEY (what, slot))"),
    ]);
    await schema(env); // (ranked_rooms, which rooms.js writes, is the profile's)
    await env.DB.prepare("INSERT OR REPLACE INTO meta (k, v) VALUES ('rooms_schema_ver', 2)").run();
    roomsReady = true;
}

const CASUAL_ORIGIN = "https://bt4-casual.bt4casual-worker.workers.dev";
const CASUAL_ALWAYS = new Set(["/v1/presence", "/v1/tag", "/v1/host", "/v1/queues"]);
const CODE_PATHS = new Set(["/v1/join", "/v1/poll", "/v1/watch", "/v1/addrs", "/v1/leave", "/v1/relay"]);

async function proxyCasual(url, raw, request) {
    const headers = {
        "content-type": request.headers.get("content-type") || "application/json",
        "x-bt4-proxy": "bt4-online-v1",
    };
    const ip = request.headers.get("CF-Connecting-IP");
    if (ip) headers["x-bt4-client-ip"] = ip;
    for (const h of ["x-bt3-release", "x-bt3-time", "x-bt3-sign"]) {
        const v = request.headers.get(h);
        if (v) headers[h] = v;
    }
    return fetch(CASUAL_ORIGIN + url.pathname + url.search, { method: "POST", headers, body: raw });
}

export default {
    async fetch(request, env, ctx) {
        const url = new URL(request.url);
        if (request.method === "GET" && url.pathname === "/v1/health") {
            return new Response(JSON.stringify({ ok: true }), { headers: { "content-type": "application/json" } });
        }
        if (request.method === "POST") {
            if (CASUAL_ALWAYS.has(url.pathname)) {
                return proxyCasual(url, await request.text(), request);
            }
            if (url.pathname === "/v1/quick" || CODE_PATHS.has(url.pathname)) {
                const raw = await request.text();
                let body = null;
                try { body = JSON.parse(raw); } catch {}
                const toCasual =
                    (url.pathname === "/v1/quick" && body && body.queue !== "D20") ||
                    (CODE_PATHS.has(url.pathname) && body && typeof body.code === "string" && body.code.trim().toUpperCase().startsWith("C"));
                if (toCasual) {
                    return proxyCasual(url, raw, request);
                }
                request = new Request(request.url, { method: request.method, headers: request.headers, body: raw });
            }
        }
        if (PROFILE_PATHS.has(url.pathname)) {
            return profileFetch(request, env);
        }
        try {
            await roomsSchema(env);
        } catch (e) {
            console.error("bt4-online roomsSchema error", String(e && e.stack || e));
            return new Response(JSON.stringify({ error: "unavailable" }), { status: 503, headers: { "content-type": "application/json" } });
        }
        return rooms.fetch(request, env, ctx);
    },
    async scheduled(event, env, ctx) {
        const now = Date.now();
        await roomsSchema(env);
        await maintain(env, now);
        await sweep(env, now);
        if (typeof rooms.scheduled === "function") {
            await rooms.scheduled(event, env, ctx);
        }
    },
};

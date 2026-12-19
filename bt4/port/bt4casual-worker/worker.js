// BT4 Android casual + Tag Team + presence Worker (2nd BT4 Cloudflare account).
// Offloads /v1/tag (Tag Team WebRTC signaling), /v1/presence (online counter), and casual 1v1 room codes / lobbies /
// spectators (/v1/host, /v1/join, /v1/poll, /v1/watch, /v1/addrs, /v1/leave, /v1/relay, /v1/queues, /v1/hello) from
// bt4-online.rankedmatch.workers.dev so Ranked + Profile keep their own dedicated 100k/day quota.
import rooms from "../bt4online-worker/rooms.js";
import { tagFetch, tagPrune } from "../../../port/dragonnet/tag.js";

const PRESENCE_MS = 180000;
const json = (body, status = 200) =>
    new Response(JSON.stringify(body), {
        status,
        headers: { "content-type": "application/json", "cache-control": "no-store" },
    });

let ready = false;
async function ensureSchema(env) {
    if (ready) return;
    await env.DB.batch([
        env.DB.prepare("CREATE TABLE IF NOT EXISTS rooms (code TEXT PRIMARY KEY, made INTEGER NOT NULL, version INTEGER NOT NULL, ip TEXT NOT NULL, host_key TEXT NOT NULL, join_key TEXT, host_name TEXT NOT NULL, join_name TEXT, host_addrs TEXT NOT NULL, join_addrs TEXT, queue TEXT, who TEXT, lobby INTEGER, loc TEXT, join_region TEXT)"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS watchers (key TEXT PRIMARY KEY, code TEXT NOT NULL, made INTEGER NOT NULL, name TEXT NOT NULL, addrs TEXT NOT NULL)"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS used (what TEXT NOT NULL, slot INTEGER NOT NULL, n INTEGER NOT NULL, PRIMARY KEY (what, slot))"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS presence (who TEXT PRIMARY KEY, at INTEGER NOT NULL)"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS tag_rooms (id TEXT PRIMARY KEY, generation TEXT NOT NULL, code TEXT NOT NULL UNIQUE, owner TEXT NOT NULL, version INTEGER NOT NULL, wire TEXT NOT NULL, content TEXT NOT NULL, rules TEXT NOT NULL, capacity INTEGER NOT NULL, players INTEGER NOT NULL, next_peer INTEGER NOT NULL, joinable INTEGER NOT NULL, ip TEXT NOT NULL, made INTEGER NOT NULL, expires INTEGER NOT NULL)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS tag_rooms_expires ON tag_rooms(expires)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS tag_rooms_ip ON tag_rooms(ip, expires)"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS tag_members (who TEXT PRIMARY KEY, room TEXT NOT NULL, peer INTEGER NOT NULL, name TEXT NOT NULL, UNIQUE(room, peer))"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS tag_queue (who TEXT PRIMARY KEY, version INTEGER NOT NULL, wire TEXT NOT NULL, content TEXT NOT NULL, rules TEXT NOT NULL, name TEXT NOT NULL, joined INTEGER NOT NULL, expires INTEGER NOT NULL, ip TEXT NOT NULL, claim TEXT)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS tag_queue_match ON tag_queue(version, wire, content, rules, joined)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS tag_queue_claim ON tag_queue(claim)"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS tag_inbox (id INTEGER PRIMARY KEY AUTOINCREMENT, who TEXT NOT NULL, room TEXT NOT NULL, made INTEGER NOT NULL, event TEXT NOT NULL, body TEXT NOT NULL)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS tag_inbox_who ON tag_inbox(who, id)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS tag_inbox_room ON tag_inbox(room)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS tag_inbox_made ON tag_inbox(made)"),
    ]);
    ready = true;
}

async function handlePresence(request, env) {
    let body = {};
    try {
        body = await request.json();
    } catch {
        return json({ error: "invalid" }, 400);
    }
    const now = Date.now();
    const w = typeof body.who === "string" && /^[0-9a-z]{8,32}$/.test(body.who) ? body.who : null;
    if (!w) return json({ error: "invalid" });
    if (body.active === false) {
        await env.DB.prepare("DELETE FROM presence WHERE who = ?").bind(w).run();
    } else {
        await env.DB.prepare("INSERT INTO presence (who, at) VALUES (?, ?) ON CONFLICT (who) DO UPDATE SET at = excluded.at").bind(w, now).run();
    }
    if (Math.random() < 0.05) {
        await env.DB.prepare("DELETE FROM presence WHERE at < ?").bind(now - PRESENCE_MS).run();
    }
    const n = await env.DB.prepare("SELECT COUNT(*) AS n FROM presence WHERE at >= ?").bind(now - PRESENCE_MS).first();
    return json({ ok: true, online: n ? n.n : 0 });
}

export default {
    async fetch(request, env, ctx) {
        const url = new URL(request.url);
        if (request.method === "GET" && url.pathname === "/v1/health") {
            return json({ ok: true, service: "bt4-casual" });
        }
        try {
            await ensureSchema(env);
        } catch (e) {
            return json({ error: "unavailable" }, 503);
        }
        if (request.method === "POST" && url.pathname === "/v1/presence") {
            return handlePresence(request, env);
        }
        if (request.method === "POST" && url.pathname === "/v1/tag") {
            const raw = await request.text();
            if (raw.length > 20000) return json({ error: "too_long" }, 413);
            let body;
            try {
                body = JSON.parse(raw);
            } catch {
                return json({ error: "bad_request" }, 400);
            }
            const rawIp = request.headers.get("CF-Connecting-IP") || "0.0.0.0";
            const proxiedIp = request.headers.get("x-bt4-proxy") === "bt4-online-v1" ? (request.headers.get("x-bt4-client-ip") || "").trim() : "";
            const ip = proxiedIp || rawIp;
            return tagFetch(env, body, Math.floor(Date.now() / 1000), ip);
        }
        return rooms.fetch(request, env, ctx);
    },
    async scheduled(event, env, ctx) {
        await ensureSchema(env);
        const now = Date.now();
        await tagPrune(env, Math.floor(now / 1000));
        await env.DB.prepare("DELETE FROM presence WHERE at < ?").bind(now - PRESENCE_MS).run();
    },
};

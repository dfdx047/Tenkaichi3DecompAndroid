// BT4 CrossPlay Worker (Celular vs PC) — servidor 100% dedicado, isolado e endurecido contra bugs de sala/sync.
// Regras:
//  - Partida Rápida (/v1/quick): SOMENTE Celular (android) vs PC (pc). Nunca pareia android vs android nem pc vs pc.
//  - Salas Privadas (/v1/host lobby:false): 2 jogadores, qualquer plataforma (PC vs PC, Android vs Android, Celular vs PC).
//  - Lobbies (/v1/host lobby:true): até 8 jogadores + espectadores, qualquer plataforma, sem derrubar o lobby quando um convidado sai.
//  - Códigos com prefixo 'X' (ex.: X4K9MP).
//  - Suporte nativo a NAT traversal (seen=IP no host E no joiner) + TURN Relay (Cloudflare Calls TURN quando TURN_KEY_ID/TOKEN configurados).

const ROOM_TTL = 900;        // 15 min sem heartbeat (renovado no /v1/poll para lobbies longos)
const QUEUE_TTL = 180;       // 3 min na fila rápida
const PRESENCE_MS = 180000;  // 3 min online
const MAX_PER_IP = 12;       // CGNAT 4G/5G compartilha IP entre vários celulares
const MAX_LOBBY_PLAYERS = 8;
const MAX_LOBBY_WATCHERS = 8;
const QUICK_PER_HOUR = 180;
const ALPHABET = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
const QUEUES = new Set(["S", "T", "D10", "D15", "X1", "XT"]);

const json = (body, status = 200) =>
    new Response(JSON.stringify(body), {
        status,
        headers: { "content-type": "application/json", "cache-control": "no-store" },
    });

function randStr(len) {
    const b = new Uint8Array(len);
    crypto.getRandomValues(b);
    let out = "";
    for (let i = 0; i < len; i++) out += ALPHABET[b[i] % ALPHABET.length];
    return out;
}

function cleanPlatform(p) {
    if (typeof p !== "string") return "";
    const s = p.trim().toLowerCase();
    if (s === "android" || s === "mobile" || s === "celular") return "android";
    if (s === "pc" || s === "windows" || s === "linux" || s === "desktop") return "pc";
    return "";
}

function oppositePlatform(p) {
    return p === "android" ? "pc" : p === "pc" ? "android" : "";
}

function cleanName(n) {
    return typeof n === "string" ? n.replace(/[^\x20-\x7e\u00c0-\u024f]/g, "").trim().slice(0, 24) || "Player" : "Player";
}

function cleanAddrs(a) {
    if (!Array.isArray(a)) return [];
    return a.filter((x) => typeof x === "string" && x.length > 0 && x.length <= 64).slice(0, 6);
}

function withSeenIp(addrs, ip) {
    const list = cleanAddrs(addrs);
    if (/^[0-9.]{7,15}$/.test(ip) || (ip && ip.includes(":") && ip.length <= 45)) {
        const tag = "seen=" + ip;
        if (!list.includes(tag)) list.push(tag);
    }
    return list;
}

function cleanCode(c) {
    return typeof c === "string" ? c.replace(/[^A-Za-z0-9]/g, "").toUpperCase().slice(0, 8) : "";
}

function isPrivate(addr) {
    const host = addr.startsWith("[") ? addr.slice(1).split("]")[0] : addr.split(":")[0];
    return /^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.|127\.|fe80:|fc|fd|::1$)/i.test(host);
}

function shown(addrs, same) {
    return addrs.filter((a) => a !== "same=1" && (same || !isPrivate(a)));
}

function allowedVersion(env, v) {
    if (!Number.isInteger(v) || v <= 0) return false;
    const raw = String(env.ALLOWED_VERSIONS || "").trim();
    if (!raw) return true;
    return raw.split(",").map((s) => Number(s.trim())).includes(v);
}

async function getTurnCreds(env) {
    if (!env.TURN_KEY_ID || !env.TURN_KEY_TOKEN) {
        return { noRelay: "TURN_KEY_ID not configured on bt4-crossplay" };
    }
    try {
        const res = await fetch(
            `https://rtc.live.cloudflare.com/v1/turn/keys/${env.TURN_KEY_ID}/credentials/generate-ice-servers`,
            {
                method: "POST",
                headers: {
                    Authorization: `Bearer ${env.TURN_KEY_TOKEN}`,
                    "Content-Type": "application/json",
                },
                body: JSON.stringify({ ttl: 3600 }),
            }
        );
        if (!res.ok) return { noRelay: "turn_http_" + res.status };
        const data = await res.json();
        const ice = Array.isArray(data.iceServers) ? data.iceServers[0] : data.iceServers;
        if (!ice || !ice.username || !ice.credential) return { noRelay: "turn_bad_response" };
        return {
            turn: {
                server: "turn.cloudflare.com:3478",
                username: ice.username,
                credential: ice.credential,
            },
        };
    } catch {
        return { noRelay: "turn_fetch_error" };
    }
}

let ready = false;
async function ensureSchema(env) {
    if (ready) return;
    await env.DB.batch([
        env.DB.prepare(
            "CREATE TABLE IF NOT EXISTS crossplay_rooms (" +
            "code TEXT PRIMARY KEY, made INTEGER NOT NULL, version INTEGER NOT NULL, ip TEXT NOT NULL, " +
            "host_key TEXT NOT NULL, join_key TEXT, host_name TEXT NOT NULL, join_name TEXT, " +
            "host_platform TEXT NOT NULL, join_platform TEXT, " +
            "host_addrs TEXT NOT NULL, join_addrs TEXT, queue TEXT, who TEXT, lobby INTEGER NOT NULL DEFAULT 0)"
        ),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS cp_rooms_made ON crossplay_rooms (made)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS cp_rooms_queue ON crossplay_rooms (queue, version, host_platform, made)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS cp_rooms_ip ON crossplay_rooms (ip)"),
        env.DB.prepare(
            "CREATE TABLE IF NOT EXISTS crossplay_members (" +
            "key TEXT PRIMARY KEY, code TEXT NOT NULL, made INTEGER NOT NULL, ip TEXT NOT NULL, " +
            "name TEXT NOT NULL, platform TEXT NOT NULL, addrs TEXT NOT NULL, spectator INTEGER NOT NULL DEFAULT 0)"
        ),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS cp_members_code ON crossplay_members (code, made)"),
        env.DB.prepare("CREATE INDEX IF NOT EXISTS cp_members_made ON crossplay_members (made)"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS crossplay_used (what TEXT NOT NULL, slot INTEGER NOT NULL, n INTEGER NOT NULL, PRIMARY KEY (what, slot))"),
        env.DB.prepare("CREATE TABLE IF NOT EXISTS crossplay_presence (who TEXT PRIMARY KEY, platform TEXT NOT NULL, at INTEGER NOT NULL)"),
    ]);
    ready = true;
}

async function countUse(env, what, slot) {
    await env.DB.prepare("INSERT INTO crossplay_used (what, slot, n) VALUES (?, ?, 1) ON CONFLICT (what, slot) DO UPDATE SET n = n + 1").bind(what, slot).run();
    const row = await env.DB.prepare("SELECT n FROM crossplay_used WHERE what = ? AND slot = ?").bind(what, slot).first();
    return row ? row.n : 1;
}

async function prune(env, nowSec) {
    await env.DB.batch([
        env.DB.prepare("DELETE FROM crossplay_rooms WHERE made < ?").bind(nowSec - ROOM_TTL),
        env.DB.prepare("DELETE FROM crossplay_rooms WHERE queue IS NOT NULL AND join_key IS NULL AND made < ?").bind(nowSec - QUEUE_TTL),
        env.DB.prepare("DELETE FROM crossplay_members WHERE made < ?").bind(nowSec - ROOM_TTL),
        env.DB.prepare("DELETE FROM crossplay_used WHERE slot < ?").bind(nowSec - 7200),
        env.DB.prepare("DELETE FROM crossplay_presence WHERE at < ?").bind(nowSec * 1000 - PRESENCE_MS),
    ]);
}

async function makeRoom(env, { ip, nowSec, v, name, platform, addrs, queue, who, lobby }) {
    const key = randStr(24);
    const hostAddrs = withSeenIp(addrs, ip);
    for (let attempt = 0; attempt < 8; attempt++) {
        const code = "X" + randStr(5);
        try {
            await env.DB.prepare(
                "INSERT INTO crossplay_rooms (code, made, version, ip, host_key, host_name, host_platform, host_addrs, queue, who, lobby) " +
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
            ).bind(code, nowSec, v, ip, key, name, platform, JSON.stringify(hostAddrs), queue, who, lobby ? 1 : 0).run();
            return { code, key };
        } catch (e) {
            if (!String(e).includes("UNIQUE")) throw e;
        }
    }
    return null;
}

async function joinRoom(env, room, { ip, name, platform, addrs }) {
    const key = randStr(24);
    const same = ip !== "" && ip === room.ip;
    const hostAddrs = JSON.parse(room.host_addrs || "[]");
    const kept = withSeenIp(shown(addrs, same), ip);
    if (same) kept.push("same=1");
    const res = await env.DB.prepare(
        "UPDATE crossplay_rooms SET join_key = ?, join_name = ?, join_platform = ?, join_addrs = ? WHERE code = ? AND join_key IS NULL"
    ).bind(key, name, platform, JSON.stringify(kept), room.code).run();
    if (!res.meta || res.meta.changes !== 1) return null;
    return {
        key,
        you: ip,
        peer: { name: room.host_name, platform: room.host_platform, addrs: shown(hostAddrs, same) },
    };
}

async function listLobbyMembers(env, code, roomIp, nowSec) {
    const rows = (await env.DB.prepare(
        "SELECT key, name, platform, addrs, ip, spectator FROM crossplay_members WHERE code = ? AND made >= ? ORDER BY made ASC"
    ).bind(code, nowSec - ROOM_TTL).all()).results;
    return rows.map((m) => ({
        name: m.name,
        platform: m.platform,
        spectator: Boolean(m.spectator),
        addrs: shown(JSON.parse(m.addrs || "[]"), roomIp !== "" && m.ip === roomIp),
    }));
}

export default {
    async fetch(request, env) {
        const url = new URL(request.url);
        if (request.method === "GET" && (url.pathname === "/v1/health" || url.pathname === "/")) {
            return json({
                ok: true,
                service: "bt4-crossplay",
                mode: "android-vs-pc",
                relayReady: Boolean(env.TURN_KEY_ID && env.TURN_KEY_TOKEN),
            });
        }
        if (request.method !== "POST" || !url.pathname.startsWith("/v1/")) {
            return json({ error: "bad request" }, 404);
        }
        let body;
        try {
            const raw = await request.text();
            if (raw.length > 16384) return json({ error: "too_large" }, 413);
            body = JSON.parse(raw || "{}");
        } catch {
            return json({ error: "bad request" }, 400);
        }
        if (!body || typeof body !== "object" || Array.isArray(body)) {
            return json({ error: "bad request" }, 400);
        }

        await ensureSchema(env);
        const nowMs = Date.now();
        const nowSec = Math.floor(nowMs / 1000);
        const ip = request.headers.get("CF-Connecting-IP") || "0.0.0.0";
        const what = url.pathname.slice(4);

        if (Math.random() < 0.05) {
            await prune(env, nowSec).catch(() => {});
        }

        // ---------------- /v1/presence ----------------
        if (what === "presence") {
            const who = typeof body.who === "string" && /^[0-9a-zA-Z_-]{8,32}$/.test(body.who) ? body.who : null;
            const platform = cleanPlatform(body.platform) || "unknown";
            if (!who) return json({ error: "invalid" }, 400);
            if (body.active === false) {
                await env.DB.prepare("DELETE FROM crossplay_presence WHERE who = ?").bind(who).run();
            } else {
                await env.DB.prepare("INSERT INTO crossplay_presence (who, platform, at) VALUES (?, ?, ?) ON CONFLICT (who) DO UPDATE SET platform = excluded.platform, at = excluded.at")
                    .bind(who, platform, nowMs).run();
            }
            const rows = (await env.DB.prepare("SELECT platform, COUNT(*) AS n FROM crossplay_presence WHERE at >= ? GROUP BY platform").bind(nowMs - PRESENCE_MS).all()).results;
            const counts = { android: 0, pc: 0 };
            let total = 0;
            for (const r of rows) {
                total += r.n;
                if (r.platform === "android" || r.platform === "pc") counts[r.platform] = r.n;
            }
            return json({ ok: true, online: total, android: counts.android, pc: counts.pc });
        }

        // ---------------- /v1/queues ----------------
        if (what === "queues") {
            if (!allowedVersion(env, body.v)) return json({ error: "version" }, 409);
            const rows = (await env.DB.prepare(
                "SELECT queue, host_platform, COUNT(*) AS n FROM crossplay_rooms WHERE queue IS NOT NULL AND join_key IS NULL AND version = ? AND made >= ? GROUP BY queue, host_platform"
            ).bind(body.v, nowSec - QUEUE_TTL).all()).results;
            const waiting = { S: { android: 0, pc: 0 }, T: { android: 0, pc: 0 }, total: { android: 0, pc: 0 } };
            for (const r of rows) {
                if (!waiting[r.queue]) waiting[r.queue] = { android: 0, pc: 0 };
                if (r.host_platform === "android" || r.host_platform === "pc") {
                    waiting[r.queue][r.host_platform] += r.n;
                    waiting.total[r.host_platform] += r.n;
                }
            }
            return json({ ok: true, waiting });
        }

        // ---------------- /v1/quick (CROSSPLAY ESTRITO: APENAS ANDROID VS PC!) ----------------
        if (what === "quick") {
            if (!allowedVersion(env, body.v)) return json({ error: "version" }, 409);
            const platform = cleanPlatform(body.platform);
            if (!platform) return json({ error: "platform", detail: "Informe platform: 'android' ou 'pc'" }, 400);
            const oppPlatform = oppositePlatform(platform);
            const queue = QUEUES.has(body.queue) ? body.queue : "S";
            const who = typeof body.who === "string" && body.who.length >= 4 ? body.who.slice(0, 32) : randStr(16);
            const name = cleanName(body.name);
            const addrs = cleanAddrs(body.addrs);

            // Se já tem uma sala esperando na fila, reaproveita (e devolve peer completo se já pareou!)
            const own = await env.DB.prepare("SELECT * FROM crossplay_rooms WHERE who = ? AND queue = ? AND version = ? AND made >= ?")
                .bind(who, queue, body.v, nowSec - QUEUE_TTL).first();
            if (own && own.join_key) {
                const relay = await getTurnCreds(env);
                return json({
                    role: "host",
                    code: own.code,
                    key: own.host_key,
                    you: ip,
                    platform,
                    joined: true,
                    peer: {
                        name: own.join_name,
                        platform: own.join_platform,
                        addrs: JSON.parse(own.join_addrs || "[]"),
                    },
                    ...relay,
                });
            }
            if (!own) {
                if ((await countUse(env, "quick:" + ip, nowSec - (nowSec % 3600))) > QUICK_PER_HOUR) {
                    return json({ error: "busy" }, 429);
                }
                await env.DB.prepare("DELETE FROM crossplay_rooms WHERE who = ? AND queue IS NOT NULL AND join_key IS NULL").bind(who).run();
            }

            // REGRA CENTRAL DO CROSSPLAY: só busca adversários da OUTRA plataforma (android <-> pc)!
            for (let attempt = 0; attempt < 3; attempt++) {
                const candidate = await env.DB.prepare(
                    "SELECT * FROM crossplay_rooms WHERE queue = ? AND version = ? AND join_key IS NULL AND host_platform = ? AND who <> ? AND made >= ? ORDER BY made ASC LIMIT 1"
                ).bind(queue, body.v, oppPlatform, who, nowSec - QUEUE_TTL).first();
                if (!candidate) break;
                const joined = await joinRoom(env, candidate, { ip, name, platform, addrs });
                if (joined) {
                    if (own) await env.DB.prepare("DELETE FROM crossplay_rooms WHERE code = ? AND join_key IS NULL").bind(own.code).run();
                    const relay = await getTurnCreds(env);
                    return json({ role: "join", code: candidate.code, platform, ...joined, ...relay });
                }
            }

            const hostAddrs = withSeenIp(addrs, ip);
            if (own) {
                await env.DB.prepare("UPDATE crossplay_rooms SET made = ?, host_addrs = ? WHERE code = ?").bind(nowSec, JSON.stringify(hostAddrs), own.code).run();
                return json({ role: "host", code: own.code, key: own.host_key, you: ip, platform, waitingFor: oppPlatform });
            }
            const created = await makeRoom(env, { ip, nowSec, v: body.v, name, platform, addrs, queue, who, lobby: false });
            if (!created) return json({ error: "busy" }, 503);
            const relay = await getTurnCreds(env);
            return json({ role: "host", ...created, you: ip, platform, waitingFor: oppPlatform, ...relay });
        }

        // ---------------- /v1/host (SALAS E LOBBIES: QUALQUER PLATAFORMA!) ----------------
        if (what === "host") {
            if (!allowedVersion(env, body.v)) return json({ error: "version" }, 409);
            const active = await env.DB.prepare("SELECT COUNT(*) AS n FROM crossplay_rooms WHERE ip = ? AND made >= ?").bind(ip, nowSec - ROOM_TTL).first();
            if (active && active.n >= MAX_PER_IP) return json({ error: "busy" }, 429);
            const platform = cleanPlatform(body.platform) || "unknown";
            const isLobby = Boolean(body.lobby);
            const created = await makeRoom(env, {
                ip, nowSec, v: body.v,
                name: cleanName(body.name),
                platform,
                addrs: cleanAddrs(body.addrs),
                queue: null,
                who: null,
                lobby: isLobby,
            });
            if (!created) return json({ error: "busy" }, 503);
            const relay = await getTurnCreds(env);
            return json({ ...created, you: ip, platform, lobby: isLobby, maxPlayers: isLobby ? MAX_LOBBY_PLAYERS : 2, ...relay });
        }

        // ---------------- /v1/join (SALAS 2P E LOBBIES ATÉ 8P + ESPECTADORES: QUALQUER PLATAFORMA!) ----------------
        if (what === "join") {
            if (!allowedVersion(env, body.v)) return json({ error: "version" }, 409);
            const code = cleanCode(body.code);
            if (!code) return json({ error: "bad request" }, 400);
            const room = await env.DB.prepare("SELECT * FROM crossplay_rooms WHERE code = ? AND made >= ?").bind(code, nowSec - ROOM_TTL).first();
            if (!room) return json({ error: "no room" }, 404);
            if (room.version !== body.v) return json({ error: "version" }, 409);
            const platform = cleanPlatform(body.platform) || "unknown";
            const name = cleanName(body.name);
            const addrs = cleanAddrs(body.addrs);
            const same = ip !== "" && ip === room.ip;
            const hostAddrs = JSON.parse(room.host_addrs || "[]");
            const relay = await getTurnCreds(env);

            // Modo LOBBY: aceita até 8 jogadores + até 8 espectadores simultâneos!
            if (room.lobby) {
                const isSpec = Boolean(body.spectator);
                const countRow = await env.DB.prepare(
                    "SELECT COUNT(*) AS n FROM crossplay_members WHERE code = ? AND spectator = ? AND made >= ?"
                ).bind(code, isSpec ? 1 : 0, nowSec - ROOM_TTL).first();
                const limit = isSpec ? MAX_LOBBY_WATCHERS : (MAX_LOBBY_PLAYERS - 1); // -1 porque o host já ocupa 1 vaga
                if (countRow && countRow.n >= limit) {
                    return json({ error: "full" }, 409);
                }
                const memberKey = randStr(24);
                const kept = withSeenIp(shown(addrs, same), ip);
                if (same) kept.push("same=1");
                await env.DB.prepare(
                    "INSERT INTO crossplay_members (key, code, made, ip, name, platform, addrs, spectator) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"
                ).bind(memberKey, code, nowSec, ip, name, platform, JSON.stringify(kept), isSpec ? 1 : 0).run();
                // Atualiza heartbeat do lobby
                await env.DB.prepare("UPDATE crossplay_rooms SET made = ? WHERE code = ?").bind(nowSec, code).run();
                const members = await listLobbyMembers(env, code, room.ip, nowSec);
                return json({
                    code,
                    key: memberKey,
                    you: ip,
                    platform,
                    lobby: true,
                    spectator: isSpec,
                    peer: { name: room.host_name, platform: room.host_platform, addrs: shown(hostAddrs, same) },
                    members,
                    ...relay,
                });
            }

            // Sala privada 1v1 (2 jogadores)
            if (room.join_key) return json({ error: "full" }, 409);
            const joined = await joinRoom(env, room, { ip, name, platform, addrs });
            if (!joined) return json({ error: "full" }, 409);
            return json({ code, platform, lobby: false, ...joined, ...relay });
        }

        // ---------------- /v1/poll (com heartbeat de sala/lobby ativo!) ----------------
        if (what === "poll") {
            const code = cleanCode(body.code), key = typeof body.key === "string" ? body.key : "";
            if (!code || !key) return json({ error: "bad request" }, 400);
            const room = await env.DB.prepare("SELECT * FROM crossplay_rooms WHERE code = ? AND made >= ?").bind(code, nowSec - ROOM_TTL).first();
            if (!room) return json({ error: "no room" }, 404);

            // Renova heartbeat do room para não expirar no meio de sessões ativas (não renova fila rápida vazia além do QUEUE_TTL)
            if (!room.queue || room.join_key) {
                await env.DB.prepare("UPDATE crossplay_rooms SET made = ? WHERE code = ?").bind(nowSec, code).run();
            }

            if (room.lobby) {
                const isHost = room.host_key === key;
                if (!isHost) {
                    const mem = await env.DB.prepare("SELECT key FROM crossplay_members WHERE code = ? AND key = ?").bind(code, key).first();
                    if (!mem) return json({ error: "bad key" }, 403);
                    await env.DB.prepare("UPDATE crossplay_members SET made = ? WHERE key = ?").bind(nowSec, key).run();
                }
                const members = await listLobbyMembers(env, code, room.ip, nowSec);
                const same = ip !== "" && ip === room.ip;
                return json({
                    waiting: members.filter((m) => !m.spectator).length === 0,
                    lobby: true,
                    platform: room.host_platform,
                    host: { name: room.host_name, platform: room.host_platform, addrs: shown(JSON.parse(room.host_addrs || "[]"), same) },
                    members,
                });
            }

            if (room.host_key === key) {
                if (!room.join_key) return json({ waiting: true, platform: room.host_platform });
                return json({
                    waiting: false,
                    peer: { name: room.join_name, platform: room.join_platform, addrs: JSON.parse(room.join_addrs || "[]") },
                });
            }
            if (room.join_key === key) {
                const same = ip !== "" && ip === room.ip;
                return json({
                    waiting: false,
                    peer: { name: room.host_name, platform: room.host_platform, addrs: shown(JSON.parse(room.host_addrs || "[]"), same) },
                });
            }
            return json({ error: "bad key" }, 403);
        }

        // ---------------- /v1/leave (guest saindo do lobby NÃO derruba a sala do anfitrião!) ----------------
        if (what === "leave") {
            const code = cleanCode(body.code), key = typeof body.key === "string" ? body.key : "";
            if (!code || !key) return json({ error: "bad request" }, 400);
            const room = await env.DB.prepare("SELECT host_key, join_key, lobby FROM crossplay_rooms WHERE code = ?").bind(code).first();
            if (!room) return json({ ok: true });

            if (room.host_key === key) {
                // Só o anfitrião fecha a sala/lobby inteiro
                await env.DB.batch([
                    env.DB.prepare("DELETE FROM crossplay_members WHERE code = ?").bind(code),
                    env.DB.prepare("DELETE FROM crossplay_rooms WHERE code = ?").bind(code),
                ]);
                return json({ ok: true, closed: true });
            }
            if (room.lobby) {
                // Convidado/espectador sai só da sua vaga — o lobby continua vivo!
                await env.DB.prepare("DELETE FROM crossplay_members WHERE code = ? AND key = ?").bind(code, key).run();
                return json({ ok: true, closed: false });
            }
            if (room.join_key === key) {
                // Em sala privada 1v1, convidado saindo libera a vaga pro host receber outro jogador
                await env.DB.prepare("UPDATE crossplay_rooms SET join_key = NULL, join_name = NULL, join_platform = NULL, join_addrs = NULL WHERE code = ? AND join_key = ?")
                    .bind(code, key).run();
                return json({ ok: true, closed: false });
            }
            return json({ ok: true });
        }

        return json({ error: "bad request" }, 404);
    },

    async scheduled(_event, env) {
        await ensureSchema(env);
        await prune(env, Math.floor(Date.now() / 1000));
    },
};

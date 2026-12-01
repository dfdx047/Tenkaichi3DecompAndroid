import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { fileURLToPath } from "node:url";
import { createDatabase } from "./db.js";
import { createRequire } from "node:module";
import { createBt4Tag } from "./bt4-tag.js";
import { WebSocketServer } from "ws";
const maxmind = createRequire(import.meta.url)("maxmind");

const here = new URL(".", import.meta.url);
const bt4Tag = createBt4Tag();
async function loadWorker(path) {
    const source = await readFile(new URL(path, here), "utf8");
    // Import from source text so the parent repository does not need a package.json or module-mode change.
    const url = `data:text/javascript;base64,${Buffer.from(source).toString("base64")}`;
    return (await import(url)).default;
}
const worker = await loadWorker("../matchmaking/worker.js");
const tagWorker = await loadWorker("../tagnet-worker/worker.js");
const schemaPaths = [
    fileURLToPath(new URL("../matchmaking/schema.sql", here)),
    fileURLToPath(new URL("../tagnet-worker/schema.sql", here)),
];
let geo = null;
try { geo = await maxmind.open(process.env.GEO_DB || "/var/lib/dragonnet/dbip-city.mmdb"); } catch (e) { console.error("geo off:", e.message); }
const DB = createDatabase(process.env.DB_PATH || "./matchmaking.sqlite", schemaPaths);
const env = {
    DB,
    BUILD_KEYS: process.env.BUILD_KEYS,
    REQUIRE_KEY: process.env.REQUIRE_KEY,
    MIN_RELEASE: process.env.MIN_RELEASE,
    LATEST_RELEASE: process.env.LATEST_RELEASE,
    ADMIN_KEY: process.env.ADMIN_KEY,
};
const tagEnv = {
    DB,
    BUILD_KEYS: process.env.BUILD_KEYS,
    REQUIRE_KEY: process.env.TAG_REQUIRE_KEY,
    ALLOWED_VERSIONS: process.env.TAG_ALLOWED_VERSIONS,
    MAX_MEMBERS: process.env.TAG_MAX_MEMBERS,
};

function loopback(address) {
    return address === "127.0.0.1" || address === "::1" || address === "::ffff:127.0.0.1";
}

function clientIp(req) {
    const socketIp = req.socket.remoteAddress || "";
    const forwarded = loopback(socketIp) ? req.headers["x-forwarded-for"] : "";
    const first = Array.isArray(forwarded) ? forwarded[0] : forwarded;
    return typeof first === "string" && first.split(",")[0].trim() || socketIp;
}

async function requestBody(req) {
    const parts = [];
    for await (const part of req) parts.push(part);
    return Buffer.concat(parts);
}

const server = createServer(async (req, res) => {
    try {
        const headers = new Headers();
        for (const [name, value] of Object.entries(req.headers)) {
            if (Array.isArray(value)) value.forEach((v) => headers.append(name, v));
            else if (value !== undefined) headers.set(name, value);
        }
        headers.set("cf-connecting-ip", clientIp(req));

        const body = await requestBody(req);
        const init = { method: req.method, headers };
        if (req.method !== "GET" && req.method !== "HEAD") {
            init.body = body;
            init.duplex = "half";
        }
        const url = new URL(req.url || "/", `http://${req.headers.host || "127.0.0.1:8787"}`);
        if (url.pathname === "/v1/tag") {
            // BT4's Tag Team signaling stays out of both workers and both SQLite schemas.
            const result = bt4Tag.handle(body, headers.get("cf-connecting-ip") || "", req.method);
            res.writeHead(result.status, result.headers);
            res.end(JSON.stringify(result.body));
            return;
        }
        const tag = url.pathname.startsWith("/tag/v1/");
        const request = new Request(url, init);
        let cf = {};
        try {
            const g = geo ? geo.get(headers.get("cf-connecting-ip")) : null;
            if (g) cf = { latitude: g.location?.latitude, longitude: g.location?.longitude, country: g.country?.iso_code, continent: g.continent?.code };
        } catch {}
        Object.defineProperty(request, "cf", { value: cf });
        const ctx = { waitUntil(p) { Promise.resolve(p).catch(console.error); } };
        const response = await (tag ? tagWorker : worker).fetch(request, tag ? tagEnv : env, ctx);
        res.writeHead(response.status, Object.fromEntries(response.headers.entries()));
        res.end(Buffer.from(await response.arrayBuffer()));
    } catch (error) {
        console.error(error);
        if (!res.headersSent) res.writeHead(500, { "content-type": "application/json" });
        res.end('{"error":"internal error"}');
    }
});

/* The Tag Team room relay. It deliberately stays in this process: the Node adapter has one SQLite database and
   one listener, so an authenticated socket can be associated with its room without exposing its key to the relay. */
const RELAY_ROOM_IDLE = 300;
const RELAY_MEMBER_KEEP = 300;
const RELAY_MAX_SOCKETS = 20; // host plus the tag worker's default maximum of 19 members
const RELAY_MAX_IP_SOCKETS = 4; // four phones may legitimately share a carrier NAT
const relayRooms = new Map(); // code -> { sockets: Set<WebSocket>, byTag: Map<string, WebSocket>, ips: Map<string, number> }
const relayMeta = new WeakMap();
const relayServer = new WebSocketServer({ noServer: true, maxPayload: 2048, perMessageDeflate: false, clientTracking: false });

function relayLog(kind, meta, n) {
    console.log(`relay ${kind} ${meta.tag} sala=${meta.code.slice(0, 3)} n=${n}`);
}

function rejectUpgrade(socket, status) {
    const text = status === 404 ? "Not Found" : status === 429 ? "Too Many Requests" : "Bad Request";
    socket.write(`HTTP/1.1 ${status} ${text}\r\nConnection: close\r\nContent-Length: 0\r\n\r\n`);
    socket.destroy();
}

async function relayIdentity(url) {
    const code = url.searchParams.get("code") || "";
    const key = url.searchParams.get("key") || "";
    // Reject before SQLite: quick-room codes have six digits and room/member keys are 32 lower-case hex digits.
    if (!/^\d{6}$/.test(code) || !/^[0-9a-f]{32}$/.test(key)) return null;
    const now = Math.floor(Date.now() / 1000);
    const room = await DB.prepare("SELECT code, host_key, touched FROM tag_rooms WHERE code = ?").bind(code).first();
    if (!room || room.touched < now - RELAY_ROOM_IDLE) return null;
    if (room.host_key === key) return { code, tag: "h" };
    const member = await DB.prepare("SELECT id, touched FROM tag_members WHERE code = ? AND key = ?").bind(code, key).first();
    if (!member || member.touched < now - RELAY_MEMBER_KEEP || member.id < 1 || member.id > 255) return null;
    return { code, tag: `m${member.id}` };
}

function relayRoom(code) {
    let room = relayRooms.get(code);
    if (!room) {
        room = { sockets: new Set(), byTag: new Map(), ips: new Map() };
        relayRooms.set(code, room);
    }
    return room;
}

function detachRelay(ws) {
    const meta = relayMeta.get(ws);
    if (!meta || meta.closed) return;
    meta.closed = true;
    const { room } = meta;
    room.sockets.delete(ws);
    if (room.byTag.get(meta.tag) === ws) room.byTag.delete(meta.tag);
    const count = (room.ips.get(meta.ip) || 1) - 1;
    if (count > 0) room.ips.set(meta.ip, count);
    else room.ips.delete(meta.ip);
    relayLog("close", meta, room.sockets.size);
    if (room.sockets.size === 0) relayRooms.delete(meta.code);
}

function closeRoomRelay(code, reason = "room closed") {
    const room = relayRooms.get(code);
    if (!room) return;
    for (const ws of room.sockets) {
        const meta = relayMeta.get(ws);
        if (meta) meta.closing = true;
        try { ws.close(1001, reason); } catch {}
    }
}

function attachRelay(ws, identity, ip) {
    const room = relayRoom(identity.code);
    const old = room.byTag.get(identity.tag);
    if (old) {
        const oldMeta = relayMeta.get(old);
        if (oldMeta) oldMeta.closing = true;
        try { old.close(1000, "replaced"); } catch {}
    }
    const meta = { ...identity, ip, room, alive: true, closed: false, closing: false };
    relayMeta.set(ws, meta);
    room.sockets.add(ws);
    room.byTag.set(meta.tag, ws);
    room.ips.set(ip, (room.ips.get(ip) || 0) + 1);
    relayLog("connect", meta, room.sockets.size);

    ws.on("pong", () => { meta.alive = true; });
    ws.on("close", () => detachRelay(ws));
    ws.on("error", () => {}); // close is responsible for removing the socket from the room
    ws.on("message", (data, isBinary) => {
        if (!isBinary || !Buffer.isBuffer(data) || data.length < 2 || data.length > 2048) return;
        if (meta.tag === "h") {
            const id = data[0];
            if (id < 1 || id > 255) return;
            const target = room.byTag.get(`m${id}`);
            if (target && target.readyState === 1) {
                try { target.send(data.subarray(1), { binary: true }); } catch {}
            }
        } else {
            const host = room.byTag.get("h");
            if (host && host.readyState === 1) {
                const out = Buffer.allocUnsafe(data.length + 1);
                out[0] = Number(meta.tag.slice(1));
                data.copy(out, 1);
                try { host.send(out, { binary: true }); } catch {}
            }
        }
    });
}

server.on("upgrade", (req, socket, head) => {
    void (async () => {
        let url;
        try { url = new URL(req.url || "/", `http://${req.headers.host || "127.0.0.1:8787"}`); } catch { rejectUpgrade(socket, 400); return; }
        if (url.pathname !== "/tag/v1/ws") { rejectUpgrade(socket, 404); return; }
        const identity = await relayIdentity(url);
        if (!identity) { rejectUpgrade(socket, 404); return; }
        const ip = clientIp(req);
        const room = relayRooms.get(identity.code);
        const replacing = room?.byTag.has(identity.tag);
        if (!replacing && room && (room.sockets.size >= RELAY_MAX_SOCKETS || (room.ips.get(ip) || 0) >= RELAY_MAX_IP_SOCKETS)) {
            rejectUpgrade(socket, 429);
            return;
        }
        relayServer.handleUpgrade(req, socket, head, (ws) => relayServer.emit("connection", ws, identity, ip));
    })().catch((error) => {
        console.error("relay upgrade:", error.message);
        rejectUpgrade(socket, 400);
    });
});

relayServer.on("connection", attachRelay);

const relayHeartbeat = setInterval(() => {
    for (const room of relayRooms.values()) for (const ws of room.sockets) {
        const meta = relayMeta.get(ws);
        if (!meta || meta.closing) continue;
        if (!meta.alive) {
            try { ws.terminate(); } catch {}
            continue;
        }
        meta.alive = false;
        try { ws.ping(); } catch { try { ws.terminate(); } catch {} }
    }
}, 30000);
relayHeartbeat.unref();

let relaySweeping = false;
const relaySweep = setInterval(() => {
    void (async () => {
        if (relaySweeping) return;
        relaySweeping = true;
        try {
            const now = Math.floor(Date.now() / 1000);
            for (const code of relayRooms.keys()) {
                const room = await DB.prepare("SELECT touched FROM tag_rooms WHERE code = ?").bind(code).first();
                if (!room || room.touched < now - RELAY_ROOM_IDLE) closeRoomRelay(code);
            }
        } finally {
            relaySweeping = false;
        }
    })().catch((error) => console.error("relay sweep:", error.message));
}, 45000);
relaySweep.unref();

const listenPort = Number(process.env.PORT || 8787);
server.listen(listenPort, "127.0.0.1", () => {
    const address = server.address();
    const port = typeof address === "object" && address ? address.port : listenPort;
    console.log(`matchmaking listening on http://127.0.0.1:${port}`);
});

function shutdown() {
    clearInterval(relayHeartbeat);
    clearInterval(relaySweep);
    for (const code of relayRooms.keys()) closeRoomRelay(code, "server stopping");
    relayServer.close();
    server.close(() => {
        bt4Tag.close();
        DB.close();
        process.exit(0);
    });
}
process.on("SIGINT", shutdown);
process.on("SIGTERM", shutdown);

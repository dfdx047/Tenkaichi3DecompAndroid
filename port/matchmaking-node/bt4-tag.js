// POST /v1/tag for BT4's DRNET_BT4_VERSION rooms. In-memory only: no D1/SQLite tables.
// Contract from bt4/port/src/gs/dragonnet_tag.cpp and tag_team_p2p.cpp.
import { createHash, randomInt, randomUUID } from "node:crypto";

const VERSION = 140001; // dragonnet_tag.cpp:32
const MAX_BODY = 19000; // dragonnet_tag.cpp:71
const ROOM_IDLE_MS = 30 * 60 * 1000; // bt4/port/include/online_room_policy.h:7
const QUEUE_TTL_MS = 90_000;
const SWEEP_MS = 1000;
const RATE_WINDOW_MS = 10_000;
const RATE_MAX = 120;
const ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; // tag_team_net.c:661
const RULES = ["ffa6-114", "2v2-114", "5v5-114"]; // tag_team_p2p.cpp:247
const QUICK = { "ffa6-114": 6, "2v2-114": 4, "5v5-114": 10 }; // port/dragonnet/tag.js:46
const COUNT_KEYS = ["F6", "T2", "T5"]; // dragonnet_tag.cpp:143
const OPS = new Set([
    "create", "join", "get", "get_signals", "lease", "leave", "queue", "cancel", "signal", "poll", "counts",
]);

const reply = (status, body) => ({ status, body, headers: { "content-type": "application/json" } });
const keyHash = (key) => createHash("sha256").update(String(key)).digest("hex");
const nameOf = (value) => String(value ?? "").slice(0, 19);
const safeAfter = (value) => (Number.isSafeInteger(value) && value >= 0 ? value : 0);
const str = (value) => (typeof value === "string" ? value : "");

function code6() {
    let code = "";
    for (let i = 0; i < 6; i++) code += ALPHABET[randomInt(ALPHABET.length)];
    return code;
}

class Bt4Tag {
    constructor() {
        this.rooms = new Map(); // generation -> room
        this.codes = new Map(); // code -> generation
        this.sessions = new Map(); // key hash -> { generation, id }
        this.queues = new Map(); // wire|content|rules -> pending[]
        this.events = []; // { cursor, at, keyHash, event, body }
        this.rate = new Map(); // ip -> { start, n }
        this.cursor = 0;
        this.timer = setInterval(() => this.sweep(), SWEEP_MS);
        this.timer.unref?.();
    }

    close() {
        clearInterval(this.timer);
    }

    handle(raw, ip = "", method = "POST") {
        if (method !== "POST") return reply(405, { error: "method" });
        if (Buffer.byteLength(raw) > MAX_BODY) return reply(400, { error: "body" });
        const now = Date.now();
        const bucket = this.rate.get(ip) ?? { start: now, n: 0 };
        if (now - bucket.start >= RATE_WINDOW_MS) {
            bucket.start = now;
            bucket.n = 0;
        }
        if (bucket.n >= RATE_MAX) return reply(429, { error: "busy" });
        bucket.n++;
        this.rate.set(ip, bucket);

        let envelope;
        try {
            envelope = JSON.parse(Buffer.from(raw).toString("utf8"));
        } catch {
            return reply(400, { error: "json" });
        }
        if (!envelope || typeof envelope !== "object" || Array.isArray(envelope)) return reply(400, { error: "json" });
        if (envelope.v !== VERSION) return reply(400, { error: "version" });
        if (!/^[0-9a-fA-F]{64}$/.test(str(envelope.key))) return reply(400, { error: "key" });
        if (!OPS.has(envelope.op)) return reply(400, { error: "op" });
        if (!envelope.args || typeof envelope.args !== "object" || Array.isArray(envelope.args)) return reply(400, { error: "args" });

        const who = keyHash(envelope.key);
        try {
            return reply(200, this.dispatch(envelope.op, envelope.args, who));
        } catch {
            return reply(400, { error: "args" });
        }
    }

    dispatch(op, args, who) {
        switch (op) {
            case "create": return this.create(args, who);
            case "join": return this.join(args, who);
            case "get": return this.get(who);
            case "get_signals": return this.getSignals(args, who);
            case "lease": return this.lease(args, who);
            case "leave": return this.leave(who);
            case "cancel": return this.cancel(who);
            case "queue": return this.queue(args, who);
            case "signal": return this.signal(args, who);
            case "poll": return this.poll(args, who);
            case "counts": return this.counts(args);
            default: return { error: "op" };
        }
    }

    pushEvent(who, event, body, cursor = ++this.cursor) {
        this.events.push({ cursor, at: Date.now(), keyHash: who, event, body });
        return cursor;
    }

    describe(room, member) {
        return {
            room: room.room,
            generation: room.generation,
            code: room.code,
            self: member.id,
            host: 1,
            members: [...room.members.values()].map((m) => ({ peer: m.id, name: m.name })),
        };
    }

    createRoom(profile, entries) {
        const now = Date.now();
        const generation = randomUUID();
        const room = {
            room: randomUUID(), generation, code: code6(), rules: profile.rules,
            wire: profile.wire, content: profile.content, members: new Map(),
            signals: [], joinable: true, created: now, touched: now,
        };
        entries.forEach((entry, index) => {
            const id = index + 1;
            room.members.set(entry.keyHash, { id, keyHash: entry.keyHash, name: entry.name });
            this.sessions.set(entry.keyHash, { generation, id });
        });
        this.rooms.set(generation, room);
        this.codes.set(room.code, generation);
        for (const entry of entries) {
            const member = room.members.get(entry.keyHash);
            this.pushEvent(entry.keyHash, "bt4.room", this.describe(room, member));
            this.pushEvent(entry.keyHash, "bt4.ready", {});
        }
        return room;
    }

    deleteRoom(generation) {
        const room = this.rooms.get(generation);
        if (!room) return;
        for (const member of room.members.values()) this.sessions.delete(member.keyHash);
        if (this.codes.get(room.code) === generation) this.codes.delete(room.code);
        this.rooms.delete(generation);
    }

    dropFromRoom(who) {
        const session = this.sessions.get(who);
        if (!session) return;
        const room = this.rooms.get(session.generation);
        this.sessions.delete(who);
        if (!room) return;
        room.members.delete(who);
        room.touched = Date.now();
        if (room.members.size === 0 || session.id === 1) this.deleteRoom(session.generation);
    }

    dropFromQueue(who) {
        for (const [key, list] of this.queues) {
            const kept = list.filter((entry) => entry.keyHash !== who);
            if (kept.length) this.queues.set(key, kept);
            else this.queues.delete(key);
        }
    }

    session(who) {
        const found = this.sessions.get(who);
        return found ? this.rooms.get(found.generation) : null;
    }

    memberOf(room, who) {
        return room?.members.get(who) ?? null;
    }

    create(args, who) {
        this.dropFromQueue(who);
        this.dropFromRoom(who);
        const profile = {
            wire: str(args.wire), content: str(args.content),
            rules: str(args.rules) || "tag-114", name: nameOf(args.name),
        };
        const room = this.createRoom(profile, [{ keyHash: who, name: profile.name }]);
        return this.describe(room, this.memberOf(room, who));
    }

    join(args, who) {
        const generation = this.codes.get(str(args.code).toUpperCase());
        const room = generation ? this.rooms.get(generation) : null;
        if (!room) return { error: "no room" };
        if (room.members.size >= 10) return { error: "full" };
        this.dropFromQueue(who);
        this.dropFromRoom(who);
        const id = Math.max(...[...room.members.values()].map((m) => m.id)) + 1;
        const name = nameOf(args.name);
        room.members.set(who, { id, keyHash: who, name });
        this.sessions.set(who, { generation, id });
        room.touched = Date.now();
        this.pushEvent(who, "bt4.room", this.describe(room, room.members.get(who)));
        this.pushEvent(who, "bt4.ready", {});
        return this.describe(room, room.members.get(who));
    }

    get(who) {
        const room = this.session(who);
        const member = this.memberOf(room, who);
        return member ? this.describe(room, member) : { error: "no room" };
    }

    lease(args, who) {
        const room = this.session(who);
        if (!room) return {};
        room.joinable = args.joinable === true;
        room.touched = Date.now();
        return {};
    }

    leave(who) {
        this.dropFromQueue(who);
        this.dropFromRoom(who);
        return {};
    }

    cancel(who) {
        this.dropFromQueue(who);
        return {};
    }

    queue(args, who) {
        const profile = {
            wire: str(args.wire), content: str(args.content), rules: str(args.rules),
            name: nameOf(args.name), capacity: Number(args.capacity) || 0,
        };
        if (!profile.wire || !profile.content || !profile.rules) return { error: "args" };
        const needed = QUICK[profile.rules];
        if (!needed) return { error: "args" };
        this.dropFromRoom(who);
        const key = `${profile.wire}|${profile.content}|${profile.rules}`;
        let list = this.queues.get(key);
        if (!list) {
            list = [];
            this.queues.set(key, list);
        }
        const mine = list.findIndex((entry) => entry.keyHash === who);
        if (mine >= 0) list[mine] = { ...profile, keyHash: who, at: list[mine].at };
        else list.push({ ...profile, keyHash: who, at: Date.now() });
        // Fewer than the rule's players: nobody is taken, all wait (port/dragonnet/tag.js:282-296).
        if (list.length < needed) return { state: "waiting" };
        const group = list.splice(0, needed);
        if (list.length) this.queues.set(key, list);
        else this.queues.delete(key);
        const room = this.createRoom(group[0], group);
        const member = this.memberOf(room, who);
        return member ? this.describe(room, member) : { state: "waiting" };
    }

    signal(args, who) {
        const room = this.session(who);
        const from = this.memberOf(room, who);
        if (!from) return { error: "no room" };
        if (args.channel !== "tag") return { error: "channel" };
        const to = Number(args.to);
        if (!Number.isInteger(to) || to < 1 || to > 10 || to === from.id) return { error: "peer" };
        const target = [...room.members.values()].find((member) => member.id === to);
        if (!target) return { error: "peer" };
        const body = args.body && typeof args.body === "object" ? args.body : {};
        if (args.kind === "offer" || args.kind === "answer") {
            if (str(body.sdp).length === 0 || str(body.sdp).length > 14000) return { error: "sdp" };
        } else if (args.kind === "candidate") {
            if (str(body.candidate).length === 0 || str(body.candidate).length > 2048 || str(body.mid).length > 64) {
                return { error: "candidate" };
            }
        } else return { error: "kind" };

        const record = {
            generation: room.generation, from: from.id, to,
            channel: "tag", kind: args.kind, body,
        };
        const cursor = ++this.cursor;
        room.signals.push({ ...record, cursor });
        this.pushEvent(target.keyHash, "bt4.signal", record, cursor);
        room.touched = Date.now();
        return { state: "sent" };
    }

    getSignals(args, who) {
        const after = safeAfter(args.after);
        const room = args.generation ? this.rooms.get(str(args.generation)) : this.session(who);
        const member = this.memberOf(room, who);
        if (!member) return { signals: [], cursor: after };
        const wanted = room.signals.filter((entry) => entry.cursor > after && entry.to === member.id);
        return {
            signals: wanted.map(({ cursor, ...entry }) => entry),
            cursor: wanted.length ? wanted[wanted.length - 1].cursor : after,
        };
    }

    poll(args, who) {
        const after = safeAfter(args.after);
        const wanted = this.events.filter((entry) => entry.keyHash === who && entry.cursor > after).slice(0, 32);
        return {
            events: wanted.map(({ event, body }) => ({ event, body })),
            cursor: wanted.length ? wanted[wanted.length - 1].cursor : after,
        };
    }

    counts(args) {
        const wire = str(args.wire);
        const content = str(args.content);
        const out = { F6: 0, T2: 0, T5: 0 };
        for (const list of this.queues.values()) {
            for (const entry of list) {
                if (entry.wire !== wire || entry.content !== content) continue;
                const index = RULES.indexOf(entry.rules);
                if (index >= 0) out[COUNT_KEYS[index]]++;
            }
        }
        return out;
    }

    sweep() {
        const now = Date.now();
        for (const generation of [...this.rooms.keys()]) {
            if (now - this.rooms.get(generation).touched >= ROOM_IDLE_MS) this.deleteRoom(generation);
        }
        for (const [key, list] of this.queues) {
            const kept = list.filter((entry) => now - entry.at < QUEUE_TTL_MS);
            if (kept.length) this.queues.set(key, kept);
            else this.queues.delete(key);
        }
        this.events = this.events.filter((entry) => now - entry.at < ROOM_IDLE_MS);
        for (const [ip, bucket] of this.rate) {
            if (now - bucket.start >= RATE_WINDOW_MS) this.rate.delete(ip);
        }
    }
}

export function createBt4Tag() {
    return new Bt4Tag();
}
export default createBt4Tag;

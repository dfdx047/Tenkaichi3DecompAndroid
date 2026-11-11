// TAG TEAM rooms for BT4 (BT4decomp's online Tag Team: Dragon Rage's Android build, and the PC's for tests). SPDX-License-Identifier: MIT
//
// What it does: lets up to ten games find each other for a Tag Team room, by a code or by quick match, and carries the
// few messages they need to connect to each other directly (WebRTC: offers, answers and ICE candidates). The room is
// run by its owner's game (the first player); every player's game talks to the owner's directly. No gameplay, input,
// chat or voice passes through here. It is BT4decomp's Supabase signaling (bt4_api: create, join, queue, signal...)
// in Dragon Net's way: JSON over POST, D1, and polling in place of Realtime pushes.
//
// One endpoint, POST /v1/tag {v, key, op, args}:
//   v     the game's netcode version: only those in ALLOWED_VERSIONS (BT4: 140001). Rooms and queues pair one v only.
//   key   64 hex digits the game made up for this session (its secret: the service keeps only a hash of it, as the
//         player's identity in the room; a new session is a new player)
//   op    create {wire, content, rules, name, capacity} -> the room's descriptor (below)
//         join   {code, wire, content, name}             -> descriptor | {error: ROOM_NOT_FOUND | ROOM_FULL | ROOM_BUSY |
//                                                           INCOMPATIBLE_DATA | ALREADY_IN_ROOM}
//         queue  {wire, content, rules, name}            -> {state: "waiting"} | descriptor (a quick match: rules
//                "2v2-114" takes 4 players, "ffa6-114" 6, "5v5-114" 10; the first to wait owns the room). A waiting game
//                asks again every minute (TAG_QUEUE_SECONDS) and learns of its room by its poll.
//         cancel {}                                       -> {state: "cancelled"}  (leaves the queue)
//         get    {}                                       -> descriptor | {state: "none"}
//         lease  {joinable}                               -> descriptor  (the owner: keeps the room for TAG_ROOM_SECONDS
//                                                           more; joinable false while a fight is on)
//         leave  {generation?}                            -> {state: "left"}  (the owner's leaving closes the room)
//         signal {generation, to, channel: "tag", kind, body} -> {state: "sent"}: to another player of the room, by its
//                peer number; kind "offer" / "answer" {sdp} or "candidate" {candidate, mid}
//         poll   {after}                                  -> {events: [{id, event, body}], cursor}: what came for this
//                player after `after` (and those up to `after` are thrown away): "bt4.room" (a descriptor, when the
//                room's players change), "bt4.signal" ({room, generation, from, to, channel, kind, body}), "bt4.closed"
//         counts {wire, content}                          -> {F6, T2, T5}: games waiting in each quick queue
//   A descriptor: {version: 1, room, code, generation, mode: "tag", wire, content, rules, host: 1, self, capacity,
//   joinable, expires_at, members: [{peer, name, role}], udp: []}; `self` is the caller's peer number (1: the owner).
//   Errors of the room come back as {error: "..."} with status 200, as BT4decomp's service has them; a request that is
//   not one: 400 (bad request), 409 (version), 413 (too long), 429 (RATE_LIMITED), 503 (no database).
//
// What it stores (tables in tag-schema.sql): rooms (code, version, the owner's IP for the limits, at most
// TAG_ROOM_SECONDS after the owner's last lease), their players (the identity's hash, peer number, name), the quick
// queue (TAG_QUEUE_SECONDS after a game last asked) and each player's messages until it has polled them (at most
// TAG_INBOX_SECONDS). Nothing of it is logged.
import {versionAllowed} from './versions.js';

export const TAG_ROOM_SECONDS = 300;   // a room lasts this long after its owner's last lease (the owner leases every minute)
export const TAG_QUEUE_SECONDS = 120;  // a quick-match search lasts this long after the game last asked
export const TAG_INBOX_SECONDS = 300;  // a message nobody polled is thrown away after this long
export const TAG_INBOX_MAX = 256;      // messages waiting for one player
export const TAG_MAX_PEER = 10;        // peer numbers go 1..10 (the game's limit): a room that has had ten players is full
const QUICK = {'ffa6-114': 6, '2v2-114': 4, '5v5-114': 10};
// Requests one identity may make in a minute (BT4decomp's budgets), and polls (in memory: no write for a poll)
const BUDGET = {create: 6, join: 30, get: 30, lease: 12, leave: 30, queue: 12, cancel: 12, signal: 240, counts: 12};
const POLLS_PER_MINUTE = 300;
const PER_ADDRESS_PER_MINUTE = 3000;   // all /v1/tag requests from one address (in memory; ten players behind one router)
const HOSTS_PER_HOUR = 20;             // rooms one address may make in an hour
const WRONG_CODES_PER_HOUR = 30;       // codes that name no room, from one address in an hour
const ROOMS_PER_ADDRESS = 4;           // rooms one address may own at a time
const POLL_BYTES = 48000;              // a poll's answer stops adding messages past this
const CODE_ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'; // the game's (no I, O, 0, 1)
const OPS = new Set(['create', 'join', 'queue', 'cancel', 'get', 'lease', 'leave', 'signal', 'poll', 'counts']);

const reply = (body, status = 200) => new Response(JSON.stringify(body), {status, headers: {'Content-Type': 'application/json', 'Cache-Control': 'no-store'}});
const fail = (error) => reply({version: 1, error});
async function sha256(text) {
    const data = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(text));
    return Array.from(new Uint8Array(data), (b) => b.toString(16).padStart(2, '0')).join('');
}
function randomCode() {
    const bytes = new Uint8Array(6);
    crypto.getRandomValues(bytes);
    return Array.from(bytes, (b) => CODE_ALPHABET[b % 32]).join('');
}
// A player's name: no control characters, at most 19 bytes of UTF-8 (the game's room keeps 19)
function cleanName(name) {
    let s = typeof name === 'string' ? name.replace(/[\p{Cc}\p{Cf}]/gu, '').trim() : '';
    while (new TextEncoder().encode(s).length > 19) s = s.slice(0, -1);
    return s || 'Player';
}
const goodWire = (w) => typeof w === 'string' && /^[a-z0-9-]{1,32}$/.test(w);
const goodContent = (c) => typeof c === 'string' && /^[0-9a-f]{16,64}$/.test(c);

// In-memory counts (per Worker instance: a soft ceiling that costs no database write)
const memory = new Map();
function burst(key, now, max) {
    const slot = now - (now % 60);
    let e = memory.get(key);
    if (!e || e.slot !== slot) {
        if (memory.size > 20000) memory.clear();
        e = {slot, n: 0};
        memory.set(key, e);
    }
    return ++e.n <= max;
}
async function count(db, what, slot) {
    const row = await db.prepare('INSERT INTO used(what,slot,n) VALUES(?,?,1) ON CONFLICT(what,slot) DO UPDATE SET n=n+1 RETURNING n').bind(what, slot).first();
    return row ? row.n : 0;
}
async function counted(db, what, slot) {
    const row = await db.prepare('SELECT n FROM used WHERE what=? AND slot=?').bind(what, slot).first();
    return row ? row.n : 0;
}

async function descriptor(db, room, self) {
    const members = (await db.prepare('SELECT peer,name FROM tag_members WHERE room=? ORDER BY peer').bind(room.id).all()).results;
    return {version: 1, room: room.id, code: room.code, generation: room.generation, mode: 'tag', wire: room.wire,
        content: room.content, rules: room.rules, host: 1, self, capacity: room.capacity, joinable: !!room.joinable,
        expires_at: new Date(room.expires * 1000).toISOString(), members: members.map((m) => ({peer: m.peer, name: m.name, role: 'player'})), udp: []};
}
// Every player of the room is told who is in it now (its own descriptor: `self` differs)
async function changed(db, room, now) {
    const members = (await db.prepare('SELECT who,peer FROM tag_members WHERE room=?').bind(room.id).all()).results;
    for (const m of members) {
        await db.prepare('INSERT INTO tag_inbox(who,room,made,event,body) VALUES(?,?,?,?,?)')
            .bind(m.who, room.id, now, 'bt4.room', JSON.stringify(await descriptor(db, room, m.peer))).run();
    }
}
async function mine(db, who) {
    return db.prepare('SELECT r.*,m.peer AS self FROM tag_members m JOIN tag_rooms r ON r.id=m.room WHERE m.who=?').bind(who).first();
}
async function closeRoom(db, room) {
    await db.prepare('DELETE FROM tag_members WHERE room=?').bind(room).run();
    await db.prepare('DELETE FROM tag_rooms WHERE id=?').bind(room).run();
}
// Rooms whose owner stopped leasing, searches nobody renewed, messages nobody polled
export async function tagPrune(env, now) {
    const db = env.DB;
    const old = (await db.prepare('SELECT id FROM tag_rooms WHERE expires<? LIMIT 50').bind(now).all()).results;
    for (const r of old) {
        await db.prepare('DELETE FROM tag_inbox WHERE room=?').bind(r.id).run();
        await closeRoom(db, r.id);
    }
    await db.prepare('DELETE FROM tag_queue WHERE expires<?').bind(now).run();
    await db.prepare('DELETE FROM tag_inbox WHERE made<?').bind(now - TAG_INBOX_SECONDS).run();
}
async function newRoom(db, owner, version, wire, content, rules, capacity, ip, now) {
    for (let attempt = 0; attempt < 8; attempt++) {
        const room = {id: crypto.randomUUID(), generation: crypto.randomUUID(), code: randomCode(), owner, version, wire, content, rules,
            capacity, players: 1, next_peer: 2, joinable: 1, ip, made: now, expires: now + TAG_ROOM_SECONDS};
        try {
            await db.prepare('INSERT INTO tag_rooms(id,generation,code,owner,version,wire,content,rules,capacity,players,next_peer,joinable,ip,made,expires) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)')
                .bind(room.id, room.generation, room.code, owner, version, wire, content, rules, capacity, 1, 2, 1, ip, now, room.expires).run();
            return room;
        } catch (e) {
            if (!/UNIQUE/i.test(String(e && e.message))) throw e; // (a code in use: another)
        }
    }
    return null;
}

const SIGNAL_KINDS = new Set(['offer', 'answer', 'candidate']);
function goodSignal(kind, body) {
    if (!SIGNAL_KINDS.has(kind) || !body || typeof body !== 'object' || Array.isArray(body)) return false;
    const keys = Object.keys(body).sort().join(',');
    if (kind === 'candidate')
        return keys === 'candidate,mid' && typeof body.candidate === 'string' && body.candidate.length >= 1 && body.candidate.length <= 2048 &&
            typeof body.mid === 'string' && body.mid.length <= 32;
    return keys === 'sdp' && typeof body.sdp === 'string' && body.sdp.length >= 1 && body.sdp.length <= 14000;
}

export async function tagFetch(env, body, now, ip) {
    if (!versionAllowed(env, body.v)) return reply({error: 'version'}, 409);
    const args = body.args ?? {};
    if (typeof body.key !== 'string' || !/^[0-9a-f]{64}$/.test(body.key) || !OPS.has(body.op) ||
        !args || typeof args !== 'object' || Array.isArray(args)) return reply({error: 'bad request'}, 400);
    if (!burst('ip:' + ip, now, PER_ADDRESS_PER_MINUTE)) return reply({error: 'RATE_LIMITED'}, 429);
    const db = env.DB, op = body.op, who = await sha256('tag:' + body.key), minute = now - (now % 60);
    if (op === 'poll') {
        if (!burst('poll:' + who, now, POLLS_PER_MINUTE)) return reply({error: 'RATE_LIMITED'}, 429);
        const after = args.after ?? 0;
        if (!Number.isSafeInteger(after) || after < 0) return reply({error: 'bad request'}, 400);
        if (after > 0) await db.prepare('DELETE FROM tag_inbox WHERE who=? AND id<=?').bind(who, after).run();
        const rows = (await db.prepare('SELECT id,event,body FROM tag_inbox WHERE who=? AND id>? ORDER BY id LIMIT 32').bind(who, after).all()).results;
        const events = [];
        let size = 0, cursor = after;
        for (const r of rows) {
            size += r.body.length + 64;
            if (events.length && size > POLL_BYTES) break;
            events.push({id: r.id, event: r.event, body: JSON.parse(r.body)});
            cursor = r.id;
        }
        return reply({version: 1, events, cursor});
    }
    if ((await count(db, 'tag:' + op + ':' + who, minute)) > BUDGET[op]) return fail('RATE_LIMITED');
    if (op === 'create' || op === 'join' || op === 'queue') await tagPrune(env, now);
    if (op === 'counts') {
        if (!goodWire(args.wire) || !goodContent(args.content)) return fail('BAD_REQUEST');
        const rows = (await db.prepare('SELECT rules,COUNT(*) AS n FROM tag_queue WHERE version=? AND wire=? AND content=? AND expires>=? AND claim IS NULL GROUP BY rules')
            .bind(body.v, args.wire, args.content, now).all()).results;
        const n = (rules) => (rows.find((r) => r.rules === rules) || {n: 0}).n;
        return reply({version: 1, F6: n('ffa6-114'), T2: n('2v2-114'), T5: n('5v5-114')});
    }
    if (op === 'get') {
        const room = await mine(db, who);
        return reply(room && room.expires >= now ? await descriptor(db, room, room.self) : {version: 1, state: 'none'});
    }
    if (op === 'cancel') {
        await db.prepare('DELETE FROM tag_queue WHERE who=?').bind(who).run();
        return reply({version: 1, state: 'cancelled'});
    }
    if (op === 'lease') {
        const room = await mine(db, who);
        if (!room || room.self !== 1 || room.expires < now) return fail('ROOM_NOT_FOUND');
        const joinable = typeof args.joinable === 'boolean' ? (args.joinable ? 1 : 0) : room.joinable;
        await db.prepare('UPDATE tag_rooms SET expires=?,joinable=? WHERE id=?').bind(now + TAG_ROOM_SECONDS, joinable, room.id).run();
        return reply(await descriptor(db, {...room, expires: now + TAG_ROOM_SECONDS, joinable}, 1));
    }
    if (op === 'leave') {
        await db.prepare('DELETE FROM tag_queue WHERE who=?').bind(who).run();
        const room = await mine(db, who);
        if (!room || (typeof args.generation === 'string' && args.generation !== room.generation)) return reply({version: 1, state: 'left'});
        if (room.self === 1) {
            const others = (await db.prepare('SELECT who FROM tag_members WHERE room=? AND who<>?').bind(room.id, who).all()).results;
            for (const m of others)
                await db.prepare('INSERT INTO tag_inbox(who,room,made,event,body) VALUES(?,?,?,?,?)')
                    .bind(m.who, room.id, now, 'bt4.closed', JSON.stringify({room: room.id, generation: room.generation})).run();
            await closeRoom(db, room.id);
        } else {
            await db.prepare('DELETE FROM tag_members WHERE who=?').bind(who).run();
            await db.prepare('UPDATE tag_rooms SET players=players-1 WHERE id=?').bind(room.id).run();
            await changed(db, room, now);
        }
        return reply({version: 1, state: 'left'});
    }
    if (op === 'signal') {
        if (typeof args.generation !== 'string' || !/^[0-9a-f-]{36}$/.test(args.generation) || !Number.isInteger(args.to) ||
            args.to < 1 || args.to > TAG_MAX_PEER || args.channel !== 'tag' || !goodSignal(args.kind, args.body) ||
            JSON.stringify(args.body).length > 16000) return fail('BAD_SIGNAL');
        const room = await mine(db, who);
        if (!room || room.generation !== args.generation || room.expires < now) return fail('NOT_A_MEMBER');
        const to = await db.prepare('SELECT who FROM tag_members WHERE room=? AND peer=? AND who<>?').bind(room.id, args.to, who).first();
        if (!to) return fail('BAD_RECIPIENT');
        const waiting = await db.prepare('SELECT COUNT(*) AS n FROM tag_inbox WHERE who=?').bind(to.who).first();
        if (waiting && waiting.n >= TAG_INBOX_MAX) return fail('BUSY');
        await db.prepare('INSERT INTO tag_inbox(who,room,made,event,body) VALUES(?,?,?,?,?)').bind(to.who, room.id, now, 'bt4.signal',
            JSON.stringify({version: 1, room: room.id, generation: room.generation, from: room.self, to: args.to, channel: 'tag', kind: args.kind, body: args.body})).run();
        return reply({version: 1, state: 'sent'});
    }
    // create, join, queue: a profile
    const name = cleanName(args.name);
    if (!goodWire(args.wire) || !goodContent(args.content)) return fail('BAD_PROFILE');
    if (op === 'create') {
        const capacity = args.capacity;
        if (!Number.isInteger(capacity) || capacity < 2 || capacity > TAG_MAX_PEER || typeof args.rules !== 'string' || !/^[A-Za-z0-9-]{1,32}$/.test(args.rules)) return fail('BAD_PROFILE');
        await db.prepare('DELETE FROM tag_queue WHERE who=?').bind(who).run();
        if (await mine(db, who)) return fail('ALREADY_IN_ROOM');
        const open = await db.prepare('SELECT COUNT(*) AS n FROM tag_rooms WHERE ip=? AND expires>=?').bind(ip, now).first();
        if (open && open.n >= ROOMS_PER_ADDRESS) return fail('RATE_LIMITED');
        if ((await count(db, 'tag-host:' + ip, now - (now % 3600))) > HOSTS_PER_HOUR) return fail('RATE_LIMITED');
        const room = await newRoom(db, who, body.v, args.wire, args.content, args.rules, capacity, ip, now);
        if (!room) return fail('CODE_EXHAUSTED');
        try {
            await db.prepare('INSERT INTO tag_members(who,room,peer,name) VALUES(?,?,?,?)').bind(who, room.id, 1, name).run();
        } catch (e) { // (this identity joined another room meanwhile)
            await closeRoom(db, room.id);
            return fail('ALREADY_IN_ROOM');
        }
        if (now % 20 === 0) await db.prepare("DELETE FROM used WHERE what LIKE 'tag%' AND slot<?").bind(now - 7200).run();
        return reply(await descriptor(db, room, 1));
    }
    if (op === 'join') {
        const code = typeof args.code === 'string' ? args.code.toUpperCase() : '';
        if (!/^[A-Z0-9]{6}$/.test(code)) return fail('BAD_CODE');
        const hour = now - (now % 3600);
        if ((await counted(db, 'tag-wrong:' + ip, hour)) >= WRONG_CODES_PER_HOUR) return fail('RATE_LIMITED');
        const room = await db.prepare('SELECT * FROM tag_rooms WHERE code=? AND version=? AND expires>=?').bind(code, body.v, now).first();
        if (!room) { await count(db, 'tag-wrong:' + ip, hour); return fail('ROOM_NOT_FOUND'); }
        if (room.wire !== args.wire || room.content !== args.content) return fail('INCOMPATIBLE_DATA');
        const already = await mine(db, who);
        if (already && already.id === room.id) return reply(await descriptor(db, room, already.self));
        if (already) return fail('ALREADY_IN_ROOM');
        // (one statement: two joining at once cannot both take the last place)
        const seat = await db.prepare('UPDATE tag_rooms SET next_peer=next_peer+1,players=players+1 WHERE id=? AND joinable=1 AND players<capacity AND next_peer<=? RETURNING next_peer-1 AS peer')
            .bind(room.id, TAG_MAX_PEER).first();
        if (!seat) return fail(room.joinable ? 'ROOM_FULL' : 'ROOM_BUSY');
        try {
            await db.prepare('INSERT INTO tag_members(who,room,peer,name) VALUES(?,?,?,?)').bind(who, room.id, seat.peer, name).run();
        } catch (e) {
            await db.prepare('UPDATE tag_rooms SET players=players-1 WHERE id=?').bind(room.id).run();
            return fail('ALREADY_IN_ROOM');
        }
        await db.prepare('DELETE FROM tag_queue WHERE who=?').bind(who).run();
        await changed(db, room, now);
        return reply(await descriptor(db, room, seat.peer));
    }
    // queue
    const needed = QUICK[args.rules];
    if (!needed) return fail('BAD_QUEUE');
    const already = await mine(db, who);
    if (already) return already.rules === args.rules ? reply(await descriptor(db, already, already.self)) : fail('ALREADY_IN_ROOM');
    await db.prepare('INSERT INTO tag_queue(who,version,wire,content,rules,name,joined,expires,ip) VALUES(?,?,?,?,?,?,?,?,?) ' +
        'ON CONFLICT(who) DO UPDATE SET version=excluded.version,wire=excluded.wire,content=excluded.content,rules=excluded.rules,name=excluded.name,expires=excluded.expires,ip=excluded.ip')
        .bind(who, body.v, args.wire, args.content, args.rules, name, now, now + TAG_QUEUE_SECONDS, ip).run();
    // The longest waiting `needed` games of this queue, claimed in one statement (two searches at once cannot take
    // the same game); fewer than that: nobody is taken, all wait.
    const claim = crypto.randomUUID();
    await db.prepare('UPDATE tag_queue SET claim=? WHERE claim IS NULL AND who IN (SELECT who FROM tag_queue WHERE version=? AND wire=? AND content=? AND rules=? AND expires>=? AND claim IS NULL ORDER BY joined,who LIMIT ?)')
        .bind(claim, body.v, args.wire, args.content, args.rules, now, needed).run();
    const group = (await db.prepare('SELECT * FROM tag_queue WHERE claim=? ORDER BY joined,who').bind(claim).all()).results;
    const release = () => db.prepare('UPDATE tag_queue SET claim=NULL WHERE claim=?').bind(claim).run();
    if (group.length < needed) { await release(); return reply({version: 1, state: 'waiting', lease_seconds: TAG_QUEUE_SECONDS}); }
    const room = await newRoom(db, group[0].who, body.v, args.wire, args.content, args.rules, needed, group[0].ip, now);
    if (!room) { await release(); return reply({version: 1, state: 'waiting', lease_seconds: TAG_QUEUE_SECONDS}); }
    try {
        for (let i = 0; i < group.length; i++)
            await db.prepare('INSERT INTO tag_members(who,room,peer,name) VALUES(?,?,?,?)').bind(group[i].who, room.id, i + 1, group[i].name).run();
    } catch (e) { // (one of them is in a room already: nobody is taken)
        await closeRoom(db, room.id);
        await release();
        return reply({version: 1, state: 'waiting', lease_seconds: TAG_QUEUE_SECONDS});
    }
    await db.prepare('UPDATE tag_rooms SET players=?,next_peer=? WHERE id=?').bind(needed, needed + 1, room.id).run();
    await db.prepare('DELETE FROM tag_queue WHERE claim=?').bind(claim).run();
    const formed = {...room, players: needed, next_peer: needed + 1};
    await changed(db, formed, now);
    const me = group.findIndex((g) => g.who === who);
    return reply(me >= 0 ? await descriptor(db, formed, me + 1) : {version: 1, state: 'waiting', lease_seconds: TAG_QUEUE_SECONDS});
}

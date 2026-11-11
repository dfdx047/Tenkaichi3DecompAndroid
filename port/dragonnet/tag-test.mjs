// TAG TEAM rooms (tag.js) against SQLite: rooms by code, joins and their limits, WebRTC messages and polls, the owner's
// lease and leaving, quick match, versions kept apart, expiry and rate limits. node tag-test.mjs (Node 22, nothing is sent)
import assert from 'node:assert/strict';
import {DatabaseSync} from 'node:sqlite';
import fs from 'node:fs';
import {tagFetch, TAG_ROOM_SECONDS, TAG_INBOX_SECONDS} from './tag.js';
import worker from './worker.js';
const sql = new DatabaseSync(':memory:');
for (const f of ['schema.sql', 'tag-schema.sql']) sql.exec(fs.readFileSync(new URL('./' + f, import.meta.url), 'utf8'));
const DB = {prepare(text) {return {values: [], bind(...v) {return {...this, values: v};},
    async first() {return sql.prepare(text).get(...this.values) ?? null;},
    async run() {const r = sql.prepare(text).run(...this.values); return {meta: {changes: Number(r.changes)}};},
    async all() {return {results: sql.prepare(text).all(...this.values)};}};}};
const env = {DB, ALLOWED_VERSIONS: '5001,140001'};
const V = 140001, WIRE = 'bt4-p2p-2', CONTENT = '0123456789abcdef';
let now = 1800000000, ipSerial = 0;
const key = (n) => n.toString(16).padStart(64, '0');
async function call(n, op, args = {}, extra = {}) {
    const r = await tagFetch(env, {v: V, key: key(n), op, args, ...extra}, now, extra.ip ?? '198.51.100.1');
    return {status: r.status, ...await r.json()};
}
const profile = (name, more = {}) => ({wire: WIRE, content: CONTENT, name, ...more});
const cursors = new Map();
async function poll(n) { // what came for player n since its last poll (and acknowledges what it had)
    const r = await call(n, 'poll', {after: cursors.get(n) ?? 0});
    assert.equal(r.status, 200);
    cursors.set(n, r.cursor);
    return r.events;
}

// requests that are not ones
assert.equal((await call(1, 'create', {}, {v: 4})).status, 409);
assert.equal((await call(1, 'drop')).status, 400);
assert.equal((await tagFetch(env, {v: V, key: 'short', op: 'get', args: {}}, now, 'x')).status, 400);
assert.equal((await call(1, 'get', [])).status, 400);
assert.equal((await call(1, 'get')).state, 'none');

// a room by code
let host = await call(1, 'create', profile('Host', {rules: 'tag-114', capacity: 4}));
assert.equal(host.self, 1); assert.equal(host.host, 1); assert.match(host.code, /^[A-HJ-NP-Z2-9]{6}$/);
assert.equal(host.generation.length, 36); assert.deepEqual(host.members, [{peer: 1, name: 'Host', role: 'player'}]);
assert.equal((await call(1, 'create', profile('Host', {rules: 'tag-114', capacity: 4}))).error, 'ALREADY_IN_ROOM');
assert.equal((await call(9, 'create', profile('X', {rules: 'tag-114', capacity: 11}))).error, 'BAD_PROFILE');
assert.equal((await call(9, 'create', profile('X', {rules: 'tag-114', capacity: 4, content: 'nothex'}))).error, 'BAD_PROFILE');
assert.equal((await call(2, 'join', profile('P2', {code: 'ZZZZZZ'}))).error, 'ROOM_NOT_FOUND');
assert.equal((await call(2, 'join', profile('P2', {code: host.code, content: 'fedcba9876543210'}))).error, 'INCOMPATIBLE_DATA');
// another version never finds it (BT3's 5001 and BT4's 140001 on one service)
assert.equal((await call(2, 'join', profile('P2', {code: host.code}), {v: 5001})).error, 'ROOM_NOT_FOUND');
const p2 = await call(2, 'join', profile('Player\u0007Two', {code: host.code.toLowerCase()}));
assert.equal(p2.self, 2); assert.equal(p2.generation, host.generation); assert.equal(p2.members.length, 2);
assert.equal(p2.members[1].name, 'PlayerTwo');
assert.equal((await call(2, 'join', profile('P2', {code: host.code}))).self, 2); // (again: the same place)
assert.equal((await call(2, 'create', profile('P2', {rules: 'tag-114', capacity: 4}))).error, 'ALREADY_IN_ROOM');
// both are told who is in the room
let events = await poll(1);
assert.equal(events.length, 1); assert.equal(events[0].event, 'bt4.room'); assert.equal(events[0].body.self, 1);
assert.deepEqual(events[0].body.members.map((m) => m.peer), [1, 2]);
events = await poll(2);
assert.equal(events[0].event, 'bt4.room'); assert.equal(events[0].body.self, 2);

// WebRTC negotiation: the owner offers, the player answers, candidates both ways
const G = host.generation;
assert.equal((await call(1, 'signal', {generation: G, to: 2, channel: 'tag', kind: 'offer', body: {sdp: 'v=0 offer'}})).state, 'sent');
assert.equal((await call(1, 'signal', {generation: G, to: 2, channel: 'tag', kind: 'candidate', body: {candidate: 'candidate:1 1 UDP 1 192.168.1.2 5000 typ host', mid: '0'}})).state, 'sent');
events = await poll(2);
assert.deepEqual(events.map((e) => [e.event, e.body.kind, e.body.from, e.body.to]), [['bt4.signal', 'offer', 1, 2], ['bt4.signal', 'candidate', 1, 2]]);
assert.equal(events[0].body.body.sdp, 'v=0 offer'); assert.equal(events[0].body.generation, G); assert.equal(events[0].body.channel, 'tag');
assert.equal((await call(2, 'signal', {generation: G, to: 1, channel: 'tag', kind: 'answer', body: {sdp: 'v=0 answer'}})).state, 'sent');
events = await poll(1);
assert.equal(events.length, 1); assert.equal(events[0].body.kind, 'answer'); assert.equal(events[0].body.from, 2);
assert.equal((await poll(1)).length, 0); assert.equal((await poll(2)).length, 0); // (acknowledged: gone)
assert.equal(sql.prepare('SELECT COUNT(*) AS n FROM tag_inbox').get().n, 0);
// what is not a WebRTC message, or not for a player of the room
for (const bad of [{kind: 'offer', body: {sdp: 'x', extra: 1}}, {kind: 'offer', body: {sdp: ''}}, {kind: 'offer', body: {sdp: 'x'.repeat(14001)}},
    {kind: 'udp', body: {addresses: ['1.2.3.4:5']}}, {kind: 'candidate', body: {candidate: 'c'}}, {kind: 'answer', body: 'sdp'}])
    assert.equal((await call(1, 'signal', {generation: G, to: 2, channel: 'tag', ...bad})).error, 'BAD_SIGNAL');
assert.equal((await call(1, 'signal', {generation: G, to: 2, channel: 'voice', kind: 'offer', body: {sdp: 'x'}})).error, 'BAD_SIGNAL');
assert.equal((await call(1, 'signal', {generation: G, to: 3, channel: 'tag', kind: 'offer', body: {sdp: 'x'}})).error, 'BAD_RECIPIENT');
assert.equal((await call(1, 'signal', {generation: G, to: 1, channel: 'tag', kind: 'offer', body: {sdp: 'x'}})).error, 'BAD_RECIPIENT');
assert.equal((await call(7, 'signal', {generation: G, to: 1, channel: 'tag', kind: 'offer', body: {sdp: 'x'}})).error, 'NOT_A_MEMBER');
assert.equal((await call(2, 'signal', {generation: crypto.randomUUID(), to: 1, channel: 'tag', kind: 'offer', body: {sdp: 'x'}})).error, 'NOT_A_MEMBER');
assert.equal((await call(7, 'poll', {after: -1})).status, 400);

// the owner's lease: a fight on (not joinable), then the lobby again
assert.equal((await call(2, 'lease', {joinable: false})).error, 'ROOM_NOT_FOUND'); // (only the owner)
assert.equal((await call(1, 'lease', {joinable: false})).joinable, false);
assert.equal((await call(3, 'join', profile('P3', {code: host.code}))).error, 'ROOM_BUSY');
assert.equal((await call(1, 'lease', {joinable: true})).joinable, true);
assert.equal((await call(3, 'join', profile('P3', {code: host.code}))).self, 3);
assert.equal((await call(4, 'join', profile('P4', {code: host.code}))).self, 4);
assert.equal((await call(5, 'join', profile('P5', {code: host.code}))).error, 'ROOM_FULL'); // (capacity 4)
assert.equal((await call(3, 'get')).self, 3);
await poll(1); await poll(2); await poll(3); await poll(4);
// a player leaves: the others are told; the owner leaves: the room is closed
assert.equal((await call(3, 'leave', {generation: G})).state, 'left');
events = await poll(1); assert.deepEqual(events.at(-1).body.members.map((m) => m.peer), [1, 2, 4]);
assert.equal((await call(3, 'get')).state, 'none');
assert.equal((await call(5, 'join', profile('P5', {code: host.code}))).self, 5); // (a place again: peers are never reused)
assert.equal((await call(2, 'leave', {generation: crypto.randomUUID()})).state, 'left'); // (another room's leave: nothing)
assert.equal((await call(2, 'get')).self, 2);
assert.equal((await call(1, 'leave', {})).state, 'left');
for (const n of [2, 4, 5]) { events = await poll(n); assert.equal(events.at(-1).event, 'bt4.closed'); assert.equal(events.at(-1).body.generation, G); }
for (const n of [1, 2, 4, 5]) assert.equal((await call(n, 'get')).state, 'none');
assert.equal((await call(6, 'join', profile('P6', {code: host.code}))).error, 'ROOM_NOT_FOUND');

// peers are never reused, and the game takes ten: a room that has had ten players is full
host = await call(10, 'create', profile('Big', {rules: 'tag-114', capacity: 10}));
for (let n = 11; n <= 19; n++) assert.equal((await call(n, 'join', profile('P' + n, {code: host.code}))).self, n - 9);
assert.equal((await call(15, 'leave')).state, 'left');
assert.equal((await call(20, 'join', profile('P20', {code: host.code}))).error, 'ROOM_FULL');
for (let n = 10; n <= 19; n++) await call(n, 'leave');

// quick match 2 vs 2: four games of one version; the first to wait owns the room
assert.equal((await call(30, 'queue', profile('Q30', {rules: '1v1'}))).error, 'BAD_QUEUE');
for (const n of [30, 31, 32]) { assert.equal((await call(n, 'queue', profile('Q' + n, {rules: '2v2-114'}))).state, 'waiting'); now++; }
assert.equal((await call(40, 'queue', profile('Q40', {rules: '2v2-114'}), {v: 5001})).state, 'waiting'); // (another version)
assert.equal((await call(41, 'queue', profile('Q41', {rules: '5v5-114'}))).state, 'waiting');
let counts = await call(33, 'counts', {wire: WIRE, content: CONTENT});
assert.deepEqual([counts.F6, counts.T2, counts.T5], [0, 3, 1]);
assert.equal((await call(30, 'queue', profile('Q30', {rules: '2v2-114'}))).state, 'waiting'); // (asks again: keeps its turn)
const q = await call(33, 'queue', profile('Q33', {rules: '2v2-114'}));
assert.equal(q.self, 4); assert.equal(q.capacity, 4); assert.equal(q.rules, '2v2-114');
assert.deepEqual(q.members.map((m) => m.name), ['Q30', 'Q31', 'Q32', 'Q33']);
for (const [n, self] of [[30, 1], [31, 2], [32, 3], [33, 4]]) {
    events = await poll(n); assert.equal(events[0].event, 'bt4.room'); assert.equal(events[0].body.self, self); assert.equal(events[0].body.generation, q.generation);
}
assert.equal((await call(31, 'queue', profile('Q31', {rules: '2v2-114'}))).self, 2); // (its next ask: its room)
counts = await call(33, 'counts', {wire: WIRE, content: CONTENT});
assert.deepEqual([counts.F6, counts.T2, counts.T5], [0, 0, 1]);
assert.equal((await call(40, 'queue', profile('Q40', {rules: '2v2-114'}), {v: 5001})).state, 'waiting'); // still alone
assert.equal((await call(41, 'cancel')).state, 'cancelled');
assert.equal((await call(33, 'counts', {wire: WIRE, content: CONTENT})).T5, 0);
for (const n of [30, 31, 32, 33]) await call(n, 'leave');

// expiry: a room whose owner stopped leasing, a search nobody renewed, a message nobody polled
host = await call(50, 'create', profile('Gone', {rules: 'tag-114', capacity: 4}));
assert.equal((await call(51, 'join', profile('P51', {code: host.code}))).self, 2);
await call(52, 'queue', profile('Q52', {rules: '2v2-114'}));
now += 200; assert.equal((await call(50, 'lease', {joinable: true})).self, 1);
now += TAG_ROOM_SECONDS - 1; assert.equal((await call(53, 'join', profile('P53', {code: host.code}))).self, 3);
now += 2; assert.equal((await call(54, 'join', profile('P54', {code: host.code}))).error, 'ROOM_NOT_FOUND');
assert.equal(sql.prepare('SELECT COUNT(*) AS n FROM tag_members').get().n, 0);
assert.equal(sql.prepare('SELECT COUNT(*) AS n FROM tag_queue').get().n, 0);
now += TAG_INBOX_SECONDS + 1; await call(55, 'queue', profile('Q55', {rules: '2v2-114'}));
assert.equal(sql.prepare('SELECT COUNT(*) AS n FROM tag_inbox').get().n, 0);
await call(55, 'cancel');

// limits: rooms a minute for one identity, wrong codes from one address, rooms one address owns, polls
now += 3600 - (now % 3600);
for (let i = 0; i < 6; i++) { assert(!(await call(60, 'create', profile('R', {rules: 'tag-114', capacity: 2}))).error); await call(60, 'leave'); }
assert.equal((await call(60, 'create', profile('R', {rules: 'tag-114', capacity: 2}))).error, 'RATE_LIMITED');
for (let i = 0; i < 30; i++) assert.equal((await call(61, 'join', profile('W', {code: 'AAAAA' + 'BCDEFGHJKLMNPQRSTUVWXYZ2345'[i % 26]}), {ip: '203.0.113.9'})).error, 'ROOM_NOT_FOUND');
assert.equal((await call(61, 'join', profile('W', {code: 'AAAAAA'}), {ip: '203.0.113.9'})).error, 'RATE_LIMITED');
for (let n = 70; n < 74; n++) assert(!(await call(n, 'create', profile('R', {rules: 'tag-114', capacity: 2}), {ip: '203.0.113.20'})).error);
assert.equal((await call(74, 'create', profile('R', {rules: 'tag-114', capacity: 2}), {ip: '203.0.113.20'})).error, 'RATE_LIMITED');
now += 60 - (now % 60);
let limited = 0;
for (let i = 0; i < 310; i++) if ((await call(75, 'poll', {after: 0})).status === 429) limited++;
assert.equal(limited, 10);

// through the Worker: its path, the size limit, a database without the tables, and the other services untouched
const post = (body, e = env) => worker.fetch(new Request('https://test/v1/tag', {method: 'POST', body: typeof body === 'string' ? body : JSON.stringify(body)}), e);
let res = await post({v: V, key: key(80), op: 'get', args: {}});
assert.equal(res.status, 200); assert.equal((await res.json()).state, 'none');
res = await post({v: V, key: key(80), op: 'signal', args: {sdp: 'x'.repeat(20000)}}); assert.equal(res.status, 413);
res = await post('[1]'); assert.equal(res.status, 400);
res = await post({v: V, key: key(80), op: 'get', args: {}}, {...env, DB: {prepare() {throw Error('no table');}}});
assert.equal(res.status, 503); assert.equal((await res.json()).error, 'tag unavailable');
res = await worker.fetch(new Request('https://test/v1/queues', {method: 'POST', body: JSON.stringify({v: V})}), {...env, DB: {prepare() {return {bind() {return this;}, async all() {return {results: []};}};}}});
assert.equal(res.status, 200); assert.deepEqual(Object.keys((await res.json()).waiting), ['S', 'T', 'D10', 'D15', 'D20']);
console.log('PASS tag: rooms by code, versions kept apart, WebRTC messages by poll, lease and fights, leaving and closing, ten peers, quick match 2v2, expiry, limits and the Worker path');

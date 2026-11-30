import assert from "node:assert/strict";
import { createBt4Tag } from "./bt4-tag.js";

const tag = createBt4Tag();
const keyA = "a".repeat(64), keyB = "b".repeat(64), keyC = "c".repeat(64);
const keyD = "d".repeat(64), keyE = "e".repeat(64), keyF = "f".repeat(64), keyZ = "0".repeat(64);
const profile = (rules, content = "0123456789abcdef") => ({
    mode: "tag", wire: "bt4-p2p-2", content, rules, name: "Tester", capacity: 4,
});
const raw = (op, args, key, v = 140001) => Buffer.from(JSON.stringify({ v, key, op, args }));
function call(op, args, key, ip = "127.0.0.1", v = 140001) {
    const result = tag.handle(raw(op, args, key, v), ip, "POST");
    assert.equal(result.headers["content-type"], "application/json");
    return result.body;
}

const a = call("create", profile("tag-114"), keyA);
assert.equal(a.self, 1);
assert.equal(a.host, 1);
assert.equal(a.code.length, 6);
assert.match(a.generation, /^[0-9a-f-]{36}$/);
const b = call("join", { code: a.code, name: "B", wire: "bt4-p2p-2", content: "0123456789abcdef" }, keyB);
assert.equal(b.code, a.code);
assert.equal(b.self, 2);
assert.equal(b.members.length, 2);

const qc = call("queue", profile("2v2-114"), keyC);
assert.equal(qc.state, "waiting");
const qd = call("queue", profile("2v2-114"), keyD);
assert.equal(qd.state, "waiting");
const qe = call("queue", profile("2v2-114"), keyE);
assert.equal(qe.state, "waiting");
const qf = call("queue", profile("2v2-114"), keyF);
assert.equal(qf.self, 4);
assert.equal(qf.members.length, 4);
assert.equal(qf.generation.length, 36);
const pollC = call("poll", { after: 0 }, keyC);
const names = pollC.events.map((entry) => entry.event);
assert.ok(names.indexOf("bt4.room") >= 0 && names.indexOf("bt4.room") < names.indexOf("bt4.ready"));
assert.equal(pollC.events.find((entry) => entry.event === "bt4.room").body.code, qf.code);

const sent = call("signal", {
    generation: qf.generation, to: 1, channel: "tag", kind: "offer", body: { sdp: "v=0 fake" },
}, keyF);
assert.equal(sent.state, "sent");
const pollC2 = call("poll", { after: pollC.cursor }, keyC);
const signalEvent = pollC2.events.find((entry) => entry.event === "bt4.signal");
assert.ok(signalEvent);
assert.equal(signalEvent.body.from, 4);
assert.equal(signalEvent.body.body.sdp, "v=0 fake");
const signals = call("get_signals", { generation: qf.generation, after: 0 }, keyC);
assert.equal(signals.signals.length, 1);
assert.equal(signals.signals[0].from, 4);
assert.ok(signals.cursor >= 1);

assert.deepEqual(call("leave", { generation: qf.generation }, keyF), {});
assert.equal(call("get", {}, keyC).members.length, 3);

const queuedProfile = profile("2v2-114", "ffffffffffffffff");
assert.equal(call("queue", queuedProfile, keyE).state, "waiting");
assert.deepEqual(call("cancel", {}, keyE), {});
assert.equal(call("queue", queuedProfile, keyF).state, "waiting");
assert.equal(call("counts", { wire: "bt4-p2p-2", content: "ffffffffffffffff" }, keyA).T2, 1);

const wrong = tag.handle(raw("get", {}, keyA, 140000), "127.0.0.1", "POST");
assert.equal(wrong.status, 400);
assert.equal(wrong.body.error, "version");
assert.equal(tag.handle(Buffer.from("{"), "127.0.0.1", "POST").status, 400);
assert.equal(tag.handle(Buffer.alloc(19001, 0x61), "127.0.0.1", "POST").status, 400);
let busy;
for (let i = 0; i < 121; i++) busy = call("get", {}, keyZ, "10.9.8.7");
assert.equal(busy.error, "busy");

tag.close();
console.log("bt4 tag tests passed");

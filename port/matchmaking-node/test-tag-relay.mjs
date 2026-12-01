import assert from "node:assert/strict";
import { once } from "node:events";
import { mkdtemp, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";
import WebSocket from "ws";

const here = fileURLToPath(new URL(".", import.meta.url));
const temp = await mkdtemp(join(tmpdir(), "dragonnet-tag-relay-"));
let child;

function start() {
    return new Promise((resolve, reject) => {
        child = spawn(process.execPath, ["server.js"], {
            cwd: here,
            env: { ...process.env, PORT: "0", DB_PATH: join(temp, "matchmaking.sqlite"), TAG_ALLOWED_VERSIONS: "5", TAG_REQUIRE_KEY: "off" },
            stdio: ["ignore", "pipe", "pipe"],
        });
        let text = "";
        const timeout = setTimeout(() => reject(new Error(`server did not start: ${text}`)), 10000);
        child.stdout.on("data", (chunk) => {
            text += chunk;
            const m = text.match(/matchmaking listening on http:\/\/127\.0\.0\.1:(\d+)/);
            if (m) {
                clearTimeout(timeout);
                resolve(Number(m[1]));
            }
        });
        child.once("error", (error) => { clearTimeout(timeout); reject(error); });
        child.once("exit", (code) => {
            if (!text.includes("matchmaking listening")) {
                clearTimeout(timeout);
                reject(new Error(`server exited early (${code})`));
            }
        });
    });
}

function opened(url) {
    return new Promise((resolve, reject) => {
        const ws = new WebSocket(url);
        ws.once("open", () => resolve(ws));
        ws.once("error", reject);
    });
}

function message(ws, timeout = 1000) {
    return new Promise((resolve, reject) => {
        const timer = setTimeout(() => { ws.off("message", got); reject(new Error("timed out waiting for relay frame")); }, timeout);
        const got = (data, binary) => { clearTimeout(timer); resolve({ data: Buffer.from(data), binary }); };
        ws.once("message", got);
    });
}

function noMessage(ws, timeout = 150) {
    return new Promise((resolve, reject) => {
        const got = () => { clearTimeout(timer); reject(new Error("relay delivered a frame to the wrong client")); };
        const timer = setTimeout(() => { ws.off("message", got); resolve(); }, timeout);
        ws.once("message", got);
    });
}

function closed(ws, timeout = 1000) {
    return new Promise((resolve, reject) => {
        const timer = setTimeout(() => reject(new Error("timed out waiting for socket close")), timeout);
        ws.once("close", (code) => { clearTimeout(timer); resolve(code); });
    });
}

function rejected(url) {
    return new Promise((resolve, reject) => {
        const ws = new WebSocket(url);
        const timer = setTimeout(() => reject(new Error("timed out waiting for rejected upgrade")), 1000);
        ws.once("unexpected-response", (_request, response) => {
            clearTimeout(timer);
            response.resume();
            resolve(response.statusCode);
        });
        ws.once("error", () => {});
    });
}

async function post(base, what, body) {
    const response = await fetch(`${base}/tag/v1/${what}`, {
        method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify(body),
    });
    return { status: response.status, body: await response.json() };
}

try {
    const port = await start();
    const http = `http://127.0.0.1:${port}`;
    const wsBase = `ws://127.0.0.1:${port}/tag/v1/ws`;
    const host = await post(http, "host", { v: 5, name: "Host", addrs: [] });
    assert.equal(host.status, 200);
    const members = [];
    for (const name of ["One", "Two", "Three"]) {
        const joined = await post(http, "join", { v: 5, code: host.body.code, name, addrs: [], watch: false });
        assert.equal(joined.status, 200);
        members.push(joined.body);
    }
    const url = (key) => `${wsBase}?code=${host.body.code}&key=${key}`;
    const h = await opened(url(host.body.key));
    const [m1, m2, m3] = await Promise.all(members.map((member) => opened(url(member.key))));

    const one = message(m1), notTwo = noMessage(m2), notThree = noMessage(m3);
    h.send(Buffer.from([members[0].id, 0x61, 0x62]));
    assert.deepEqual((await one).data, Buffer.from([0x61, 0x62]));
    await Promise.all([notTwo, notThree]);

    const fromTwo = message(h);
    m2.send(Buffer.from([0x71, 0x72]));
    const received = await fromTwo;
    assert.equal(received.binary, true);
    assert.deepEqual(received.data, Buffer.from([members[1].id, 0x71, 0x72]));

    const noText = noMessage(m1);
    h.send("not a binary relay packet");
    await noText;

    assert.equal(await rejected(`${wsBase}?code=${host.body.code}&key=${"0".repeat(32)}`), 404);

    const oldClosed = closed(h);
    const h2 = await opened(url(host.body.key));
    assert.equal(await oldClosed, 1000);
    const fromNewHost = message(m3);
    h2.send(Buffer.from([members[2].id, 0x7a]));
    assert.deepEqual((await fromNewHost).data, Buffer.from([0x7a]));

    for (const ws of [h2, m1, m2, m3]) ws.close();
    await Promise.all([h2, m1, m2, m3].map((ws) => once(ws, "close")));
    console.log("PASS tag relay: authenticated four-client routing, rejection, text drop and replacement");
} finally {
    if (child && child.exitCode === null) {
        child.kill("SIGTERM");
        await once(child, "exit");
    }
    await rm(temp, { recursive: true, force: true });
}

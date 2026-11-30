import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { fileURLToPath } from "node:url";
import { createDatabase } from "./db.js";
import { createRequire } from "node:module";
import { createBt4Tag } from "./bt4-tag.js";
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

async function requestBody(req) {
    const parts = [];
    for await (const part of req) parts.push(part);
    return Buffer.concat(parts);
}

const server = createServer(async (req, res) => {
    try {
        const socketIp = req.socket.remoteAddress || "";
        const headers = new Headers();
        for (const [name, value] of Object.entries(req.headers)) {
            if (Array.isArray(value)) value.forEach((v) => headers.append(name, v));
            else if (value !== undefined) headers.set(name, value);
        }
        const forwarded = loopback(socketIp) ? headers.get("x-forwarded-for")?.split(",")[0]?.trim() : "";
        headers.set("cf-connecting-ip", forwarded || socketIp);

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

server.listen(8787, "127.0.0.1", () => {
    console.log("matchmaking listening on http://127.0.0.1:8787");
});

function shutdown() {
    server.close(() => {
        bt4Tag.close();
        DB.close();
        process.exit(0);
    });
}
process.on("SIGINT", shutdown);
process.on("SIGTERM", shutdown);

// Testes automatizados do servidor bt4-crossplay (regras Celular vs PC + Lobbies 8P + NAT seen=IP + anti-queda)
import worker from "./worker.js";
import { makeD1 } from "../bt4online-worker/tests/d1shim.mjs";

const env = { DB: makeD1(), ALLOWED_VERSIONS: "140001" };
let fails = 0;
const ok = (cond, msg, extra = "") => {
    console.log((cond ? "ok   " : "FAIL ") + msg + (cond ? "" : "  " + extra));
    if (!cond) fails++;
};

async function post(path, body, ip = "203.0.113.10") {
    const req = new Request("https://bt4-crossplay.local" + path, {
        method: "POST",
        headers: { "content-type": "application/json", "CF-Connecting-IP": ip },
        body: JSON.stringify(body),
    });
    const res = await worker.fetch(req, env);
    return { status: res.status, data: await res.json() };
}

// 1. Partida Rápida: Android vs Android NÃO pode parear
const a1 = await post("/v1/quick", { v: 140001, queue: "S", platform: "android", who: "and_0001", name: "Celular1", addrs: ["1.1.1.1:7000"] }, "203.0.113.1");
const a2 = await post("/v1/quick", { v: 140001, queue: "S", platform: "android", who: "and_0002", name: "Celular2", addrs: ["1.1.1.2:7000"] }, "203.0.113.2");
ok(a1.status === 200 && a1.data.role === "host" && a1.data.waitingFor === "pc", "Android 1 entra esperando PC", JSON.stringify(a1));
ok(a2.status === 200 && a2.data.role === "host" && a2.data.waitingFor === "pc", "Android 2 NÃO pareia com Android 1 na partida rápida", JSON.stringify(a2));

// 2. Partida Rápida: PC entra e pareia imediatamente com Android 1, recebendo seen=IP do host!
const p1 = await post("/v1/quick", { v: 140001, queue: "S", platform: "pc", who: "pc_0001", name: "PC1", addrs: ["2.2.2.1:7000"] }, "203.0.113.3");
ok(p1.status === 200 && p1.data.role === "join" && p1.data.code === a1.data.code && p1.data.peer.platform === "android", "PC 1 pareia com Android 1", JSON.stringify(p1));
ok(Array.isArray(p1.data.peer.addrs) && p1.data.peer.addrs.includes("seen=203.0.113.1"), "Host envia seen=IP público para NAT traversal", JSON.stringify(p1.data.peer));

// 3. Retry do /v1/quick pelo Host já pareado devolve peer completo!
const a1Retry = await post("/v1/quick", { v: 140001, queue: "S", platform: "android", who: "and_0001", name: "Celular1", addrs: ["1.1.1.1:7000"] }, "203.0.113.1");
ok(a1Retry.data.joined === true && a1Retry.data.peer && a1Retry.data.peer.name === "PC1", "Retry /v1/quick do host já pareado devolve peer completo", JSON.stringify(a1Retry.data));

// 4. Partida Rápida: PC vs PC NÃO pode parear
await post("/v1/leave", { code: a2.data.code, key: a2.data.key });
const p2 = await post("/v1/quick", { v: 140001, queue: "S", platform: "pc", who: "pc_0002", name: "PC2", addrs: ["2.2.2.2:7000"] }, "203.0.113.4");
const p3 = await post("/v1/quick", { v: 140001, queue: "S", platform: "pc", who: "pc_0003", name: "PC3", addrs: ["2.2.2.3:7000"] }, "203.0.113.5");
ok(p2.data.role === "host" && p3.data.role === "host" && p3.data.waitingFor === "android", "PC 3 NÃO pareia com PC 2 na partida rápida", JSON.stringify([p2, p3]));

// 5. Sala privada 1v1: Android vs Android funciona + convidado saindo libera vaga sem fechar sala do host
const hA = await post("/v1/host", { v: 140001, platform: "android", name: "HostCel", addrs: ["1.1.1.5:7000"] }, "203.0.113.6");
const jA = await post("/v1/join", { v: 140001, code: hA.data.code, platform: "android", name: "JoinCel", addrs: ["1.1.1.6:7000"] }, "203.0.113.7");
ok(hA.data.code.startsWith("X") && jA.status === 200 && jA.data.peer.name === "HostCel", "Sala privada permite Android vs Android", JSON.stringify([hA.data, jA.data]));
const leaveGuest = await post("/v1/leave", { code: hA.data.code, key: jA.data.key }, "203.0.113.7");
const jA2 = await post("/v1/join", { v: 140001, code: hA.data.code, platform: "pc", name: "JoinPC2", addrs: ["2.2.2.9:7000"] }, "203.0.113.15");
ok(leaveGuest.data.closed === false && jA2.status === 200, "Convidado sair da sala privada libera vaga sem derrubar o host", JSON.stringify([leaveGuest.data, jA2.data]));

// 6. Lobby multi-jogador (até 8 jogadores + espectadores): 3º e 4º jogador entram normalmente!
const hL = await post("/v1/host", { v: 140001, platform: "pc", lobby: true, name: "HostLobby", addrs: ["2.2.2.5:7000"] }, "203.0.113.8");
const m1 = await post("/v1/join", { v: 140001, code: hL.data.code, platform: "pc", name: "PC_2", addrs: ["2.2.2.6:7000"] }, "203.0.113.9");
const m2 = await post("/v1/join", { v: 140001, code: hL.data.code, platform: "android", name: "Mob_3", addrs: ["1.1.1.9:7000"] }, "203.0.113.10");
const sp1 = await post("/v1/join", { v: 140001, code: hL.data.code, platform: "android", spectator: true, name: "Spec_1", addrs: ["1.1.1.10:7000"] }, "203.0.113.11");
ok(m1.status === 200 && m2.status === 200 && sp1.status === 200 && sp1.data.members.length === 3, "Lobby aceita múltiplos jogadores (PC+Android) e espectadores", JSON.stringify([m1.status, m2.status, sp1.data]));

// Convidado saindo do lobby NÃO derruba o lobby!
await post("/v1/leave", { code: hL.data.code, key: m1.data.key }, "203.0.113.9");
const pollL = await post("/v1/poll", { code: hL.data.code, key: hL.data.key }, "203.0.113.8");
ok(pollL.status === 200 && pollL.data.members.length === 2, "Convidado saindo do lobby mantém o lobby vivo para os demais", JSON.stringify(pollL.data));

// 7. Presence separa Android e PC
await post("/v1/presence", { who: "user_and_01", platform: "android" });
const pr = await post("/v1/presence", { who: "user_pc_01", platform: "pc" });
ok(pr.data.online === 2 && pr.data.android === 1 && pr.data.pc === 1, "/v1/presence conta Android e PC separadamente", JSON.stringify(pr.data));

console.log(fails ? `\nFAILED ${fails}` : "\nALL CROSSPLAY TESTS PASSED");
process.exit(fails ? 1 : 0);

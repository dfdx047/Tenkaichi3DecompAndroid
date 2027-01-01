// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.async
import kotlinx.coroutines.awaitAll
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.withContext
import org.json.JSONObject

/**
 * The state of online play as the matchmaking service sees this build (the PC port's service: port/matchmaking): asked
 * when the launcher opens, with the two requests that change nothing there. "hello" says which PC release the
 * service lets in (MIN_RELEASE) and the newest one; "queues" says how many players search now, and is refused with
 * "build key" when the service only lets in signed (official PC) releases.
 */
sealed interface OnlineState {
    data object Checking : OnlineState
    data object Unreachable : OnlineState
    data class Outdated(val mine: Int, val min: Int) : OnlineState
    data class OfficialOnly(val mine: Int) : OnlineState
    data class Working(val mine: Int, val searching: Int, val latest: Int, val dragon: Boolean = false) : OnlineState
    /** The game's online service rejected this build's protocol version (HTTP 409). */
    data class DragonVersion(val mine: Int) : OnlineState
    /** The service answered HTTP 429: over its limit (a free Worker's daily requests, Cloudflare's error 1027). */
    data object Limited : OnlineState
}

object OnlineStatus {
    private const val NET_VERSION = 6 // the online protocol's version (port/src/gs/net.c NET_VERSION)
    private const val DRNET_SIM = 1   // Dragon Net's simulation version (port/src/gs/net_dragon.h): v = NET_VERSION * 1000 + DRNET_SIM
    /** Isolated protocol version for DBS: Budokai Tenkaichi BR (Beta 5): never collides with BT3 (6/6001) or BT4 (140001). */
    const val BTBR_NET_VERSION = 6055
    /** Dragon Net (Android + Switch): Worker A -> Supabase Friendly failover matching port/src/gs/net_match.c. */
    const val DRAGON_FRIENDLY_URL = "https://jeowmebvwxcqfbmcjqlf.supabase.co/functions/v1/bt3"
    const val DRAGON_URL = "https://mitigo-rooms.minetivacraft.workers.dev"
    const val BT4_CASUAL_URL = "https://bt4-casual.bt4casual-worker.workers.dev"
    const val BT4_CROSSPLAY_URL = "https://bt4-crossplay.mellamannau22.workers.dev"
    const val BT4_RANKED_URL = "https://bt4-online.rankedmatch.workers.dev"
    private const val BT4_NET_VERSION = 140001
    const val MODE = "net_mode" // the engine's setting: 0 Dragon Net (Android + Switch), 1 against PC
    const val DEFAULT_URL = "https://odd-surf-0af7.bt3decomp.workers.dev"
    /** BTBR isolated matchmaking broker (accepts arbitrary version partition v=6055 so BTBR never meets BT3/BT4). */
    const val BTBR_DEFAULT_URL = DEFAULT_URL

    fun dragonUrl(paths: GamePaths): String = runCatching { File(paths.root, "dragonnet_url.txt").readText().trim() }.getOrNull()
        ?.takeIf { it.startsWith("https://") }?.trimEnd('/') ?: DRAGON_URL

    fun dragonUrls(paths: GamePaths): List<String> {
        val customA = runCatching { File(paths.root, "dragonnet_url.txt").readText().trim() }.getOrNull()
            ?.takeIf { it.startsWith("https://") }?.trimEnd('/')
        val customB = runCatching { File(paths.root, "dragonnet_url_b.txt").readText().trim() }.getOrNull()
            ?.takeIf { it.startsWith("https://") }?.trimEnd('/')
        return listOfNotNull(customA ?: DRAGON_URL, DRAGON_FRIENDLY_URL, customB).distinct()
    }

    /** The service in use: match_url.txt in the game folder (the engine reads it too, net_match.c), else the official. */
    fun current(paths: GamePaths): String = runCatching { File(paths.root, "match_url.txt").readText().trim() }.getOrNull()
        ?.takeIf { it.startsWith("https://") }?.trimEnd('/') ?: DEFAULT_URL

    fun choose(paths: GamePaths, url: String) {
        val f = File(paths.root, "match_url.txt")
        if (url == DEFAULT_URL) runCatching { f.delete() } else runCatching { f.writeText(url + "\n") }
    }

    /** Why the last check could not reach the service (the exception or the HTTP answer), for the app's diary. */
    @Volatile var lastFailure: String? = null

    private fun post(url: String, body: String, timeoutMs: Int = 5_000): Pair<Int, String> {
        val c = (URL(url).openConnection() as HttpURLConnection).apply {
            requestMethod = "POST"
            doOutput = true
            connectTimeout = timeoutMs
            readTimeout = timeoutMs
            setRequestProperty("Content-Type", "application/json")
            setRequestProperty("User-Agent", "DragonRage-Android")
        }
        return try {
            c.outputStream.use { it.write(body.toByteArray()) }
            val code = c.responseCode
            val text = (if (code in 200..299) c.inputStream else c.errorStream)?.bufferedReader()?.use { it.readText() } ?: ""
            code to text
        } finally {
            c.disconnect()
        }
    }

    private fun failed(url: String, e: Throwable): Pair<Int, String>? {
        lastFailure = "${url.substringAfter("://").substringBefore('/')}: ${e.javaClass.simpleName}: ${e.message}"
        return null
    }

    private fun unreachable(code: Int, text: String): OnlineState {
        lastFailure = "HTTP $code ${text.take(120).replace('\n', ' ')}"
        return OnlineState.Unreachable
    }

    suspend fun check(paths: GamePaths, mine: Int, mode: Int = 0): OnlineState = withContext(Dispatchers.IO) {
        lastFailure = null
        if (mode == 0) return@withContext checkDragon(paths, mine)
        val base = current(paths)
        val hello = runCatching { post("$base/v1/hello", """{"rel":$mine}""") }.getOrElse { failed(base, it) }
            ?: return@withContext OnlineState.Unreachable
        if (hello.first == 429) return@withContext OnlineState.Limited
        if (hello.first !in 200..299) return@withContext unreachable(hello.first, hello.second)
        val h = runCatching { JSONObject(hello.second) }.getOrNull() ?: return@withContext OnlineState.Unreachable
        val min = h.optInt("min", 0)
        val latest = h.optInt("latest", 0)
        if (min > mine) return@withContext OnlineState.Outdated(mine, min)
        val q = runCatching { post("$base/v1/queues", """{"v":$NET_VERSION,"rel":$mine}""") }.getOrNull()
        // PC service restricts /v1/quick & /v1/queues to signed official keys, while room codes & 8-player lobbies remain open!
        if (q != null && q.first == 403 && q.second.contains("build key")) return@withContext OnlineState.OfficialOnly(mine)
        if (q != null && q.first == 409 && q.second.contains("version")) return@withContext OnlineState.DragonVersion(mine)
        var searching = 0
        if (q != null && q.first in 200..299) {
            searching = parseQueuePlayers(q.second)
        }
        OnlineState.Working(mine, searching, latest)
    }

    /** Sums waiting/online players from any Dragon Net / BT4 / Crossplay /v1/queues JSON response. */
    private fun parseQueuePlayers(json: String): Int {
        var total = 0
        runCatching {
            val root = JSONObject(json)
            val w = root.optJSONObject("waiting") ?: return@runCatching
            // Crossplay format: {"waiting":{"S":{"android":N,"pc":M},"total":{"android":N,"pc":M}}}
            val totObj = w.optJSONObject("total")
            if (totObj != null) {
                totObj.keys().forEach { k -> total += totObj.optInt(k, 0).coerceAtLeast(0) }
                return@runCatching
            }
            w.keys().forEach { k ->
                val sub = w.optJSONObject(k)
                if (sub != null) {
                    sub.keys().forEach { sk -> total += sub.optInt(sk, 0).coerceAtLeast(0) }
                } else {
                    total += w.optInt(k, 0).coerceAtLeast(0)
                }
            }
        }
        return total
    }

    /** Dragon Net (BT3): check active healthy workers in parallel (primary + friendly mirror + optional custom override). */
    private suspend fun checkDragon(paths: GamePaths, mine: Int): OnlineState = coroutineScope {
        val urls = dragonUrls(paths)
        val payload = """{"v":${NET_VERSION * 1000 + DRNET_SIM},"rel":$mine}"""
        val results = urls.map { url ->
            async(Dispatchers.IO) {
                url to runCatching { post("$url/v1/queues", payload, 4_000) }.getOrElse { failed(url, it) }
            }
        }.awaitAll()
        var anyWorking = false
        var totalPlayers = 0
        var lastState: OnlineState = OnlineState.Unreachable
        for ((_, q) in results) {
            if (q == null) continue
            if (q.first == 409 && q.second.contains("version")) {
                if (!anyWorking) lastState = OnlineState.DragonVersion(mine)
                continue
            }
            if (q.first == 429) {
                if (!anyWorking) lastState = OnlineState.Limited
                continue
            }
            if (q.first !in 200..299) {
                if (!anyWorking) lastState = unreachable(q.first, q.second)
                continue
            }
            anyWorking = true
            totalPlayers += parseQueuePlayers(q.second)
        }
        if (anyWorking) OnlineState.Working(mine, totalPlayers, 0, dragon = true) else lastState
    }

    /** BT4 Online: isolated from BT3's dragonnet_url.txt (reads bt4_dragonnet_url.txt); HTTP 409 maps to DragonVersion. */
    suspend fun checkBt4(paths: GamePaths, mine: Int): OnlineState = withContext(Dispatchers.IO) {
        lastFailure = null
        val custom = runCatching { File(paths.root, "bt4_dragonnet_url.txt").readText().trim() }.getOrNull()
            ?.takeIf { it.startsWith("https://") }?.trimEnd('/')
        val urls = listOfNotNull(custom, BT4_CASUAL_URL, BT4_CROSSPLAY_URL, BT4_RANKED_URL).distinct()
        val payload = """{"v":$BT4_NET_VERSION,"rel":$mine}"""
        val results = coroutineScope {
            urls.map { url ->
                async(Dispatchers.IO) {
                    url to runCatching { post("$url/v1/queues", payload, 4_000) }.getOrElse { failed(url, it) }
                }
            }.awaitAll()
        }
        var anyWorking = false
        var totalPlayers = 0
        var lastState: OnlineState = OnlineState.Unreachable
        for ((_, q) in results) {
            if (q == null) continue
            if (q.first == 409) {
                if (!anyWorking) lastState = OnlineState.DragonVersion(mine)
                continue
            }
            if (q.first == 429) {
                if (!anyWorking) lastState = OnlineState.Limited
                continue
            }
            if (q.first !in 200..299) {
                if (!anyWorking) lastState = unreachable(q.first, q.second)
                continue
            }
            anyWorking = true
            totalPlayers += parseQueuePlayers(q.second)
        }
        if (anyWorking) OnlineState.Working(mine, totalPlayers, 0, dragon = true) else lastState
    }

    /** BTBR Beta 5 Online: strictly isolated protocol version (v=6055) so BTBR rooms/queues never collide with BT3 or BT4. */
    suspend fun checkBtbr(paths: GamePaths, mine: Int): OnlineState = withContext(Dispatchers.IO) {
        lastFailure = null
        val custom = runCatching { File(paths.root, "btbr_online_url.txt").readText().trim() }.getOrNull()
            ?.takeIf { it.startsWith("https://") }?.trimEnd('/')
        val base = custom ?: BTBR_DEFAULT_URL
        val q = runCatching { post("$base/v1/queues", """{"v":$BTBR_NET_VERSION,"rel":$mine}""", 4_500) }
            .getOrElse { failed(base, it) }
            ?: return@withContext OnlineState.Unreachable
        when {
            q.first == 409 -> OnlineState.DragonVersion(mine)
            q.first == 429 -> OnlineState.Limited
            q.first == 403 && q.second.contains("build key") -> OnlineState.OfficialOnly(mine)
            q.first in 200..299 -> OnlineState.Working(mine, parseQueuePlayers(q.second), 0, dragon = true)
            else -> unreachable(q.first, q.second)
        }
    }

    /** Global Dragon Net reachability & total players summary with automatic HTTP 429/error failover across mirrors. */
    suspend fun checkGlobalSummary(mine: Int): Pair<Boolean, Int> = withContext(Dispatchers.IO) {
        var ok = false
        var total = 0
        val bt3Payload = """{"v":${NET_VERSION * 1000 + DRNET_SIM},"rel":$mine}"""
        for (url in listOf(DRAGON_URL, DRAGON_FRIENDLY_URL)) {
            val r = runCatching { post("$url/v1/queues", bt3Payload, 4_000) }.getOrNull()
            if (r != null && r.first in 200..299) {
                ok = true
                total += parseQueuePlayers(r.second)
                break
            }
        }
        val bt4Payload = """{"v":$BT4_NET_VERSION,"rel":$mine}"""
        for (url in listOf(BT4_CASUAL_URL, BT4_CROSSPLAY_URL, BT4_RANKED_URL)) {
            val r = runCatching { post("$url/v1/queues", bt4Payload, 4_000) }.getOrNull()
            if (r != null && r.first in 200..299) {
                ok = true
                total += parseQueuePlayers(r.second)
                break
            }
        }
        ok to total
    }

    fun release(n: Int): String = "0.${n / 100}.${n % 100}"
}

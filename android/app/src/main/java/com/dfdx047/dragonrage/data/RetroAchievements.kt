// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder
import kotlin.math.PI
import kotlin.math.exp
import kotlin.math.sin
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONObject

data class Achievement(
    val id: Int,
    val title: String,
    val description: String,
    val points: Int,
    val unlocked: Boolean = false,
    val unlockedAt: Long = 0L,
    val fromRetroAchievements: Boolean = false,
)

data class RaAccount(
    val username: String = "",
    val token: String = "",
    val score: Int = 0,
    val connected: Boolean = false,
)

data class RaGameProgress(
    val game: Game,
    val raGameId: Int,
    val achievements: List<Achievement>,
    val syncedWithRa: Boolean = false,
) {
    val total: Int get() = achievements.size
    val unlockedCount: Int get() = achievements.count { it.unlocked }
    val earnedPoints: Int get() = achievements.filter { it.unlocked }.sumOf { it.points }
    val totalPoints: Int get() = achievements.sumOf { it.points }
    val percent: Int get() = if (total == 0) 0 else (unlockedCount * 100) / total
}

/**
 * RetroAchievements integration + local achievement tracker for BT2, BT3, and BT4.
 * Supports official RA Connect API (login2, patch, unlocks, awardachievement) while also providing
 * curated game achievement sets and instant corner-unlock notifications + chime SFX offline/online.
 */
class RetroAchievements private constructor(private val appContext: Context) {

    private val prefs = appContext.getSharedPreferences("retro_achievements", Context.MODE_PRIVATE)
    private val storeDir = File(appContext.getExternalFilesDir(null) ?: appContext.filesDir, "achievements").also { it.mkdirs() }

    private val _account = MutableStateFlow(loadAccount())
    val account: StateFlow<RaAccount> = _account.asStateFlow()

    private val _progress = mutableMapOf<Game, MutableStateFlow<RaGameProgress>>()
    private val _unlockEvents = MutableSharedFlow<Achievement>(extraBufferCapacity = 8)
    /** Emitted whenever an achievement unlocks (observed by Launcher & GameActivity corner toast). */
    val unlockEvents: SharedFlow<Achievement> = _unlockEvents.asSharedFlow()

    fun progress(game: Game): StateFlow<RaGameProgress> =
        _progress.getOrPut(game) { MutableStateFlow(loadProgress(game)) }.asStateFlow()

    private fun loadAccount(): RaAccount {
        val user = prefs.getString("ra_user", "").orEmpty()
        val token = prefs.getString("ra_token", "").orEmpty()
        val score = prefs.getInt("ra_score", 0)
        return RaAccount(user, token, score, user.isNotBlank() && token.isNotBlank())
    }

    private fun saveAccount(acc: RaAccount) {
        prefs.edit()
            .putString("ra_user", acc.username)
            .putString("ra_token", acc.token)
            .putInt("ra_score", acc.score)
            .apply()
        _account.value = acc
    }

    fun logout() {
        saveAccount(RaAccount())
    }

    /** Logs into RetroAchievements.org via official Connect API (`dorequest.php?r=login2`). */
    suspend fun login(username: String, password: String): Result<RaAccount> = withContext(Dispatchers.IO) {
        runCatching {
            val u = username.trim()
            if (u.isEmpty() || password.isEmpty()) error("Informe usuário e senha do RetroAchievements.")
            val body = "r=login2&u=${enc(u)}&p=${enc(password)}"
            val json = JSONObject(postRa(body))
            if (!json.optBoolean("Success", false)) {
                error(json.optString("Error", "Falha no login RetroAchievements."))
            }
            val acc = RaAccount(
                username = json.optString("User", u),
                token = json.optString("Token", ""),
                score = json.optInt("Score", 0),
                connected = true,
            )
            if (acc.token.isBlank()) error("Token RetroAchievements não recebido.")
            saveAccount(acc)
            // Sync all 3 games right after login
            for (g in Game.entries) runCatching { syncGame(g) }
            acc
        }
    }

    /** Syncs achievement definitions & user unlocks from RetroAchievements.org for the given game. */
    suspend fun syncGame(game: Game): Result<RaGameProgress> = withContext(Dispatchers.IO) {
        runCatching {
            val acc = _account.value
            if (!acc.connected) error("Conecte sua conta RetroAchievements primeiro.")
            val gameId = raGameId(game)
            val patchJson = JSONObject(getRa("r=patch&u=${enc(acc.username)}&t=${enc(acc.token)}&g=$gameId"))
            if (!patchJson.optBoolean("Success", false)) {
                error(patchJson.optString("Error", "Não foi possível carregar conquistas do jogo #$gameId."))
            }
            val unlocksJson = runCatching {
                JSONObject(getRa("r=unlocks&u=${enc(acc.username)}&t=${enc(acc.token)}&g=$gameId&h=0"))
            }.getOrNull()
            val unlockedIds = mutableSetOf<Int>()
            val arrUnlocks = unlocksJson?.optJSONArray("UserUnlocks")
            if (arrUnlocks != null) {
                for (i in 0 until arrUnlocks.length()) unlockedIds += arrUnlocks.optInt(i)
            }
            val existing = loadProgress(game).achievements.associateBy { it.id }
            val patchData = patchJson.optJSONObject("PatchData")
            val arr = patchData?.optJSONArray("Achievements") ?: JSONArray()
            val parsed = mutableListOf<Achievement>()
            for (i in 0 until arr.length()) {
                val o = arr.getJSONObject(i)
                val id = o.optInt("ID")
                if (id <= 0) continue
                val wasLocal = existing[id]?.unlocked == true
                val isUnl = (id in unlockedIds) || wasLocal
                parsed += Achievement(
                    id = id,
                    title = o.optString("Title", "Conquista #$id"),
                    description = o.optString("Description", ""),
                    points = o.optInt("Points", 5),
                    unlocked = isUnl,
                    unlockedAt = if (isUnl) existing[id]?.unlockedAt?.takeIf { it > 0L } ?: System.currentTimeMillis() else 0L,
                    fromRetroAchievements = true,
                )
            }
            val list = if (parsed.isNotEmpty()) parsed else defaultAchievements(game)
            val prog = RaGameProgress(game, gameId, list, syncedWithRa = parsed.isNotEmpty())
            saveProgress(prog)
            _progress.getOrPut(game) { MutableStateFlow(prog) }.value = prog
            prog
        }
    }

    /** Unlocks an achievement locally (and submits to RetroAchievements when connected & RA-backed). */
    fun unlock(game: Game, achievementId: Int, playSound: Boolean = true): Achievement? {
        val flow = _progress.getOrPut(game) { MutableStateFlow(loadProgress(game)) }
        val cur = flow.value
        val target = cur.achievements.firstOrNull { it.id == achievementId } ?: return null
        if (target.unlocked) return null
        val updated = target.copy(unlocked = true, unlockedAt = System.currentTimeMillis())
        val next = cur.copy(achievements = cur.achievements.map { if (it.id == achievementId) updated else it })
        saveProgress(next)
        flow.value = next
        _unlockEvents.tryEmit(updated)
        if (playSound) playUnlockChime()
        // Submit to RA asynchronously if connected & RA achievement
        val acc = _account.value
        if (acc.connected && updated.fromRetroAchievements) {
            Thread {
                runCatching {
                    getRa("r=awardachievement&u=${enc(acc.username)}&t=${enc(acc.token)}&a=${updated.id}&h=0")
                }
            }.start()
        }
        return updated
    }

    /** Triggers a preview unlock notification + chime SFX (without permanently spoofing locked RA achievements). */
    fun triggerTestNotification(game: Game): Achievement {
        val sample = Achievement(
            id = 9999,
            title = "Super Saiyajin Desperto!",
            description = "Conquistas RetroAchievements ativas em ${game.shortTitle}.",
            points = 10,
            unlocked = true,
            unlockedAt = System.currentTimeMillis(),
        )
        _unlockEvents.tryEmit(sample)
        playUnlockChime()
        return sample
    }

    /** Called by GameActivity when a real match/session starts to award the "First Match" milestone cleanly. */
    fun recordMatchStarted(game: Game) {
        val firstId = defaultAchievements(game).first().id
        unlock(game, firstId, playSound = true)
    }

    private fun progressFile(game: Game) = File(storeDir, "progress_${game.id}.json")

    private fun loadProgress(game: Game): RaGameProgress {
        val f = progressFile(game)
        val defaults = defaultAchievements(game)
        if (!f.exists()) return RaGameProgress(game, raGameId(game), defaults, syncedWithRa = false)
        return runCatching {
            val root = JSONObject(f.readText())
            val synced = root.optBoolean("synced", false)
            val arr = root.optJSONArray("items") ?: JSONArray()
            val list = (0 until arr.length()).map { i ->
                val o = arr.getJSONObject(i)
                Achievement(
                    id = o.getInt("id"),
                    title = o.getString("title"),
                    description = o.optString("desc", ""),
                    points = o.optInt("pts", 5),
                    unlocked = o.optBoolean("unlocked", false),
                    unlockedAt = o.optLong("at", 0L),
                    fromRetroAchievements = o.optBoolean("ra", false),
                )
            }
            RaGameProgress(game, raGameId(game), if (list.isNotEmpty()) list else defaults, synced)
        }.getOrElse { RaGameProgress(game, raGameId(game), defaults, syncedWithRa = false) }
    }

    private fun saveProgress(prog: RaGameProgress) {
        runCatching {
            val arr = JSONArray()
            for (a in prog.achievements) {
                arr.put(JSONObject().apply {
                    put("id", a.id)
                    put("title", a.title)
                    put("desc", a.description)
                    put("pts", a.points)
                    put("unlocked", a.unlocked)
                    put("at", a.unlockedAt)
                    put("ra", a.fromRetroAchievements)
                })
            }
            val root = JSONObject().apply {
                put("game", prog.game.id)
                put("raGameId", prog.raGameId)
                put("synced", prog.syncedWithRa)
                put("items", arr)
            }
            progressFile(prog.game).writeText(root.toString())
        }
    }

    private fun getRa(query: String): String {
        val conn = (URL("https://retroachievements.org/dorequest.php?$query").openConnection() as HttpURLConnection).apply {
            requestMethod = "GET"
            connectTimeout = 10_000
            readTimeout = 12_000
            setRequestProperty("User-Agent", "DragonRage-Android/1.1")
        }
        return conn.inputStream.bufferedReader().use { it.readText() }
    }

    private fun postRa(formBody: String): String {
        val conn = (URL("https://retroachievements.org/dorequest.php").openConnection() as HttpURLConnection).apply {
            requestMethod = "POST"
            doOutput = true
            connectTimeout = 10_000
            readTimeout = 12_000
            setRequestProperty("User-Agent", "DragonRage-Android/1.1")
            setRequestProperty("Content-Type", "application/x-www-form-urlencoded")
        }
        conn.outputStream.use { it.write(formBody.toByteArray(Charsets.UTF_8)) }
        return conn.inputStream.bufferedReader().use { it.readText() }
    }

    private fun enc(v: String) = URLEncoder.encode(v, "UTF-8")

    companion object {
        @Volatile private var instance: RetroAchievements? = null
        fun get(context: Context): RetroAchievements =
            instance ?: synchronized(this) { instance ?: RetroAchievements(context.applicationContext).also { instance = it } }

        /** Official RetroAchievements PS2 game IDs. */
        fun raGameId(game: Game): Int = when (game) {
            Game.BT2 -> 20905 // Dragon Ball Z: Budokai Tenkaichi 2 (PS2)
            Game.BT3 -> 20911 // Dragon Ball Z: Budokai Tenkaichi 3 (PS2)
            Game.BT4 -> 20911 // Budokai Tenkaichi 4 (BT3-compatible set)
            Game.BTBR -> 20911 // DBSBT: Versão Brasileira (BT3-compatible set)
        }

        private val Game.shortTitle: String
            get() = when (this) {
                Game.BT2 -> "BT2"
                Game.BT3 -> "BT3"
                Game.BT4 -> "BT4"
                Game.BTBR -> "BTBR"
            }

        /** Plays a crisp, bright 3-note golden unlock chime (C6 -> E6 -> G6) via AudioTrack on a daemon thread. */
        fun playUnlockChime() {
            Thread {
                runCatching {
                    val sr = 22050
                    val notes = doubleArrayOf(1046.50, 1318.51, 1567.98)
                    val noteMs = 110
                    val tailMs = 240
                    val totalSamples = sr * (notes.size * noteMs + tailMs) / 1000
                    val pcm = ShortArray(totalSamples)
                    for (idx in notes.indices) {
                        val start = idx * sr * noteMs / 1000
                        val durSamples = sr * (noteMs + tailMs) / 1000
                        val freq = notes[idx]
                        for (i in 0 until durSamples) {
                            val pos = start + i
                            if (pos >= totalSamples) break
                            val t = i.toDouble() / sr
                            val env = exp(-t * 9.0) * (1.0 - exp(-t * 140.0))
                            val s = (sin(2.0 * PI * freq * t) + 0.35 * sin(4.0 * PI * freq * t)) * env * 0.32
                            val mixed = pcm[pos] + (s * Short.MAX_VALUE).toInt()
                            pcm[pos] = mixed.coerceIn(Short.MIN_VALUE.toInt(), Short.MAX_VALUE.toInt()).toShort()
                        }
                    }
                    val track = AudioTrack.Builder()
                        .setAudioAttributes(
                            AudioAttributes.Builder()
                                .setUsage(AudioAttributes.USAGE_GAME)
                                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                                .build(),
                        )
                        .setAudioFormat(
                            AudioFormat.Builder()
                                .setSampleRate(sr)
                                .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                                .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
                                .build(),
                        )
                        .setBufferSizeInBytes(pcm.size * 2)
                        .setTransferMode(AudioTrack.MODE_STATIC)
                        .build()
                    track.write(pcm, 0, pcm.size)
                    track.play()
                    Thread.sleep(700)
                    track.stop()
                    track.release()
                }
            }.start()
        }

        private fun defaultAchievements(game: Game): List<Achievement> = when (game) {
            Game.BT2 -> listOf(
                Achievement(201, "Despertar do Guerreiro Z", "Inicie sua primeira batalha em Budokai Tenkaichi 2 no DragonRage.", 5),
                Achievement(202, "Saga Saiyajin", "Derrote Raditz e Vegeta na Dragon Adventure.", 10),
                Achievement(203, "Lendário Super Saiyajin", "Ative uma transformação durante uma luta intensa.", 10),
                Achievement(204, "Mestre do Z-Counter", "Execute uma esquiva perfeita contra um golpe especial.", 15),
                Achievement(205, "Campeão do Torneio Mundial", "Vença o World Tournament em qualquer dificuldade.", 25),
                Achievement(206, "Duelo Online BT2", "Participe de uma partida online pelo DragonRage.", 15),
            )
            Game.BT3 -> listOf(
                Achievement(301, "Primeiro Combate no DragonRage", "Entre em uma luta real em Budokai Tenkaichi 3.", 5),
                Achievement(302, "Kamehameha Supremo", "Finalize um oponente usando um Ultimate Blast.", 10),
                Achievement(303, "Combo Relâmpago", "Encaixe uma sequência de 10 ou mais hits em batalha.", 10),
                Achievement(304, "Mestre do Dragon History", "Conclua um cenário completo na Saga Saiyajin.", 15),
                Achievement(305, "Poder dos Mods", "Inicie uma batalha com um mod de estágio, personagem ou script ativo.", 10),
                Achievement(306, "Arena Sparking! ZERO", "Jogue com o HUD e a Câmera Sparking! ZERO ativados.", 10),
                Achievement(307, "Torneio Budokai Online", "Conecte-se e dispute uma luta no modo Online.", 25),
                Achievement(308, "Guerreiro de 60 FPS", "Mantenha combate fluido com ZeroFG 2.0 ativado.", 15),
            )
            Game.BT4 -> listOf(
                Achievement(401, "Bem-vindo ao Universo Super", "Inicie sua primeira batalha em Budokai Tenkaichi 4.", 5),
                Achievement(402, "Instinto Superior", "Lute em Budokai Tenkaichi 4 com transformações da saga Super.", 15),
                Achievement(403, "Dupla Tag Team", "Dispute uma batalha em equipe 2v2 no modo Tag Team.", 15),
                Achievement(404, "Torneio do Poder", "Vença um confronto completo na arena do Torneio.", 25),
                Achievement(405, "Visual HD Remasterizado", "Ative texturas HD ou modo BT3 Rebuild no BT4.", 10),
                Achievement(406, "Desafiante Online BT4", "Participe de uma partida online em Budokai Tenkaichi 4.", 25),
            )
            Game.BTBR -> listOf(
                Achievement(501, "Estreia na Versão Brasileira", "Inicie DBSBT: Versão Brasileira (MaxBound Studios) no DragonRage.", 5),
                Achievement(502, "Dublagem Lendária", "Dispute uma luta completa na edição brasileira Beta 5.", 10),
                Achievement(503, "Elenco Expandido", "Explore os novos personagens e trajes exclusivos da Versão Brasileira.", 15),
                Achievement(504, "Choque de Poderes", "Vença um Beam Struggle com máxima energia na Beta 5.", 15),
                Achievement(505, "Esferas do Dragão BR", "Desbloqueie recompensas com os dragões na edição brasileira.", 20),
            )
        }
    }
}

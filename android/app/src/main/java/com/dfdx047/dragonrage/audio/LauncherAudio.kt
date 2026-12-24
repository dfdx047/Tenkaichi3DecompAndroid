package com.dfdx047.dragonrage.audio

import android.content.Context
import android.media.AudioAttributes
import android.media.MediaPlayer
import android.media.SoundPool
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.UiState
import kotlin.math.pow

/**
 * Subtle, minimalist audio engine for the Dragon Rage launcher:
 *  - Seamless looping ambient BGM tailored to each game (Welcome, BT3, BT4 Ultra Instinct, BT2 Future/Classic)
 *    with gentle fade-out / fade-in transitions when switching games.
 *  - Low-latency SoundPool UI SFX for navigation, confirm, back, tabs, switches, Dragon Ball intro, and launch.
 *  - Automatically pauses when the launcher goes to background or a native game starts (zero conflict with AAudio).
 */
class LauncherAudio private constructor(private val appContext: Context) {

    enum class Track(val resId: Int) {
        WELCOME(R.raw.bgm_welcome),
        BT3(R.raw.bgm_bt3),
        BT4(R.raw.bgm_bt4),
        BT2(R.raw.bgm_bt2),
        BTBR(R.raw.bgm_bt4);

        companion object {
            fun forGame(game: Game?): Track = when (game) {
                Game.BT3 -> BT3
                Game.BT4 -> BT4
                Game.BT2 -> BT2
                Game.BTBR -> BTBR
                null -> WELCOME
            }
        }
    }

    enum class Sfx(val resId: Int, val baseGain: Float = 1f) {
        MOVE(R.raw.sfx_move, 0.55f),
        CONFIRM(R.raw.sfx_confirm, 0.72f),
        BACK(R.raw.sfx_back, 0.65f),
        TAB(R.raw.sfx_tab, 0.62f),
        TOGGLE(R.raw.sfx_toggle, 0.58f),
        DRAGONBALL(R.raw.sfx_dragonball, 0.75f),
        LAUNCH(R.raw.sfx_launch, 0.85f),
    }

    private val mainHandler = Handler(Looper.getMainLooper())
    private val sfxIds = HashMap<Sfx, Int>()
    private val loadedIds = HashSet<Int>()
    private var pool: SoundPool? = null
    private var player: MediaPlayer? = null
    private var currentTrack: Track? = null
    private var desiredTrack: Track = Track.WELCOME
    private var inForeground = false
    private var fadeRunnable: Runnable? = null
    private var lastMoveAt = 0L
    private var trackGen = 0
    private var preparing = false

    @Volatile private var musicOn = true
    @Volatile private var musicGain = 0.25f
    @Volatile private var sfxOn = true
    @Volatile private var sfxGain = 0.45f

    init {
        Thread({
            runCatching {
                val attrs = AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_GAME)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                    .build()
                val sp = SoundPool.Builder().setMaxStreams(5).setAudioAttributes(attrs).build()
                sp.setOnLoadCompleteListener { _, sampleId, status ->
                    if (status == 0) synchronized(loadedIds) { loadedIds.add(sampleId) }
                }
                Sfx.entries.forEach { s ->
                    sfxIds[s] = sp.load(appContext, s.resId, 1)
                }
                pool = sp
            }
        }, "dr-sfx-load").apply { isDaemon = true }.start()
    }

    /** Perceptual curve so 35% feels genuinely subtle and pleasant in the background. */
    private fun perceptual(pct: Int, ceiling: Float): Float {
        val x = (pct.coerceIn(0, 100) / 100f)
        return (x.pow(1.45f) * ceiling).coerceIn(0f, 1f)
    }

    fun applyPrefs(ui: UiState) {
        musicOn = ui.musicEnabled
        musicGain = perceptual(ui.musicVolume, 0.52f)
        sfxOn = ui.sfxEnabled
        sfxGain = perceptual(ui.sfxVolume, 0.78f)
        mainHandler.post {
            if (!musicOn || musicGain <= 0.001f || !inForeground) {
                fadeOutAndStop(180)
            } else if (player == null || currentTrack != desiredTrack) {
                startTrack(desiredTrack)
            } else {
                runCatching { player?.setVolume(musicGain, musicGain) }
            }
        }
    }

    fun setTrack(track: Track) {
        desiredTrack = track
        mainHandler.post {
            if (!inForeground || !musicOn || musicGain <= 0.001f) {
                if (currentTrack != track) stopImmediate()
                return@post
            }
            if (currentTrack == track && player?.isPlaying == true) return@post
            if (player != null) {
                fadeOutAndThen(200) {
                    if (inForeground && musicOn && desiredTrack == track) startTrack(track)
                }
            } else {
                startTrack(track)
            }
        }
    }

    fun onForeground() {
        inForeground = true
        mainHandler.post {
            if (musicOn && musicGain > 0.001f) {
                if (player != null && currentTrack == desiredTrack) {
                    if (!preparing) {
                        runCatching {
                            if (player?.isPlaying != true) player?.start()
                            fadeVolume(0f, musicGain, 260)
                        }
                    }
                } else {
                    startTrack(desiredTrack)
                }
            }
        }
    }

    fun onBackground() {
        inForeground = false
        mainHandler.post {
            cancelFade()
            runCatching {
                player?.let {
                    if (it.isPlaying) it.pause()
                    it.setVolume(0f, 0f)
                }
            }
        }
    }

    fun playSfx(sfx: Sfx) {
        if (!sfxOn || sfxGain <= 0.001f) return
        val now = SystemClock.uptimeMillis()
        if (sfx == Sfx.MOVE) {
            if (now - lastMoveAt < 34L) return
            lastMoveAt = now
        }
        val id = sfxIds[sfx] ?: return
        val ready = synchronized(loadedIds) { id in loadedIds }
        if (!ready) return
        val vol = (sfxGain * sfx.baseGain).coerceIn(0f, 1f)
        runCatching { pool?.play(id, vol, vol, 1, 0, 1.0f) }
    }

    private fun startTrack(track: Track) {
        stopImmediate()
        val gen = ++trackGen
        preparing = true
        currentTrack = track
        runCatching {
            val afd = appContext.resources.openRawResourceFd(track.resId) ?: run {
                preparing = false
                currentTrack = null
                return
            }
            val mp = MediaPlayer()
            mp.setAudioAttributes(
                AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_GAME)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                    .build(),
            )
            afd.use { mp.setDataSource(it.fileDescriptor, it.startOffset, it.length) }
            mp.isLooping = true
            mp.setVolume(0f, 0f)
            mp.setOnPreparedListener { ready ->
                if (trackGen != gen || !inForeground || !musicOn || musicGain <= 0.001f || desiredTrack != track) {
                    runCatching { ready.release() }
                    if (player === ready) {
                        player = null
                        currentTrack = null
                        preparing = false
                    }
                    return@setOnPreparedListener
                }
                preparing = false
                runCatching {
                    ready.start()
                    fadeVolume(0f, musicGain, 340)
                }
            }
            mp.setOnErrorListener { failed, _, _ ->
                runCatching { failed.release() }
                if (player === failed) {
                    player = null
                    currentTrack = null
                    preparing = false
                }
                true
            }
            player = mp
            mp.prepareAsync()
        }.onFailure {
            preparing = false
            currentTrack = null
            player = null
        }
    }

    private fun fadeOutAndStop(durationMs: Int) {
        if (player == null) return
        fadeOutAndThen(durationMs) { stopImmediate() }
    }

    private fun fadeOutAndThen(durationMs: Int, onDone: () -> Unit) {
        cancelFade()
        val mp = player ?: run { onDone(); return }
        val steps = 8
        val stepMs = (durationMs / steps).coerceAtLeast(15).toLong()
        val startVol = musicGain
        var step = 0
        val r = object : Runnable {
            override fun run() {
                step++
                val v = (startVol * (1f - step.toFloat() / steps)).coerceAtLeast(0f)
                runCatching { mp.setVolume(v, v) }
                if (step < steps) {
                    mainHandler.postDelayed(this, stepMs)
                } else {
                    fadeRunnable = null
                    onDone()
                }
            }
        }
        fadeRunnable = r
        mainHandler.post(r)
    }

    private fun fadeVolume(from: Float, to: Float, durationMs: Int) {
        cancelFade()
        val mp = player ?: return
        val steps = 10
        val stepMs = (durationMs / steps).coerceAtLeast(18).toLong()
        var step = 0
        val r = object : Runnable {
            override fun run() {
                step++
                val t = (step.toFloat() / steps).coerceIn(0f, 1f)
                val v = (from + (to - from) * t).coerceIn(0f, 1f)
                runCatching { mp.setVolume(v, v) }
                if (step < steps && player === mp && inForeground && musicOn) {
                    mainHandler.postDelayed(this, stepMs)
                } else {
                    fadeRunnable = null
                }
            }
        }
        fadeRunnable = r
        mainHandler.post(r)
    }

    private fun cancelFade() {
        fadeRunnable?.let { mainHandler.removeCallbacks(it) }
        fadeRunnable = null
    }

    private fun stopImmediate() {
        cancelFade()
        trackGen++
        val old = player
        val wasPreparing = preparing
        player = null
        currentTrack = null
        preparing = false
        if (old != null) {
            Thread({
                runCatching {
                    if (!wasPreparing && old.isPlaying) old.stop()
                    old.release()
                }
            }, "dr-bgm-release").apply { isDaemon = true }.start()
        }
    }

    companion object {
        @Volatile private var instance: LauncherAudio? = null
        fun get(context: Context): LauncherAudio =
            instance ?: synchronized(this) { instance ?: LauncherAudio(context.applicationContext).also { instance = it } }
    }
}

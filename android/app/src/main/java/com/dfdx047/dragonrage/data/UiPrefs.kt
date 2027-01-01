// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.content.Context
import com.dfdx047.dragonrage.ui.theme.ThemeMode
import java.io.File
import java.util.Properties
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

/** How the launcher responds to touch vs physical controllers. */
enum class LauncherInputMode { AUTO, TOUCH_ONLY, GAMEPAD_ONLY }

/** Confirm / Back mapping inside the launcher menus. */
enum class LauncherButtonLayout { STANDARD, NINTENDO }

/** Button glyphs shown in the minimalist controller hint bar. */
enum class LauncherIconStyle { AUTO, PLAYSTATION, XBOX, NINTENDO }

/** Welcome screen entrance animation: V3 interactive diagonal cut is default, V1/V2 trigger as rare events. */
enum class WelcomeAnimMode { DEFAULT_WITH_RARE, ALWAYS_V3, ALWAYS_V1, ALWAYS_V2 }

data class UiState(
    val theme: ThemeMode = ThemeMode.DARK,
    val dynamicColor: Boolean = false,
    val inputMode: LauncherInputMode = LauncherInputMode.AUTO,
    val buttonLayout: LauncherButtonLayout = LauncherButtonLayout.STANDARD,
    val iconStyle: LauncherIconStyle = LauncherIconStyle.AUTO,
    val shoulderTabs: Boolean = true,
    val startQuickPlay: Boolean = true,
    val stickDeadzone: Int = 35,
    val musicEnabled: Boolean = true,
    val musicVolume: Int = 35,
    val sfxEnabled: Boolean = true,
    val sfxVolume: Int = 55,
    val welcomeAnim: WelcomeAnimMode = WelcomeAnimMode.DEFAULT_WITH_RARE,
    val onboardingDone: Boolean = false,
    val studioGuideSeenV1: Boolean = false,
    val studioTargetChosen: Boolean = false,
)

/** The launcher's own look, audio, and controller navigation settings, kept apart from engine settings. */
class UiPrefs private constructor(context: Context) {
    companion object {
        @Volatile private var one: UiPrefs? = null
        private const val THEME_FILE = "ui_theme.properties"

        /** One for the whole app: the welcome screen and all games' pages see the same look & preferences. */
        fun get(context: Context): UiPrefs = one ?: synchronized(this) { one ?: UiPrefs(context.applicationContext).also { one = it } }

        /**
         * Reads the launcher's active theme & Material You flag from a multi-process-safe properties file so
         * `:game` (BT3), `:bt4` (BT4), and `:game_bt2` (BT2) always match the launcher's current theme.
         */
        fun readSharedTheme(context: Context): Pair<ThemeMode, Boolean> {
            val f = File(context.applicationContext.filesDir, THEME_FILE)
            if (f.exists()) {
                runCatching {
                    val p = Properties()
                    f.inputStream().use { p.load(it) }
                    val mode = runCatching { ThemeMode.valueOf(p.getProperty("theme", ThemeMode.DARK.name)) }.getOrDefault(ThemeMode.DARK)
                    val dyn = p.getProperty("dynamic", "false").toBoolean()
                    return mode to dyn
                }
            }
            val sp = context.applicationContext.getSharedPreferences("ui", Context.MODE_PRIVATE)
            val mode = runCatching { ThemeMode.valueOf(sp.getString("theme", ThemeMode.DARK.name) ?: ThemeMode.DARK.name) }.getOrDefault(ThemeMode.DARK)
            return mode to sp.getBoolean("dynamic", false)
        }
    }

    private val appContext = context.applicationContext
    private val prefs = appContext.getSharedPreferences("ui", Context.MODE_PRIVATE)
    private val _state = MutableStateFlow(load())
    val state: StateFlow<UiState> = _state.asStateFlow()

    init {
        if (!File(appContext.filesDir, THEME_FILE).exists()) {
            writeSharedTheme(_state.value.theme, _state.value.dynamicColor)
        }
    }

    private fun writeSharedTheme(mode: ThemeMode, dynamicColor: Boolean) {
        runCatching {
            val dir = appContext.filesDir.also { it.mkdirs() }
            val dst = File(dir, THEME_FILE)
            val tmp = File(dir, "$THEME_FILE.tmp")
            val p = Properties().apply {
                setProperty("theme", mode.name)
                setProperty("dynamic", dynamicColor.toString())
            }
            tmp.outputStream().use { p.store(it, "DragonRage shared theme") }
            if (!tmp.renameTo(dst)) {
                tmp.copyTo(dst, overwrite = true)
                tmp.delete()
            }
        }
    }

    private fun <T : Enum<T>> readEnum(key: String, default: T, parse: (String) -> T): T =
        runCatching { prefs.getString(key, null)?.let(parse) ?: default }.getOrDefault(default)

    private fun load() = UiState(
        theme = readEnum("theme", ThemeMode.DARK) { ThemeMode.valueOf(it) },
        dynamicColor = prefs.getBoolean("dynamic", false),
        inputMode = readEnum("input_mode", LauncherInputMode.AUTO) { LauncherInputMode.valueOf(it) },
        buttonLayout = readEnum("button_layout", LauncherButtonLayout.STANDARD) { LauncherButtonLayout.valueOf(it) },
        iconStyle = readEnum("icon_style", LauncherIconStyle.AUTO) { LauncherIconStyle.valueOf(it) },
        shoulderTabs = prefs.getBoolean("shoulder_tabs", true),
        startQuickPlay = prefs.getBoolean("start_quick_play", true),
        stickDeadzone = prefs.getInt("stick_deadzone", 35).coerceIn(15, 70),
        musicEnabled = prefs.getBoolean("music_enabled", true),
        musicVolume = prefs.getInt("music_volume", 35).coerceIn(0, 100),
        sfxEnabled = prefs.getBoolean("sfx_enabled", true),
        sfxVolume = prefs.getInt("sfx_volume", 55).coerceIn(0, 100),
        welcomeAnim = readEnum("welcome_anim", WelcomeAnimMode.DEFAULT_WITH_RARE) { WelcomeAnimMode.valueOf(it) },
        onboardingDone = prefs.getBoolean("onboarding_done", false),
        studioGuideSeenV1 = prefs.getBoolean("studio_guide_seen_v1", false),
        studioTargetChosen = prefs.getBoolean("studio_target_chosen", false),
    )

    private fun update(edit: android.content.SharedPreferences.Editor.() -> Unit, next: UiState.() -> UiState) {
        prefs.edit().apply(edit).apply()
        _state.value = _state.value.next()
    }

    fun setTheme(mode: ThemeMode) {
        update({ putString("theme", mode.name) }) { copy(theme = mode) }
        writeSharedTheme(mode, _state.value.dynamicColor)
    }

    fun setDynamic(on: Boolean) {
        update({ putBoolean("dynamic", on) }) { copy(dynamicColor = on) }
        writeSharedTheme(_state.value.theme, on)
    }
    fun setInputMode(mode: LauncherInputMode) = update({ putString("input_mode", mode.name) }) { copy(inputMode = mode) }
    fun setButtonLayout(layout: LauncherButtonLayout) = update({ putString("button_layout", layout.name) }) { copy(buttonLayout = layout) }
    fun setIconStyle(style: LauncherIconStyle) = update({ putString("icon_style", style.name) }) { copy(iconStyle = style) }
    fun setShoulderTabs(on: Boolean) = update({ putBoolean("shoulder_tabs", on) }) { copy(shoulderTabs = on) }
    fun setStartQuickPlay(on: Boolean) = update({ putBoolean("start_quick_play", on) }) { copy(startQuickPlay = on) }
    fun setStickDeadzone(pct: Int) = update({ putInt("stick_deadzone", pct.coerceIn(15, 70)) }) { copy(stickDeadzone = pct.coerceIn(15, 70)) }
    fun setMusicEnabled(on: Boolean) = update({ putBoolean("music_enabled", on) }) { copy(musicEnabled = on) }
    fun setMusicVolume(vol: Int) = update({ putInt("music_volume", vol.coerceIn(0, 100)) }) { copy(musicVolume = vol.coerceIn(0, 100)) }
    fun setSfxEnabled(on: Boolean) = update({ putBoolean("sfx_enabled", on) }) { copy(sfxEnabled = on) }
    fun setSfxVolume(vol: Int) = update({ putInt("sfx_volume", vol.coerceIn(0, 100)) }) { copy(sfxVolume = vol.coerceIn(0, 100)) }
    fun setWelcomeAnim(mode: WelcomeAnimMode) = update({ putString("welcome_anim", mode.name) }) { copy(welcomeAnim = mode) }
    fun setOnboardingDone(done: Boolean) = update({ putBoolean("onboarding_done", done) }) { copy(onboardingDone = done) }
    fun setStudioGuideSeenV1(seen: Boolean) = update({ putBoolean("studio_guide_seen_v1", seen) }) { copy(studioGuideSeenV1 = seen) }
    fun setStudioTargetChosen(chosen: Boolean) = update({ putBoolean("studio_target_chosen", chosen) }) { copy(studioTargetChosen = chosen) }

    /** Dedicated Studio target game (BT3, BT4, or BTBR; never BT2). */
    val studioGame: Game
        get() {
            val saved = Game.of(prefs.getString("studio_game", null))
            return if (saved == Game.BT2) {
                val fallback = game
                if (fallback == Game.BT2) Game.BT3 else fallback
            } else {
                saved
            }
        }

    fun setStudioGame(g: Game) {
        val safe = if (g == Game.BT2) Game.BT3 else g
        prefs.edit().putString("studio_game", safe.id).putBoolean("studio_target_chosen", true).apply()
        _state.value = _state.value.copy(studioTargetChosen = true)
    }

    /** The game chosen last on the welcome screen (Game.id). */
    val game: Game get() = Game.of(prefs.getString("game", null))
    fun setGame(g: Game) { prefs.edit().putString("game", g.id).apply() }
}

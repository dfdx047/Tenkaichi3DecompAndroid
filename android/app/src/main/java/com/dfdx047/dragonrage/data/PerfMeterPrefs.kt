// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.content.Context
import java.io.File
import java.util.Properties
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

/**
 * Global configuration for the unified, draggable, theme-synced FPS & telemetry overlay shared across
 * Budokai Tenkaichi 3 (`:game`), Budokai Tenkaichi 4 (`:bt4`), Budokai Tenkaichi 2 (`:game_bt2`),
 * and the main Launcher process.
 */
data class PerfMeterConfig(
    val enabled: Boolean = false,
    val showFps: Boolean = true,
    val showCpu: Boolean = true,
    val showCpuTemp: Boolean = true,
    val showGpu: Boolean = true,
    val showGpuTemp: Boolean = true,
    val showBattery: Boolean = true,
    val showBatteryTemp: Boolean = true,
    val posX: Float = 0.015f,
    val posY: Float = 0.02f,
) {
    /** True if at least one metric line is selected. */
    fun hasAnyMetric(): Boolean =
        showFps || showCpu || showCpuTemp || showGpu || showGpuTemp || showBattery || showBatteryTemp
}

/**
 * Multi-process-safe store backed by `<filesDir>/perf_meter.properties` (atomic tmp -> rename).
 * Changing any toggle in the Launcher OR inside BT3/BT4/BT2 immediately updates the global file
 * so all 3 games and the Launcher stay 100% in sync.
 */
class PerfMeterPrefs private constructor(context: Context) {
    companion object {
        private const val FILE_NAME = "perf_meter.properties"
        @Volatile private var instance: PerfMeterPrefs? = null

        fun get(context: Context): PerfMeterPrefs =
            instance ?: synchronized(this) {
                instance ?: PerfMeterPrefs(context.applicationContext).also { instance = it }
            }
    }

    private val appContext = context.applicationContext
    private val file = File(appContext.filesDir, FILE_NAME)
    private val _state = MutableStateFlow(readFromDisk())
    val state: StateFlow<PerfMeterConfig> = _state.asStateFlow()

    /** Re-reads the properties file from disk (call on resume or when opening overlays across processes). */
    fun reload(): PerfMeterConfig {
        val fresh = readFromDisk()
        _state.value = fresh
        return fresh
    }

    fun current(): PerfMeterConfig = reload()

    fun update(transform: (PerfMeterConfig) -> PerfMeterConfig): PerfMeterConfig {
        val base = readFromDisk()
        val next = transform(base).let {
            it.copy(
                posX = it.posX.coerceIn(0f, 1f),
                posY = it.posY.coerceIn(0f, 1f),
            )
        }
        writeToDisk(next)
        _state.value = next
        return next
    }

    fun setEnabled(enabled: Boolean): PerfMeterConfig = update { it.copy(enabled = enabled) }

    fun setPosition(normX: Float, normY: Float): PerfMeterConfig =
        update { it.copy(posX = normX.coerceIn(0f, 1f), posY = normY.coerceIn(0f, 1f)) }

    fun resetPosition(): PerfMeterConfig = setPosition(0.015f, 0.02f)

    private fun readFromDisk(): PerfMeterConfig {
        if (!file.exists()) {
            // One-time migration from legacy per-game meter switches if the user already enabled FPS before.
            val legacyEnabled = runCatching {
                val bt3On = EngineSettings(GamePaths(appContext, Game.BT3).settings).get(EngineSettings.METER, 0) != 0
                val bt4On = EngineSettings(GamePaths(appContext, Game.BT4).settings).get(EngineSettings.METER, 0) != 0
                val bt2On = Bt2Settings(GamePaths(appContext, Game.BT2)).load().showFrameRate
                bt3On || bt4On || bt2On
            }.getOrDefault(false)
            val initial = PerfMeterConfig(enabled = legacyEnabled)
            writeToDisk(initial)
            return initial
        }
        return runCatching {
            val p = Properties()
            file.inputStream().use { p.load(it) }
            fun bool(k: String, d: Boolean) = p.getProperty(k)?.toBooleanStrictOrNull() ?: d
            fun flt(k: String, d: Float) = p.getProperty(k)?.toFloatOrNull()?.takeIf { it.isFinite() } ?: d
            PerfMeterConfig(
                enabled = bool("enabled", false),
                showFps = bool("show_fps", true),
                showCpu = bool("show_cpu", true),
                showCpuTemp = bool("show_cpu_temp", true),
                showGpu = bool("show_gpu", true),
                showGpuTemp = bool("show_gpu_temp", true),
                showBattery = bool("show_battery", true),
                showBatteryTemp = bool("show_battery_temp", true),
                posX = flt("pos_x", 0.015f).coerceIn(0f, 1f),
                posY = flt("pos_y", 0.02f).coerceIn(0f, 1f),
            )
        }.getOrDefault(PerfMeterConfig())
    }

    private fun writeToDisk(c: PerfMeterConfig) {
        runCatching {
            appContext.filesDir.mkdirs()
            val tmp = File(appContext.filesDir, "$FILE_NAME.tmp")
            val p = Properties().apply {
                setProperty("enabled", c.enabled.toString())
                setProperty("show_fps", c.showFps.toString())
                setProperty("show_cpu", c.showCpu.toString())
                setProperty("show_cpu_temp", c.showCpuTemp.toString())
                setProperty("show_gpu", c.showGpu.toString())
                setProperty("show_gpu_temp", c.showGpuTemp.toString())
                setProperty("show_battery", c.showBattery.toString())
                setProperty("show_battery_temp", c.showBatteryTemp.toString())
                setProperty("pos_x", "%.4f".format(java.util.Locale.US, c.posX))
                setProperty("pos_y", "%.4f".format(java.util.Locale.US, c.posY))
            }
            tmp.outputStream().use { p.store(it, "DragonRage global performance overlay") }
            if (!tmp.renameTo(file)) {
                tmp.copyTo(file, overwrite = true)
                tmp.delete()
            }
        }
    }
}

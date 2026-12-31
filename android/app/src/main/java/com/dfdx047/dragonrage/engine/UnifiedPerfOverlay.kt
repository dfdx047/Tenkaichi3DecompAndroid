// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.engine

import android.annotation.SuppressLint
import android.app.Activity
import android.content.Intent
import android.content.IntentFilter
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.os.BatteryManager
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.system.Os
import android.system.OsConstants
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.style.ForegroundColorSpan
import android.text.style.StyleSpan
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.TextView
import androidx.core.content.ContextCompat
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.PerfMeterConfig
import com.dfdx047.dragonrage.data.PerfMeterPrefs
import com.dfdx047.dragonrage.data.UiPrefs
import com.dfdx047.dragonrage.ui.theme.ThemeMode
import java.io.File
import java.util.Locale
import kotlin.math.roundToInt

/**
 * Unified, fully customizable, touch-draggable, and theme-synced performance/telemetry overlay
 * shared across BT3, BT4, and BT2.
 *
 * - Matches the active Launcher theme (BT3 Orange/Gold, BT4 SSB Cyan/Violet, BT2 Scouter Green,
 *   Dark/Light/System, or Android 12+ Material You dynamic colors).
 * - Drag anywhere on screen; normalized coordinates persist globally across all 3 games.
 * - Reads real live hardware sensors (FPS + Speed, CPU %, CPU °C, GPU %, GPU °C, Battery % & °C).
 */
class UnifiedPerfOverlay(
    private val activity: Activity,
    private val game: Game,
    private val fpsProvider: () -> FpsSample?,
) {
    data class FpsSample(val fps: Double, val speedPct: Int)

    private data class Palette(
        val bgColor: Int,
        val borderColor: Int,
        val borderDragColor: Int,
        val accentColor: Int,
        val labelColor: Int,
        val textColor: Int,
        val warnColor: Int,
        val badColor: Int,
    )

    private val handler = Handler(Looper.getMainLooper())
    private val density = activity.resources.displayMetrics.density
    private val prefs = PerfMeterPrefs.get(activity)
    private val ticks = Os.sysconf(OsConstants._SC_CLK_TCK).takeIf { it > 0 } ?: 100L
    private val cores = Runtime.getRuntime().availableProcessors().coerceAtLeast(1)

    private val gpuBusyFile: File? = GPU_BUSY_FILES.map(::File).firstOrNull { canReadNumber(it) }
    private val cpuTempZone: File? = findThermalZone(CPU_THERMAL_HINTS, fallbackAny = true)
    private val gpuTempZone: File? = GPU_TEMP_FILES.map(::File).firstOrNull { canReadNumber(it) }
        ?: findThermalZone(GPU_THERMAL_HINTS, fallbackAny = false)

    private var palette = resolvePalette()
    private var config: PerfMeterConfig = prefs.current()
    private var lastCpuAtMs = 0L
    private var lastCpuTicks = 0L
    private var lastCpuPct: Int? = null
    private var dragging = false
    private var dragDownRawX = 0f
    private var dragDownRawY = 0f
    private var dragStartX = 0f
    private var dragStartY = 0f

    private val bgDrawable = GradientDrawable().apply {
        cornerRadius = 10f * density
    }

    @SuppressLint("ClickableViewAccessibility")
    private val view = TextView(activity).apply {
        typeface = Typeface.MONOSPACE
        textSize = 11f
        includeFontPadding = false
        setLineSpacing(2f * density, 1f)
        val padH = (9 * density).roundToInt()
        val padV = (6 * density).roundToInt()
        setPadding(padH, padV, padH, padV)
        elevation = 20f * density
        background = bgDrawable
        isClickable = true
        isFocusable = false
        setOnTouchListener { v, ev -> handleDrag(v, ev) }
    }

    val isShown: Boolean get() = view.parent != null

    private val tick = object : Runnable {
        override fun run() {
            if (!isShown) return
            updateText()
            handler.postDelayed(this, 500L)
        }
    }

    private val layoutListener = View.OnLayoutChangeListener { parent, _, _, _, _, _, _, _, _ ->
        if (!dragging && isShown) applyPosition(parent)
    }

    private var attachedParent: ViewGroup? = null

    /** Refreshes visibility, theme, enabled metrics, and position from global [PerfMeterPrefs]. */
    fun refresh(parent: ViewGroup) {
        config = prefs.reload()
        palette = resolvePalette()
        applyThemeVisuals(dragging = false)
        if (config.enabled) {
            show(parent)
            applyPosition(parent)
            updateText()
        } else {
            hide()
        }
    }

    fun show(parent: ViewGroup) {
        config = prefs.reload()
        palette = resolvePalette()
        applyThemeVisuals(dragging = false)
        if (!isShown) {
            attachedParent = parent
            val lp = FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT,
            )
            parent.addView(view, lp)
            parent.addOnLayoutChangeListener(layoutListener)
            view.post {
                if (isShown) applyPosition(parent)
            }
            lastCpuAtMs = 0L
            lastCpuTicks = 0L
            lastCpuPct = null
            handler.removeCallbacks(tick)
            handler.post(tick)
        }
        view.bringToFront()
    }

    fun hide() {
        handler.removeCallbacks(tick)
        attachedParent?.removeOnLayoutChangeListener(layoutListener)
        attachedParent = null
        (view.parent as? ViewGroup)?.removeView(view)
    }

    private fun applyThemeVisuals(dragging: Boolean) {
        val strokeW = ((if (dragging) 2f else 1.25f) * density).roundToInt().coerceAtLeast(1)
        bgDrawable.setColor(palette.bgColor)
        bgDrawable.setStroke(strokeW, if (dragging) palette.borderDragColor else palette.borderColor)
        view.setTextColor(palette.textColor)
        view.setShadowLayer(
            if (isLightColor(palette.bgColor)) 0f else 1.5f,
            0f,
            1f,
            Color.argb(170, 0, 0, 0),
        )
    }

    private fun applyPosition(parent: View) {
        val pw = parent.width
        val ph = parent.height
        if (pw <= 0 || ph <= 0) return
        val vw = view.width.takeIf { it > 0 } ?: run {
            view.measure(
                View.MeasureSpec.makeMeasureSpec(pw, View.MeasureSpec.AT_MOST),
                View.MeasureSpec.makeMeasureSpec(ph, View.MeasureSpec.AT_MOST),
            )
            view.measuredWidth
        }
        val vh = view.height.takeIf { it > 0 } ?: view.measuredHeight
        val margin = (6f * density)
        val maxX = (pw - vw - margin * 2f).coerceAtLeast(0f)
        val maxY = (ph - vh - margin * 2f).coerceAtLeast(0f)
        view.x = margin + config.posX.coerceIn(0f, 1f) * maxX
        view.y = margin + config.posY.coerceIn(0f, 1f) * maxY
    }

    private fun handleDrag(v: View, ev: MotionEvent): Boolean {
        val parent = v.parent as? View ?: return false
        val margin = 6f * density
        val maxX = (parent.width - v.width - margin * 2f).coerceAtLeast(0f)
        val maxY = (parent.height - v.height - margin * 2f).coerceAtLeast(0f)
        when (ev.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                dragging = true
                dragDownRawX = ev.rawX
                dragDownRawY = ev.rawY
                dragStartX = v.x
                dragStartY = v.y
                applyThemeVisuals(dragging = true)
                v.animate().scaleX(1.04f).scaleY(1.04f).setDuration(90).start()
                parent.parent?.requestDisallowInterceptTouchEvent(true)
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                if (!dragging) return false
                val nx = (dragStartX + (ev.rawX - dragDownRawX)).coerceIn(margin, margin + maxX)
                val ny = (dragStartY + (ev.rawY - dragDownRawY)).coerceIn(margin, margin + maxY)
                v.x = nx
                v.y = ny
                return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                if (!dragging) return false
                dragging = false
                applyThemeVisuals(dragging = false)
                v.animate().scaleX(1f).scaleY(1f).setDuration(110).start()
                val normX = if (maxX > 1f) ((v.x - margin) / maxX).coerceIn(0f, 1f) else 0f
                val normY = if (maxY > 1f) ((v.y - margin) / maxY).coerceIn(0f, 1f) else 0f
                config = prefs.setPosition(normX, normY)
                return true
            }
        }
        return false
    }

    private fun updateText() {
        val c = config
        val showFpsLine = c.showFps || !c.hasAnyMetric()
        val sb = SpannableStringBuilder()
        var lines = 0

        fun startLine() {
            if (lines > 0) sb.append('\n')
            lines++
        }

        fun appendStyled(text: String, color: Int, bold: Boolean = false) {
            val s = sb.length
            sb.append(text)
            sb.setSpan(ForegroundColorSpan(color), s, sb.length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            if (bold) sb.setSpan(StyleSpan(Typeface.BOLD), s, sb.length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }

        if (showFpsLine) {
            startLine()
            val sample = runCatching { fpsProvider() }.getOrNull()
            appendStyled("FPS ", palette.labelColor, bold = true)
            if (sample != null && sample.fps > 0.05) {
                val spdColor = when {
                    sample.speedPct >= 97 -> palette.accentColor
                    sample.speedPct >= 85 -> palette.warnColor
                    else -> palette.badColor
                }
                appendStyled(String.format(Locale.US, "%.0f", sample.fps), spdColor, bold = true)
                appendStyled(" · ", palette.labelColor)
                appendStyled("${sample.speedPct}%", spdColor, bold = true)
            } else {
                appendStyled("--", palette.textColor, bold = true)
            }
        }

        if (c.showCpu || c.showCpuTemp) {
            startLine()
            appendStyled("CPU ", palette.labelColor, bold = true)
            var part = 0
            if (c.showCpu) {
                val pct = sampleCpuPct()
                appendStyled(if (pct != null) "$pct%" else "--", palette.textColor, bold = true)
                part++
            }
            if (c.showCpuTemp) {
                if (part > 0) appendStyled(" · ", palette.labelColor)
                val temp = readTempC(cpuTempZone)
                val tColor = tempColor(temp, warnC = 68f, hotC = 82f)
                appendStyled(if (temp != null) String.format(Locale.US, "%.0f°C", temp) else "--", tColor, bold = true)
            }
        }

        if (c.showGpu || c.showGpuTemp) {
            startLine()
            appendStyled("GPU ", palette.labelColor, bold = true)
            var part = 0
            if (c.showGpu) {
                val pct = readGpuLoad()
                appendStyled(if (pct != null) "$pct%" else "--", palette.textColor, bold = true)
                part++
            }
            if (c.showGpuTemp) {
                if (part > 0) appendStyled(" · ", palette.labelColor)
                val temp = readTempC(gpuTempZone)
                val tColor = tempColor(temp, warnC = 68f, hotC = 82f)
                appendStyled(if (temp != null) String.format(Locale.US, "%.0f°C", temp) else "--", tColor, bold = true)
            }
        }

        if (c.showBattery || c.showBatteryTemp) {
            val bat = readBattery()
            startLine()
            appendStyled("BAT ", palette.labelColor, bold = true)
            var part = 0
            if (c.showBattery) {
                val pct = bat.first
                val bColor = when {
                    pct == null -> palette.textColor
                    pct <= 15 -> palette.badColor
                    pct <= 30 -> palette.warnColor
                    else -> palette.textColor
                }
                appendStyled(if (pct != null) "$pct%" else "--", bColor, bold = true)
                part++
            }
            if (c.showBatteryTemp) {
                if (part > 0) appendStyled(" · ", palette.labelColor)
                val temp = bat.second
                val tColor = tempColor(temp, warnC = 40f, hotC = 45f)
                appendStyled(if (temp != null) String.format(Locale.US, "%.1f°C", temp) else "--", tColor, bold = true)
            }
        }

        view.text = sb
        // Re-clamp inside bounds in case width/height grew after toggling metrics
        if (!dragging) attachedParent?.let { applyPosition(it) }
    }

    private fun tempColor(tempC: Float?, warnC: Float, hotC: Float): Int = when {
        tempC == null -> palette.textColor
        tempC >= hotC -> palette.badColor
        tempC >= warnC -> palette.warnColor
        else -> palette.textColor
    }

    private fun sampleCpuPct(): Int? {
        val nowMs = SystemClock.elapsedRealtime()
        val curTicks = readProcCpuTicks()
        if (lastCpuAtMs > 0L && nowMs > lastCpuAtMs && curTicks >= lastCpuTicks) {
            val sec = (nowMs - lastCpuAtMs) / 1000.0
            val pct = ((curTicks - lastCpuTicks).toDouble() / ticks / sec * 100.0 / cores).roundToInt().coerceIn(0, 100)
            lastCpuPct = pct
        }
        lastCpuAtMs = nowMs
        lastCpuTicks = curTicks
        return lastCpuPct
    }

    private fun readProcCpuTicks(): Long = runCatching {
        val fields = File("/proc/self/stat").readText().substringAfterLast(')').trim().split(' ')
        fields[11].toLong() + fields[12].toLong()
    }.getOrDefault(0L)

    private fun readGpuLoad(): Int? {
        val f = gpuBusyFile ?: return null
        val nums = runCatching { Regex("\\d+").findAll(f.readText()).map { it.value.toLong() }.toList() }.getOrNull() ?: return null
        return when {
            f.name == "gpubusy" && nums.size >= 2 -> if (nums[1] > 0) (nums[0] * 100 / nums[1]).toInt().coerceIn(0, 100) else 0
            nums.isNotEmpty() -> nums[0].toInt().coerceIn(0, 100)
            else -> null
        }
    }

    private fun readTempC(file: File?): Float? {
        val f = file ?: return null
        val raw = runCatching { f.readText().trim().toFloatOrNull() }.getOrNull() ?: return null
        val c = when {
            raw > 1000f -> raw / 1000f
            raw > 200f -> raw / 10f
            else -> raw
        }
        return c.takeIf { it in 5f..125f }
    }

    private fun readBattery(): Pair<Int?, Float?> = runCatching {
        val intent = activity.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED))
        val level = intent?.getIntExtra(BatteryManager.EXTRA_LEVEL, -1) ?: -1
        val scale = intent?.getIntExtra(BatteryManager.EXTRA_SCALE, -1) ?: -1
        val pct = if (level >= 0 && scale > 0) (level * 100 / scale).coerceIn(0, 100) else null
        val tempTenths = intent?.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, Int.MIN_VALUE) ?: Int.MIN_VALUE
        val tempC = if (tempTenths in 0..1000) tempTenths / 10f else null
        pct to tempC
    }.getOrDefault(null to null)

    private fun resolvePalette(): Palette {
        val (mode, dynamic) = UiPrefs.readSharedTheme(activity)
        val nightUi = (activity.resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES
        val dark = when (mode) {
            ThemeMode.SYSTEM -> nightUi
            ThemeMode.DARK -> true
            ThemeMode.LIGHT -> false
        }

        if (dynamic && Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            return runCatching {
                val accent = ContextCompat.getColor(
                    activity,
                    if (dark) android.R.color.system_accent1_200 else android.R.color.system_accent1_600,
                )
                val label = ContextCompat.getColor(
                    activity,
                    if (dark) android.R.color.system_accent2_200 else android.R.color.system_accent2_700,
                )
                val surfaceBase = ContextCompat.getColor(
                    activity,
                    if (dark) android.R.color.system_neutral1_900 else android.R.color.system_neutral1_50,
                )
                val text = ContextCompat.getColor(
                    activity,
                    if (dark) android.R.color.system_neutral1_50 else android.R.color.system_neutral1_900,
                )
                Palette(
                    bgColor = withAlpha(surfaceBase, if (dark) 210 else 224),
                    borderColor = withAlpha(accent, 170),
                    borderDragColor = withAlpha(accent, 255),
                    accentColor = accent,
                    labelColor = label,
                    textColor = text,
                    warnColor = if (dark) Color.rgb(255, 214, 90) else Color.rgb(185, 115, 0),
                    badColor = if (dark) Color.rgb(255, 110, 100) else Color.rgb(198, 40, 40),
                )
            }.getOrElse { defaultPalette(dark) }
        }
        return defaultPalette(dark)
    }

    private fun defaultPalette(dark: Boolean): Palette {
        if (dark) {
            return when (game) {
                Game.BT4 -> Palette(
                    bgColor = Color.argb(208, 9, 12, 30),
                    borderColor = Color.argb(175, 92, 214, 255),
                    borderDragColor = Color.rgb(92, 214, 255),
                    accentColor = Color.rgb(92, 214, 255),
                    labelColor = Color.rgb(211, 166, 255),
                    textColor = Color.rgb(236, 244, 255),
                    warnColor = Color.rgb(255, 214, 90),
                    badColor = Color.rgb(255, 110, 100),
                )
                Game.BT2 -> Palette(
                    bgColor = Color.argb(208, 8, 20, 14),
                    borderColor = Color.argb(175, 95, 224, 138),
                    borderDragColor = Color.rgb(95, 224, 138),
                    accentColor = Color.rgb(95, 224, 138),
                    labelColor = Color.rgb(166, 232, 107),
                    textColor = Color.rgb(234, 252, 240),
                    warnColor = Color.rgb(255, 214, 90),
                    badColor = Color.rgb(255, 110, 100),
                )
                Game.BT3 -> Palette(
                    bgColor = Color.argb(208, 13, 16, 33),
                    borderColor = Color.argb(175, 255, 140, 26),
                    borderDragColor = Color.rgb(255, 213, 79),
                    accentColor = Color.rgb(255, 180, 66),
                    labelColor = Color.rgb(255, 213, 79),
                    textColor = Color.rgb(245, 242, 236),
                    warnColor = Color.rgb(255, 214, 90),
                    badColor = Color.rgb(255, 110, 100),
                )
                Game.BTBR -> Palette(
                    bgColor = Color.argb(208, 6, 17, 22),
                    borderColor = Color.argb(175, 44, 230, 142),
                    borderDragColor = Color.rgb(255, 216, 77),
                    accentColor = Color.rgb(44, 230, 142),
                    labelColor = Color.rgb(255, 216, 77),
                    textColor = Color.rgb(236, 252, 244),
                    warnColor = Color.rgb(255, 214, 90),
                    badColor = Color.rgb(255, 110, 100),
                )
            }
        }
        return when (game) {
            Game.BT4 -> Palette(
                bgColor = Color.argb(226, 244, 250, 255),
                borderColor = Color.argb(190, 0, 101, 138),
                borderDragColor = Color.rgb(0, 101, 138),
                accentColor = Color.rgb(0, 101, 138),
                labelColor = Color.rgb(116, 56, 168),
                textColor = Color.rgb(18, 28, 44),
                warnColor = Color.rgb(185, 115, 0),
                badColor = Color.rgb(198, 40, 40),
            )
            Game.BT2 -> Palette(
                bgColor = Color.argb(226, 244, 251, 245),
                borderColor = Color.argb(190, 0, 109, 58),
                borderDragColor = Color.rgb(0, 109, 58),
                accentColor = Color.rgb(0, 109, 58),
                labelColor = Color.rgb(63, 122, 18),
                textColor = Color.rgb(16, 36, 24),
                warnColor = Color.rgb(185, 115, 0),
                badColor = Color.rgb(198, 40, 40),
            )
            Game.BT3 -> Palette(
                bgColor = Color.argb(226, 255, 248, 243),
                borderColor = Color.argb(190, 198, 92, 0),
                borderDragColor = Color.rgb(230, 110, 0),
                accentColor = Color.rgb(198, 92, 0),
                labelColor = Color.rgb(138, 72, 0),
                textColor = Color.rgb(34, 24, 16),
                warnColor = Color.rgb(185, 115, 0),
                badColor = Color.rgb(198, 40, 40),
            )
            Game.BTBR -> Palette(
                bgColor = Color.argb(226, 243, 251, 247),
                borderColor = Color.argb(190, 0, 109, 59),
                borderDragColor = Color.rgb(140, 105, 0),
                accentColor = Color.rgb(0, 109, 59),
                labelColor = Color.rgb(140, 105, 0),
                textColor = Color.rgb(14, 34, 24),
                warnColor = Color.rgb(185, 115, 0),
                badColor = Color.rgb(198, 40, 40),
            )
        }
    }

    private fun withAlpha(color: Int, alpha: Int): Int =
        Color.argb(alpha.coerceIn(0, 255), Color.red(color), Color.green(color), Color.blue(color))

    private fun isLightColor(color: Int): Boolean {
        val lum = 0.299 * Color.red(color) + 0.587 * Color.green(color) + 0.114 * Color.blue(color)
        return lum > 140.0
    }

    private fun canReadNumber(file: File): Boolean = runCatching {
        file.canRead() && Regex("\\d+").containsMatchIn(file.readText())
    }.getOrDefault(false)

    private fun findThermalZone(hints: List<String>, fallbackAny: Boolean): File? {
        val root = File("/sys/class/thermal")
        val zones = runCatching { root.listFiles { f -> f.name.startsWith("thermal_zone") }?.sortedBy { it.name } }.getOrNull()
            ?: return null
        var fallback: File? = null
        for (z in zones) {
            val typeFile = File(z, "type")
            val tempFile = File(z, "temp")
            val type = runCatching { typeFile.readText().trim().lowercase(Locale.US) }.getOrNull() ?: continue
            val temp = readTempC(tempFile) ?: continue
            if (hints.any { type.contains(it) }) return tempFile
            if (fallbackAny && fallback == null && temp in 20f..105f && !type.contains("battery") && !type.contains("skin")) {
                fallback = tempFile
            }
        }
        return fallback
    }

    companion object {
        private val GPU_BUSY_FILES = listOf(
            "/sys/class/kgsl/kgsl-3d0/gpubusy",
            "/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage",
            "/sys/kernel/gpu/gpu_busy",
            "/sys/class/misc/mali0/device/utilization",
            "/sys/devices/platform/mali.0/utilization",
            "/sys/module/ged/parameters/gpu_loading",
        )
        private val GPU_TEMP_FILES = listOf(
            "/sys/class/kgsl/kgsl-3d0/temp",
        )
        private val CPU_THERMAL_HINTS = listOf(
            "cpu", "cpuss", "mtktscpu", "tsens", "soc", "ap_ntc", "exynos", "cluster", "big", "little", "gold", "silver",
        )
        private val GPU_THERMAL_HINTS = listOf(
            "gpu", "gpuss", "mali", "mtktsgpu", "g3d", "adreno",
        )
    }
}

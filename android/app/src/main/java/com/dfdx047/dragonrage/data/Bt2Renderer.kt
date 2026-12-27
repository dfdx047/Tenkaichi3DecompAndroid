package com.dfdx047.dragonrage.data

import java.io.File

/**
 * Which renderer Budokai Tenkaichi 2 draws with, and the settings of BT3's renderer when it is that one.
 *
 * BT2's engine has two (bt2/runtime/gs/hw/hw_gs_mirror.h): BT3's renderer (a copy of Dragon Rage's own, drawing
 * with the GPU's rasteriser: fast on phones, the default) and paraLLEl-GS (the PS2's GS pixel by pixel on compute
 * shaders: exact, heavy). The choice is "renderer = bt3" in <root>/bt2/user/android; BT3's renderer reads its
 * settings from <root>/bt2/user/renderer with BT3's own names (bt2/runtime/gs/hw/bt3_host.c, Port_Setting), so the
 * BT2 tab and the in-game menu offer what BT3's settings offer. Nothing here is BT3's: its settings stay its own.
 */
class Bt2Renderer(paths: GamePaths) {
    private val android = File(paths.bt2Root, "user/android")
    private val file = File(paths.bt2Root, "user/renderer")

    data class Values(
        val bt3: Boolean = true,
        val scale4: Int = 4,          // internal resolution in quarters: 4 = 1x, 6 = 1.5x, 7 = 1.75x, 8 = 2x ...
        val filter: Int = 0,          // 0 bilinear, 1 sharp bilinear, 2 FXAA, 3 FSR 1, 4 Snapdragon GSR
        val frameSkip: Boolean = false,
        val preciseDepth: Boolean = false, // "frag_depth": off lets tiled GPUs drop hidden pixels early
        val smoothMotion: Int = 0,    // "interp": 0 off, 1 60, 2 120, 3 240
        val zeroFg: Int = 0,          // "zero_fg": 0 off, 2 = 2x, 3 = 3x, 4 = 4x (offline only; mutually exclusive with smoothMotion)
        val present: Int = 0,         // 0 automatic, 1 FIFO, 2 mailbox, 3 immediate
        val fxOff: Int = 0,           // bits: 1 outline, 2 see-through tint, 4 depth tint, 8 glare and glow, 16 distance blur, 32 movement blur
        val glow: Int = 60,           // percent
        val smooth2d: Boolean = true,
        val uiNativeRes: Boolean = true, // "ui_native_res": keep 2D HUD, menus & text at native screen resolution
        val openGl: Boolean = false,  // "gpu_api" 1: BT3's renderer's OpenGL ES back end (offered for Mali GPUs; Vulkan is the default)
        val renderThread: Boolean = true, // "render_thread" in <root>/bt2/user/android: the GIF packets on a thread of their own (Vulkan)
        val preset: Int = -1,         // "dr_gpu_preset": 0 auto, 1 ultra light, 2 balanced, 3 quality, -1 custom
    )

    fun load(): Values {
        val k = read(file)
        fun n(key: String, def: Int) = k[key]?.toIntOrNull() ?: def
        val d = Values()
        return Values(
            bt3 = read(android)["renderer"]?.let { it == "bt3" } ?: d.bt3,
            renderThread = read(android)["render_thread"]?.let { it != "0" } ?: d.renderThread,
            scale4 = n("scale4", d.scale4), filter = n("filter", d.filter), frameSkip = false,
            preciseDepth = n("frag_depth", 0) != 0, smoothMotion = n("interp", d.smoothMotion),
            zeroFg = n("zero_fg", d.zeroFg).let { if (it == 2 || it == 3 || it == 4) it else 0 },
            present = n("present", d.present),
            fxOff = n("fx_off", d.fxOff), glow = n("glow", d.glow), smooth2d = n("smooth_2d", 1) != 0,
            uiNativeRes = n("ui_native_res", 1) != 0,
            openGl = n("gpu_api", 0) == 1,
            preset = n("dr_gpu_preset", d.preset),
        )
    }

    fun save(v: Values) {
        val zfg = if (v.zeroFg == 2 || v.zeroFg == 3 || v.zeroFg == 4) v.zeroFg else 0
        val smooth = if (zfg >= 2) 0 else v.smoothMotion.coerceIn(0, 3)
        write(android, mapOf("renderer" to if (v.bt3) "bt3" else "pgs", "render_thread" to bit(v.renderThread)))
        write(file, mapOf(
            "scale4" to v.scale4.toString(), "filter" to v.filter.toString(), "frame_skip" to "0",
            "frag_depth" to bit(v.preciseDepth), "interp" to smooth.toString(), "zero_fg" to zfg.toString(), "present" to v.present.toString(),
            "fx_off" to v.fxOff.toString(), "glow" to v.glow.toString(), "smooth_2d" to bit(v.smooth2d),
            "ui_native_res" to bit(v.uiNativeRes),
            "gpu_api" to bit(v.openGl), "dr_gpu_preset" to v.preset.toString(),
        ))
    }

    /** Automatic first-run GPU tier optimization for BT2 so weak chips hit stable 30 FPS out of the box. */
    fun applyPhoneDefaults(gpu: String = "") {
        val hasRenderer = "renderer" in read(android)
        val cur = read(file)
        val hasTier = "dr_gpu_tier" in cur
        val tier = if (gpu.isNotBlank()) GpuProfiles.tierOf(gpu).let { if (it < 0) 1 else it } else 1
        if (!hasRenderer || !file.exists()) {
            val auto = presetForTier(tier, load()).copy(preset = GpuProfiles.Preset.AUTO.ordinal)
            save(auto)
            write(file, mapOf("dr_gpu_tier" to tier.toString()))
        } else {
            // Preserve existing user renderer settings on upgrade; only record tier and clear legacy frame_skip=1
            if (!hasTier) write(file, mapOf("dr_gpu_tier" to tier.toString()))
            if (cur["frame_skip"] == "1") write(file, mapOf("frame_skip" to "0"))
        }
    }

    fun presetForTier(tier: Int, base: Values = Values()): Values = presetForTierStatic(tier, base)

    private fun bit(b: Boolean) = if (b) "1" else "0"

    private fun read(f: File): Map<String, String> = runCatching {
        f.readLines().mapNotNull { line ->
            val at = line.indexOf(" = ")
            if (at < 0) null else line.substring(0, at) to line.substring(at + 3)
        }.toMap()
    }.getOrDefault(emptyMap())

    private fun write(f: File, changes: Map<String, String>) {
        val lines = runCatching { f.readLines() }.getOrDefault(emptyList()).filter { it.isNotBlank() }.toMutableList()
        val left = changes.toMutableMap()
        for (i in lines.indices) {
            val key = lines[i].substringBefore(" = ", "")
            left.remove(key)?.let { lines[i] = "$key = $it" }
        }
        left.forEach { (k, v) -> lines += "$k = $v" }
        f.parentFile?.mkdirs()
        f.writeText(lines.joinToString("\n", postfix = "\n"))
    }

    companion object {
        /** The internal resolutions offered, in quarters (BT3's steps, including 0.5x and 0.75x for weak GPUs). */
        val SCALES = listOf(2, 3, 4, 5, 6, 7, 8, 12, 16)
        fun scaleLabel(q: Int) = if (q % 4 == 0) "${q / 4}x" else "%.2fx".format(q / 4f).trimEnd('0').replace('.', ',')

        fun presetForTierStatic(tier: Int, base: Values = Values()): Values = when (if (tier < 0) 1 else tier) {
            0 -> base.copy(bt3 = true, scale4 = 4, preciseDepth = false, smoothMotion = 0, zeroFg = 0, fxOff = 8 or 16 or 32, glow = 0, filter = 0, frameSkip = false, renderThread = true)
            1 -> base.copy(bt3 = true, scale4 = 4, preciseDepth = false, smoothMotion = 0, zeroFg = 0, fxOff = 16 or 32, glow = 30, filter = 0, frameSkip = false, renderThread = true)
            2 -> base.copy(bt3 = true, scale4 = 6, preciseDepth = false, smoothMotion = 0, zeroFg = 0, fxOff = 0, glow = 60, filter = 0, frameSkip = false, renderThread = true)
            else -> base.copy(bt3 = true, scale4 = 8, preciseDepth = true, smoothMotion = 1, zeroFg = 0, fxOff = 0, glow = 60, filter = 0, frameSkip = false, renderThread = true)
        }

        fun presetValues(preset: GpuProfiles.Preset, gpu: String, base: Values = Values()): Values {
            val tier = GpuProfiles.tierOf(gpu).let { if (it < 0) 1 else it }
            val out = when (preset) {
                GpuProfiles.Preset.AUTO -> presetForTierStatic(tier, base)
                GpuProfiles.Preset.ULTRA_LITE -> base.copy(
                    bt3 = true, scale4 = 3, preciseDepth = false, smoothMotion = 0, zeroFg = 0,
                    fxOff = 1 or 2 or 4 or 8 or 16 or 32, glow = 0, filter = 0, frameSkip = false, renderThread = true,
                )
                GpuProfiles.Preset.BALANCED -> base.copy(
                    bt3 = true, scale4 = 6, preciseDepth = false, smoothMotion = 0, zeroFg = 0,
                    fxOff = 16, glow = 45, filter = 0, frameSkip = false, renderThread = true,
                )
                GpuProfiles.Preset.QUALITY -> base.copy(
                    bt3 = true, scale4 = 8, preciseDepth = true, smoothMotion = 1, zeroFg = 0,
                    fxOff = 0, glow = 60, filter = 0, frameSkip = false, renderThread = true,
                )
                GpuProfiles.Preset.LOW_END_60 -> base.copy(
                    bt3 = true, scale4 = 4, preciseDepth = false, smoothMotion = 1, zeroFg = 0,
                    fxOff = 32, glow = 30, filter = 0, frameSkip = false, renderThread = true,
                )
            }
            return out.copy(preset = preset.ordinal)
        }

        fun settingsForPreset(preset: GpuProfiles.Preset, gpu: String, base: Bt2Settings.Values): Bt2Settings.Values {
            val tier = GpuProfiles.tierOf(gpu).let { if (it < 0) 1 else it }
            return when (preset) {
                GpuProfiles.Preset.AUTO -> when (tier) {
                    0 -> base.copy(superSampling = 1, outputScale = 50, blendDemote = true, noMipmaps = true, unsyncedReadbacks = true, screenEffects = false, fog = false, sixtyFps = false, hdOutline = false, lightDepthOfField = true)
                    1 -> base.copy(superSampling = 1, outputScale = 75, blendDemote = true, noMipmaps = false, unsyncedReadbacks = true, screenEffects = true, fog = true, sixtyFps = false, hdOutline = true, lightDepthOfField = true)
                    2 -> base.copy(superSampling = 1, outputScale = 100, blendDemote = false, noMipmaps = false, unsyncedReadbacks = true, screenEffects = true, fog = true, sixtyFps = false, hdOutline = true, lightDepthOfField = true)
                    else -> base.copy(superSampling = 2, outputScale = 100, blendDemote = false, noMipmaps = false, unsyncedReadbacks = true, screenEffects = true, fog = true, sixtyFps = false, hdOutline = true, lightDepthOfField = false)
                }
                GpuProfiles.Preset.ULTRA_LITE -> base.copy(
                    superSampling = 1, outputScale = 50, blendDemote = true, noMipmaps = true,
                    unsyncedReadbacks = true, screenEffects = false, fog = false, sixtyFps = false,
                    hdOutline = false, lightDepthOfField = true,
                )
                GpuProfiles.Preset.BALANCED -> base.copy(
                    superSampling = 1, outputScale = 75, blendDemote = true, noMipmaps = false,
                    unsyncedReadbacks = true, screenEffects = true, fog = true, sixtyFps = false,
                    hdOutline = true, lightDepthOfField = true,
                )
                GpuProfiles.Preset.QUALITY -> base.copy(
                    superSampling = 2, outputScale = 100, blendDemote = false, noMipmaps = false,
                    unsyncedReadbacks = true, screenEffects = true, fog = true, sixtyFps = false,
                    hdOutline = true, lightDepthOfField = false,
                )
                GpuProfiles.Preset.LOW_END_60 -> base.copy(
                    superSampling = 1, outputScale = 75, blendDemote = true, noMipmaps = false,
                    unsyncedReadbacks = true, screenEffects = true, fog = false, sixtyFps = false,
                    hdOutline = true, lightDepthOfField = true,
                )
            }
        }

        fun matchesPreset(preset: GpuProfiles.Preset, gpu: String, rv: Values): Boolean {
            if (!rv.bt3) return false
            val target = presetValues(preset, gpu, rv)
            return rv.scale4 == target.scale4 &&
                rv.preciseDepth == target.preciseDepth &&
                rv.smoothMotion == target.smoothMotion &&
                rv.zeroFg == target.zeroFg &&
                rv.fxOff == target.fxOff &&
                rv.glow == target.glow &&
                rv.filter == target.filter
        }

        /** Active BT2 preset ordinal (0..3) or -1 if customized. Honors saved [Values.preset] on ties. */
        fun activePreset(gpu: String, rv: Values, ignoreSaved: Boolean = false): Int {
            if (!rv.bt3) return -1
            if (!ignoreSaved && rv.preset in GpuProfiles.Preset.entries.indices && matchesPreset(GpuProfiles.Preset.entries[rv.preset], gpu, rv)) {
                return rv.preset
            }
            return GpuProfiles.Preset.entries.firstOrNull { matchesPreset(it, gpu, rv) }?.ordinal ?: -1
        }
    }
}

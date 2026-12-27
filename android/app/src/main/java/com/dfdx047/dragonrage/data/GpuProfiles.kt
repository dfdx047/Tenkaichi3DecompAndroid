package com.dfdx047.dragonrage.data

/**
 * What the game can ask of a GPU. The launcher reads the GPU's name (Renderer.gpuName: GL_RENDERER, e.g. "Mali-G68 MC4",
 * "Adreno (TM) 619", "Samsung Xclipse 530") and finds its tier here; on the first start with a known GPU it offers that
 * tier's settings, made to keep fights at a steady 30 pictures a second (the game's own rate). Nothing is changed
 * without the player's yes, and everything stays changeable in Settings.
 *
 * The tiers come from the GPUs' known performance and from the logs players sent: Mali-G52 MC2 at about 65 % speed at
 * 2x, Mali-G68 MC4 (Exynos 1380) 25-30 % at 2x, Xclipse 530 40-60 % at 2x, Mali-G720 MC7, Adreno 825 and 830 at
 * 100 % at 2x and more. Measured on devices (docs/device-lab-2026-10.md): Mali-G57 MC4 (RG Cube) 100 % at 1.5x on
 * Vulkan, worst frame 25 ms; Adreno 650 (Retroid Pocket 5) 100 % at 2x with precise depth (worst 16 ms) and 56-63
 * pictures a second with smooth motion (worst 30 ms of the 33 a game frame has).
 */
object GpuProfiles {
    /** 0 very weak, 1 weak, 2 mid-range, 3 strong, 4 flagship. */
    data class Profile(
        val gpu: String,
        val tier: Int,
        val scale4: Int,        // internal resolution in quarters (4 = 1x)
        val interp: Int,        // smooth motion: 0 off, 1 = 60
        val zeroFg: Int = 0,    // ZeroFG v1.3 GPU optical-flow frame gen: 0 off, 2 = 2x (60 fps)
        val fragDepth: Int,     // precise depth
        val frameSkip: Int,     // skip pictures instead of slowing down
        val fxOffAdd: Int,      // PS2 effects switched off (bits: 16 distance blur, 32 movement blur)
        val filter: Int,        // screen filter: 0 bilinear
        val lite: Boolean = false, // Lite mode (render thread, glow and glare at 0 and left out): weakChip
        val fastPostFx: Boolean = false, // Passada 2: half-res glow/blur work buffers (auto-ON for Adreno 600-619, Adreno 650 & Mali-G57)
        val drs: Boolean = false,        // Passada 2: optional Dynamic Resolution Scaling (0.75x..1.0x)
    )

    /** [family]: a regular expression over the lower-case name; [from]..[to]: its three-digit model number (0..0: any). */
    private data class Rule(val family: String, val from: Int, val to: Int, val tier: Int)

    private fun mali(model: String, tier: Int) = Rule("mali-$model(?!\\d)", 0, 0, tier)

    // Checked in order (the first that matches).
    private val rules = listOf(
        // Qualcomm Adreno
        Rule("adreno.*x1", 0, 0, 4),
        Rule("adreno", 300, 499, 0), Rule("adreno", 500, 512, 0), Rule("adreno", 513, 539, 1), Rule("adreno", 540, 599, 2),
        Rule("adreno", 600, 612, 0), Rule("adreno", 613, 629, 1), Rule("adreno", 630, 649, 2),
        Rule("adreno", 650, 699, 3), Rule("adreno", 700, 719, 1), Rule("adreno", 720, 729, 2),
        Rule("adreno", 730, 739, 3), Rule("adreno", 740, 999, 4),
        // Arm Mali (Midgard, Bifrost, Valhall, 5th gen) and Immortalis
        // (Mali-G310, G510 and G620, and the Mali G1 line, had no rule: those phones got no profile and started at the
        // engine's 2x with everything on. Placed by their family, as the rest: G310 with the G57, G510 with the G68,
        // G620 with the G615; G1-Pro, -Premium and -Ultra one step each above. Not measured on a device.)
        Rule("mali-g1-ultra", 0, 0, 4), Rule("mali-g1-premium", 0, 0, 3), Rule("mali-g1-pro", 0, 0, 2),
        mali("g310", 0), mali("g510", 1), mali("g620", 2),
        Rule("mali-t\\d", 0, 0, 0), mali("g31", 0), mali("g51", 0), mali("g52", 0), mali("g57", 0), mali("g71", 1), mali("g72", 1),
        mali("g68", 1), mali("g76", 2), mali("g77", 2), mali("g78", 2), mali("g610", 2), mali("g615", 2), mali("g710", 3),
        mali("g715", 3), mali("g720", 3), mali("g725", 3), mali("g925", 4), Rule("immortalis", 0, 0, 4),
        // Samsung Xclipse (AMD RDNA)
        Rule("xclipse", 500, 599, 1), Rule("xclipse", 900, 929, 3), Rule("xclipse", 930, 999, 4),
        // Imagination PowerVR (GE8320, GM9446, BXM-8-256, DXT-48-1536 ...)
        Rule("\\bg[em]?\\d{4}", 0, 0, 0), Rule("bxe", 0, 0, 0), Rule("bxm", 0, 0, 1), Rule("dxt", 0, 0, 2),
        // Huawei
        Rule("maleoon", 0, 0, 2),
    )

    /** Models measured on a device that hold a higher resolution than their tier's (its other settings kept):
     *  the lower-case name to the resolution in quarters. */
    private val measured = listOf(
        "mali-g57 mc4" to 6, // RG Cube: Vulkan 1.5x 100 %, worst frame 25 ms (2x: 87 %); OpenGL 2x 100 % but worst 30 ms
    )

    /** A Mali model with few cores (MC1, MC2) is one tier lower than its family; one with many is one higher. */
    private fun maliCores(name: String): Int = Regex("""MC(\d+)|MP(\d+)""", RegexOption.IGNORE_CASE).find(name)
        ?.groupValues?.drop(1)?.firstOrNull { it.isNotEmpty() }?.toIntOrNull() ?: 0

    /** The tier of a GPU by its name; -1 when it is not known. */
    fun tierOf(gpu: String): Int {
        val n = gpu.lowercase().replace("(tm)", "").replace(Regex("\\s+"), " ").trim()
        // Extract the model number AFTER the GPU family token (so "Turnip 24.3.0 Adreno 740" picks 740, not 24).
        val familyNum = Regex("""(?:adreno|xclipse|maleoon)[^0-9]*(\d{3,4})\b""").find(n)?.groupValues?.get(1)?.toIntOrNull()
        val number = familyNum
            ?: Regex("""\b(\d{3,4})\b""").find(n)?.groupValues?.get(1)?.toIntOrNull()
            ?: Regex("""(\d{3})""").find(n)?.groupValues?.get(1)?.toIntOrNull() ?: 0
        for (r in rules) {
            if (!Regex(r.family).containsMatchIn(n)) continue
            if (r.from == 0 && r.to == 0 || number in r.from..r.to) {
                var t = r.tier
                if (n.contains("mali")) {
                    val cores = maliCores(gpu)
                    if (cores in 1..2 && t > 0) t--
                    if (cores >= 10 && t < 4) t++
                }
                return t
            }
        }
        return -1
    }

    /** The weakest GPUs measured (Mali-G52, a Mali-G57 with one or two cores, docs/lite-notes.md: a G52 MC1 at about
     *  50 % at 1x) and the others of their tier but a Mali-G57 with more cores (the RG Cube's MC4 holds 1.5x):
     *  Lite mode is offered to them, and Budokai Tenkaichi 4 warns that it will run slow. */
    fun weakChip(gpu: String): Boolean {
        if (tierOf(gpu) != 0) return false
        val n = gpu.lowercase()
        return !(Regex("mali-g57(?!\\d)").containsMatchIn(n) && maliCores(gpu) !in 1..2)
    }

    /** Low/mid mobile GPUs (Adreno 600-619 / SD665, Mali-G57, Mali-G52, Mali-G68, Mali Tier 3) that benefit strongly from Fast Post-FX. */
    fun wantsFastPostFx(gpu: String): Boolean {
        val t = tierOf(gpu)
        if (t in 0..1) return true
        val n = gpu.lowercase()
        if (n.contains("mali") && t <= 3) return true
        return n.contains("mali-g57") || Regex("adreno.*6(0\\d|1\\d)").containsMatchIn(n)
    }

    /** Auto-recommended Complete Remaster preset for the detected GPU:
     *  2 = Remaster Ultra (Adreno 650+ / Tier 3-4), 1 = Remaster Leve (Mali-G57 MC4 / Tier 1-2), 0 = Classic PS2 (weak chips). */
    fun recommendedRemasterPreset(gpu: String): Int {
        val t = tierOf(gpu)
        if (t >= 3) return 2
        if (t >= 1) return 1
        val n = gpu.lowercase()
        if (n.contains("mali-g57") && maliCores(gpu) !in 1..2) return 1
        return 0
    }

    enum class Preset { AUTO, ULTRA_LITE, BALANCED, QUALITY, LOW_END_60 }

    /** Exact settings bundle applied by a graphics preset (shared by launcher and in-game side menu). */
    data class PresetSpec(
        val scale4: Int,
        val interp: Int,
        val zeroFg: Int,
        val fragDepth: Int,
        val fxOff: Int,
        val glow: Int,
        val glare: Int,
        val filter: Int,
        val lite: Int,
        val tagLite: Int,
        val fastPostFx: Int = 0,
        val drs: Int = 0,
        val spuFast: Int = 0,
        val frameSkip: Int = 0,
    )

    /** Settings keys that belong to a graphics preset; editing any of them re-evaluates the active preset. */
    val PRESET_KEYS = setOf(
        EngineSettings.SCALE4, EngineSettings.SCALE, EngineSettings.INTERP, EngineSettings.ZERO_FG,
        EngineSettings.FRAG_DEPTH, EngineSettings.FX_OFF, EngineSettings.GLOW, EngineSettings.GLARE,
        EngineSettings.FILTER, EngineSettings.LITE, EngineSettings.FAST_POSTFX, EngineSettings.DRS,
    )

    fun specFor(preset: Preset, gpu: String): PresetSpec = when (preset) {
        Preset.AUTO -> {
            val p = profile(gpu) ?: Profile(gpu, 1, scale4 = 4, interp = 0, zeroFg = 0, fragDepth = 0, frameSkip = 0, fxOffAdd = 16 or 32, filter = 0, fastPostFx = true)
            val glowVal = if (p.lite) 0 else if (p.tier <= 1) 30 else EngineSettings.GLOW_DEFAULT
            val autoZfg = if (Renderer.gpuApi(Renderer.AUTO, gpu) == 1) 0 else p.zeroFg
            PresetSpec(
                scale4 = p.scale4,
                interp = p.interp,
                zeroFg = autoZfg,
                fragDepth = p.fragDepth,
                fxOff = p.fxOffAdd,
                glow = glowVal,
                glare = glowVal,
                filter = p.filter,
                lite = if (p.lite) 1 else 0,
                tagLite = if (p.lite || p.tier <= 1) 1 else 0,
                fastPostFx = if (p.fastPostFx) 1 else 0,
                drs = if (p.drs) 1 else 0,
                spuFast = if (p.tier <= 1) 1 else 0,
                frameSkip = p.frameSkip,
            )
        }
        Preset.ULTRA_LITE -> PresetSpec(
            scale4 = 3, interp = 0, zeroFg = 0, fragDepth = 0,
            fxOff = 1 or 2 or 4 or 8 or 16 or 32, glow = 0, glare = 0, filter = 0, lite = 1, tagLite = 1,
            fastPostFx = 1, drs = 0, spuFast = 1, frameSkip = 1,
        )
        Preset.BALANCED -> PresetSpec(
            scale4 = 6, interp = 0, zeroFg = 0, fragDepth = 0,
            fxOff = 32, glow = 50, glare = 50, filter = 0, lite = 0, tagLite = 0,
            fastPostFx = if (wantsFastPostFx(gpu)) 1 else 0, drs = 0,
        )
        Preset.QUALITY -> PresetSpec(
            // Passada 2 + ZeroFG v1.3: 3x (or 2x on Tier <=2) at 60 FPS via ZeroFG optical flow on Vulkan + Early-Z + Fast Post-FX.
            scale4 = if (tierOf(gpu) >= 3) 12 else 8,
            interp = if (Renderer.gpuApi(Renderer.AUTO, gpu) == 1) 1 else 0,
            zeroFg = if (Renderer.gpuApi(Renderer.AUTO, gpu) == 1) 0 else 2,
            fragDepth = 0,
            fxOff = 0, glow = 60, glare = 60, filter = 0, lite = 0, tagLite = 0,
            fastPostFx = 1, drs = 0,
        )
        Preset.LOW_END_60 -> PresetSpec(
            scale4 = 4, interp = 1, zeroFg = 0, fragDepth = 0,
            fxOff = 32, glow = 30, glare = 30, filter = 0, lite = 0, tagLite = 1,
            fastPostFx = 1, drs = 1, spuFast = 1,
        )
    }

    /** Equilibrado and Ultra Leve leave Smooth motion ("60") as the player set it: they wrote 30, and players who chose
     *  60 and then a lighter preset were back at 30 without knowing why (1.1.0). */
    fun keepsInterp(preset: Preset): Boolean = preset == Preset.BALANCED || preset == Preset.ULTRA_LITE

    fun matchesPreset(preset: Preset, gpu: String, map: Map<String, Int>): Boolean {
        val spec = specFor(preset, gpu)
        val curScale4 = map[EngineSettings.SCALE4]?.takeIf { it > 0 }
            ?: ((map[EngineSettings.SCALE] ?: EngineSettings.SCALE_DEFAULT) * 4)
        val curInterp = map[EngineSettings.INTERP] ?: 0
        val curZeroFg = map[EngineSettings.ZERO_FG] ?: 0
        val curFragDepth = map[EngineSettings.FRAG_DEPTH] ?: 0
        val curFxOff = map[EngineSettings.FX_OFF] ?: 0
        val curGlow = map[EngineSettings.GLOW] ?: EngineSettings.GLOW_DEFAULT
        val curGlare = map[EngineSettings.GLARE] ?: curGlow
        val curFilter = map[EngineSettings.FILTER] ?: 0
        val curLite = if ((map[EngineSettings.LITE] ?: 0) != 0) 1 else 0
        val curFastPost = if ((map[EngineSettings.FAST_POSTFX] ?: 0) != 0) 1 else 0
        val curDrs = if ((map[EngineSettings.DRS] ?: 0) != 0) 1 else 0
        return curScale4 == spec.scale4 &&
            (keepsInterp(preset) || curInterp == spec.interp) &&
            curZeroFg == spec.zeroFg &&
            curFragDepth == spec.fragDepth &&
            curFxOff == spec.fxOff &&
            curGlow == spec.glow &&
            curGlare == spec.glare &&
            curFilter == spec.filter &&
            curLite == spec.lite &&
            curFastPost == spec.fastPostFx &&
            curDrs == spec.drs
    }

    /** Returns the active preset ordinal (0..3), or -1 if customized. Honors saved [EngineSettings.GPU_PRESET] when tied (e.g. Auto == Quality on Tier 3/4). */
    fun activePreset(gpu: String, map: Map<String, Int>, ignoreSaved: Boolean = false): Int {
        if (!ignoreSaved) {
            val saved = map[EngineSettings.GPU_PRESET] ?: -1
            if (saved in Preset.entries.indices && matchesPreset(Preset.entries[saved], gpu, map)) {
                return saved
            }
        }
        return Preset.entries.firstOrNull { matchesPreset(it, gpu, map) }?.ordinal ?: -1
    }

    fun profile(gpu: String): Profile? {
        val t = tierOf(gpu)
        return when (t) {
            0 -> Profile(gpu, 0, scale4 = 4, interp = 0, zeroFg = 0, fragDepth = 0, frameSkip = 0, fxOffAdd = 1 or 2 or 4 or 8 or 16 or 32, filter = 0)
            1 -> Profile(gpu, 1, scale4 = 4, interp = 0, zeroFg = 0, fragDepth = 0, frameSkip = 0, fxOffAdd = 16 or 32, filter = 0)
            2 -> Profile(gpu, 2, scale4 = 6, interp = 0, zeroFg = 0, fragDepth = 0, frameSkip = 0, fxOffAdd = 0, filter = 0)
            // Tier 3 (Adreno 650 / RP5) & Tier 4: ZeroFG v1.3 2x (60 FPS) + Early-Z + Passada 2 Fast Post-FX
            // (zero Adreno 650 GPU hangs on high-pass BTBR arenas, huge headroom for 3x 60 / 4x 30!).
            3 -> Profile(gpu, 3, scale4 = 8, interp = 0, zeroFg = 2, fragDepth = 0, frameSkip = 0, fxOffAdd = 0, filter = 0, fastPostFx = true)
            4 -> Profile(gpu, 4, scale4 = 12, interp = 0, zeroFg = 2, fragDepth = 0, frameSkip = 0, fxOffAdd = 0, filter = 0, fastPostFx = true)
            else -> null
        }?.let { p ->
            val n = gpu.lowercase().replace(Regex("\\s+"), " ")
            val fast = p.fastPostFx || wantsFastPostFx(gpu)
            val weak = weakChip(gpu)
            val measuredScale = measured.firstOrNull { n.contains(it.first) }?.second
            val base = if (measuredScale != null) {
                // Mali-G57 MC4 (RG Cube): keeps 1.5x + anime outlines intact (only disables heavy distance/motion blur).
                p.copy(scale4 = measuredScale, tier = maxOf(p.tier, 1), fxOffAdd = 16 or 32)
            } else {
                p
            }
            val safeZfg = if (Renderer.gpuApi(Renderer.AUTO, gpu) == 1) 0 else base.zeroFg
            base.copy(zeroFg = safeZfg, lite = weak, fastPostFx = fast, drs = false, frameSkip = if (weak) 1 else base.frameSkip)
        }
    }

    /** Writes the profile's settings; the tier is kept so automatic first-run profiling runs once. */
    fun apply(p: Profile, s: EngineSettings) {
        val batch = linkedMapOf(
            EngineSettings.SCALE4 to p.scale4,
            EngineSettings.SCALE to (p.scale4 + 2) / 4,
            EngineSettings.INTERP to p.interp,
            EngineSettings.ZERO_FG to p.zeroFg,
            EngineSettings.FRAG_DEPTH to p.fragDepth,
            EngineSettings.FRAME_SKIP to p.frameSkip,
            EngineSettings.FX_OFF to p.fxOffAdd,
            EngineSettings.FILTER to p.filter,
            EngineSettings.FAST_POSTFX to if (p.fastPostFx) 1 else 0,
            EngineSettings.DRS to if (p.drs) 1 else 0,
            EngineSettings.UI_NATIVE_RES to 1,
            EngineSettings.DYNAMIC_START to 0,
            EngineSettings.SPU_FAST to if (p.tier <= 1) 1 else 0,
            EngineSettings.LITE to if (p.lite) 1 else 0,
            EngineSettings.GLOW to if (p.lite) 0 else if (p.tier <= 1) 30 else EngineSettings.GLOW_DEFAULT,
            EngineSettings.GLARE to if (p.lite) 0 else if (p.tier <= 1) 30 else EngineSettings.GLOW_DEFAULT,
            EngineSettings.TAG_LITE to if (p.lite || p.tier <= 1) 1 else 0,
            EngineSettings.GPU_TIER to p.tier,
            EngineSettings.GPU_PRESET to Preset.AUTO.ordinal,
        )
        s.setAll(batch)
    }

    /** One-tap preset for non-technical players (both launcher and in-game side menu). */
    fun applyPreset(preset: Preset, gpu: String, s: EngineSettings) {
        if (preset == Preset.AUTO) {
            val p = profile(gpu) ?: Profile(gpu, 1, scale4 = 4, interp = 0, zeroFg = 0, fragDepth = 0, frameSkip = 0, fxOffAdd = 16 or 32, filter = 0, fastPostFx = true)
            apply(p, s)
            return
        }
        val spec = specFor(preset, gpu)
        val batch = linkedMapOf(
            EngineSettings.SCALE4 to spec.scale4,
            EngineSettings.SCALE to (spec.scale4 + 2) / 4,
            EngineSettings.ZERO_FG to spec.zeroFg,
            EngineSettings.FRAG_DEPTH to spec.fragDepth,
            EngineSettings.FX_OFF to spec.fxOff,
            EngineSettings.GLOW to spec.glow,
            EngineSettings.GLARE to spec.glare,
            EngineSettings.FILTER to spec.filter,
            EngineSettings.LITE to spec.lite,
            EngineSettings.TAG_LITE to spec.tagLite,
            EngineSettings.FAST_POSTFX to spec.fastPostFx,
            EngineSettings.DRS to spec.drs,
            EngineSettings.UI_NATIVE_RES to 1,
            EngineSettings.DYNAMIC_START to 0,
            EngineSettings.SPU_FAST to spec.spuFast,
            EngineSettings.FRAME_SKIP to spec.frameSkip,
            EngineSettings.GPU_PRESET to preset.ordinal,
        )
        if (!keepsInterp(preset)) batch[EngineSettings.INTERP] = spec.interp
        s.setAll(batch)
    }
}

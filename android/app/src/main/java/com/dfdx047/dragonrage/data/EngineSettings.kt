package com.dfdx047.dragonrage.data

import java.io.File

/**
 * The engine's settings file (port/src/plat_settings.c): `name=number` lines, names up to 23 characters, at most
 * 200 of them. The app edits the same file the engine reads at start, and keeps every line it does not know (the
 * controller bindings the engine writes, for example).
 */
class EngineSettings(private val file: File) {
    private val values = linkedMapOf<String, Int>()
    private val textValues = linkedMapOf<String, String>()
    private val otherLines = mutableListOf<String>()

    init {
        load()
    }

    @Synchronized
    fun load() {
        values.clear()
        textValues.clear()
        otherLines.clear()
        if (!file.exists()) return
        file.forEachLine { line ->
            val eq = line.indexOf('=')
            if (eq <= 0) {
                if (line.isNotBlank()) otherLines.add(line)
                return@forEachLine
            }
            val name = line.substring(0, eq).trim()
            val raw = line.substring(eq + 1).trim()
            val v = raw.toIntOrNull()
            if (v != null && name.isNotEmpty() && name.length < 24) {
                values[name] = v
            } else if (raw.length >= 2 && raw.startsWith("\"") && raw.endsWith("\"") && name.isNotEmpty() && name.length < 24) {
                // Keep all text settings (net_name, menu_lang, game_language, bt4_profile_id, bt4_profile_key, etc.) intact.
                textValues[name] = raw
            } else if (line.isNotBlank()) {
                otherLines.add(line)
            }
        }
    }

    @Synchronized
    fun get(name: String, default: Int): Int = values[name] ?: default

    @Synchronized
    fun snapshot(): Map<String, Int> = LinkedHashMap(values)

    @Synchronized
    fun set(name: String, value: Int) {
        require(name.length < 24) { "setting name too long: $name" }
        if (values[name] == value) return
        values[name] = value
        write()
    }

    @Synchronized
    fun getText(name: String, default: String = ""): String =
        textValues[name]?.removeSurrounding("\"") ?: default

    @Synchronized
    fun setText(name: String, value: String) {
        require(name.length < 24) { "setting name too long: $name" }
        val quoted = "\"${value.replace("\"", "")}\""
        if (textValues[name] == quoted) return
        textValues[name] = quoted
        write()
    }

    @Synchronized
    fun setAll(entries: Map<String, Int>) {
        var changed = false
        for ((name, value) in entries) {
            require(name.length < 24) { "setting name too long: $name" }
            if (values[name] != value) {
                values[name] = value
                changed = true
            }
        }
        if (changed) write()
    }

    private fun write() {
        file.parentFile?.mkdirs()
        val tmp = File(file.parentFile, file.name + ".tmp")
        val content = buildString {
            for ((k, v) in values) append(k).append('=').append(v).append('\n')
            for ((k, raw) in textValues) append(k).append('=').append(raw).append('\n')
            for (line in otherLines) append(line).append('\n')
        }
        java.io.FileOutputStream(tmp).use { fos ->
            fos.write(content.toByteArray(Charsets.UTF_8))
            fos.flush()
            runCatching { fos.fd.sync() }
        }
        if (!tmp.renameTo(file)) {
            file.writeText(content)
            tmp.delete()
        }
    }

    companion object Keys {
        // The engine's own (defaults as in port/src/gs/gs_draw.c)
        const val SCALE = "scale"                 // internal resolution 1..8, default 2 (whole; kept for older engines)
        const val SCALE4 = "scale4"               // the same in quarters: 4 = 1x, 6 = 1.5x .. 32 = 8x (wins over "scale")
        const val ASPECT = "aspect_milli"         // 1333, 1600, 1778, 2389, 3556
        const val FX_OFF = "fx_off"               // bits: 1 outline, 2 see-through tint, 4 depth tint, 8 glow, 16 blur
        const val GLOW = "glow"                   // 0..200 %, default 60
        const val MUSIC = "music"                 // 0..200 %
        const val EFFECTS = "effects"             // 0..200 %, sound effects and voices
        const val METER = "meter"                 // frame-rate meter
        const val TEXTURE_PACK = "texture_pack"   // texture packs on / off, default on
        const val FILTER = "filter"               // screen filter: 0 bilinear, 1 sharp bilinear, 2 FXAA, 3 FSR 1, 4 Snapdragon GSR

        // Dragon Rage's own, read by the Android glue of the engine at start
        const val UNLOCK_ALL = "dr_unlock_all"    // 1: run Save_UnlockAll once on the next start, then 0
        const val FPS60 = "dr_fps60"              // reserved for the 60 fps mode
        const val TAG_FLAT = "tag_flat"           // cheat: no toon layer on any fighter in Tag Team (more speed, flatter look)
        const val SELECT_CLASSIC = "select_classic" // the character select: 0 the new one (default), 1 classic PS2, 2 BT3 Rebuild
        const val HUD_STYLE = "hud_style"         // battle health bar style: 0 Original PS2, 1 Sparking! ZERO (default), 2 BT3 Rebuild
        const val STAGE_SELECT_CLASSIC = "stage_select_classic" // the BT3 stage select: 0 the new one (default), 1 the game's original
        const val SELECT_ASKED = "dr_select_asked" // 1: the character select's look was chosen (SelectStyleDialog), not asked again
        const val TAG_LITE = "tag_lite"           // the Tag Team's light graphics (only in that mode; also in the in-game menu)
        const val ADPF = "adpf"                   // the system's performance hints (Android 13+): 1 on (default), 0 off
        const val SUSTAINED = "dr_sustained"      // Android's sustained performance mode for the game's window: 1 on
        const val INTERP = "interp"               // smooth motion: 0 off, 1 60, 2 120, 3 240 pictures a second (the engine's)
        const val ZERO_FG = "zero_fg"             // ZeroFG 2.0 Vulkan frame generation (offline only): 0 off, 2 = 2x, 3 = 3x, 4 = 4x
        const val ZERO_FG_PROFILE = "zero_fg_profile" // ZeroFG profile: 0 Performance, 1 Balanced (default), 2 Quality
        const val CAMERA_STYLE = "camera_style"   // Battle camera: 0 Original PS2, 1 Sparking! ZERO (wider)
        const val PRESENT = "present"             // present mode: 0 automatic, 1 vsync (FIFO), 2 mailbox, 3 immediate
        const val GPU_API = "gpu_api"             // the engine's renderer: 0 Vulkan, 1 OpenGL ES 3.2 (written from RENDERER)
        const val RENDERER = "dr_renderer"        // the player's choice: 0 automatic (OpenGL ES for Mali), 1 Vulkan, 2 OpenGL ES
        const val CLASH_SQUARE = "clash_square"   // clashes (beams, rushes): each press of Square counts as a direction; on by default
        const val START_DAMAGED = "start_damaged" // start battles with battle-damaged costume from frame 0 (BT3/BT4/BTBR, online-safe)
        const val ONLINE_LOBBY_MUTE = "online_lobby_mute" // mute the instrumental online lobby/waiting music
        const val LANG = "dr_lang"                // the in-game menu's language: 0 English, 1 Portuguese, 2 Spanish (written at start)
        const val ORIENTATION = "dr_orient"       // the game's screen: 0 landscape, 1 portrait, 2 as the device is held
        const val FRAG_DEPTH = "frag_depth"       // precise depth (the fragment shader writes depth): 1 on, 0 off (faster)
        const val FAST_POSTFX = "fast_postfx"     // GPU Passada 2: 0.5x half-res glow/blur work buffers & fast bilinear (no 16-tap block filter)
        const val DRS = "drs"                     // GPU Passada 2: optional Dynamic Resolution Scaling (0.75x..1.0x)
        const val UI_NATIVE_RES = "ui_native_res" // Phase 1: keep 2D HUD, menus & text at native screen resolution independent of 3D scale
        const val SECOND_CONTROLLER = "second_controller" // Phase 2: Touch P1 + single physical gamepad as P2
        const val DYNAMIC_START = "dynamic_start" // GT3 Revisited: remembered stable DRS scale4 for instant smooth start
        const val SPU_FAST = "spu_fast"           // GT3 Revisited: low-end SPU2 nearest-sample interpolation (saves audio-thread CPU)
        const val ASTC = "astc"                   // texture packs kept as ASTC copies (textures_astc) where the GPU reads ASTC
        const val FRAME_SKIP = "frame_skip"       // skip pictures instead of slowing down
        const val LITE = "dr_lite"                // Lite mode for weak GPUs: 1 on (render thread, glow chains at 0 left out, render areas on Mali)
        const val GLARE = "glare"                 // the sky's glare: 0..200 %, the glow's until set
        const val TAG_LITE_ASKED = "dr_tag_lite_asked" // 1: the light graphics offer (weak GPUs) was answered, not asked again
        const val GPU_TIER = "dr_gpu_tier"        // the GPU's tier the launcher's optimisations were made for (GpuProfiles)
        const val GPU_PRESET = "dr_gpu_preset"    // active graphics preset: 0 auto, 1 ultra light, 2 balanced, 3 quality, -1 custom
        const val TOUCH = "dr_touch"              // on-screen controls: 0 off, 1 automatic, 2 always
        const val TOUCH_OPACITY = "dr_touch_alpha" // 10..100 %
        // Deterministic physical controller hotkeys (-1 = unbound, GamepadMap code)
        const val HK_MENU = "pad_overlay"         // open/close side menu (besides START+SELECT & Back)
        const val HK_FPS = "hk_fps"               // toggle FPS meter live
        const val HK_FAST = "hk_fast"             // toggle 150% / the speed before it (offline only; GameActivity)
        const val HK_TOUCH = "hk_touch"           // toggle on-screen touch pad visibility
        const val HK_QUIT = "hk_quit"             // double-press to exit to launcher

        // DragonRage Complete Remaster (Fases 1..5, BT3 / BT4 / BTBR, 100% visual & online-safe)
        const val REMASTER_PRESET = "remaster_preset"     // 0=Classic PS2, 1=Remaster Leve, 2=Remaster Ultra
        const val REMASTER_STYLE = "remaster_style"       // 0=Original PS2, 1=Kakarot, 2=Sparking! ZERO, 3=Manga
        const val REMASTER_TEX_HD = "remaster_tex_hd"     // 0=Off, 1=2x Anime, 2=4x Ultra (Texture Packs always win)
        const val REMASTER_ANISO = "remaster_aniso"       // 0=Off, 8=8x, 16=16x
        const val REMASTER_SHADOWS = "remaster_shadows"   // 0/1: Soft contact shadows + selective depth SSAO
        const val REMASTER_NIGHT = "remaster_night"       // 0/1: Dedicated Night Map Remaster + moonlight + emissive
        const val REMASTER_WATER = "remaster_water"       // 0/1: Living Water ripples, reflection, specular, shore foam
        const val REMASTER_WIND = "remaster_wind"         // 0/1: Organic intermittent gusting wind & arena particles
        const val REMASTER_VFX = "remaster_vfx"           // 0/1: Evolved auras, SSJ2/3 arcs, floating pebbles, beam halo
        const val REMASTER_DESTRUCT = "remaster_destruct" // 0/1: 3-tier varied explosions, debris, dust & crater scorch
        const val REMASTER_BLOOM = "remaster_bloom"       // 0/1: Surgical emissive-only HDR bloom
        const val REMASTER_CAS = "remaster_cas"           // 0/1: Contrast-adaptive sharpening / Mali-hardened SGSR
        const val REMASTER_MAXPOWER_STORM = "remaster_maxpower_storm" // 1=ON (default), 0=OFF: Max Power sky storm
        const val STORM = "storm"                         // synced native port storm key
        const val REMASTER_SKYBOX = "remaster_skybox"     // 0/1: Real Skybox Remaster (debanding, haze, clouds, sun/moon/stars)

        const val GLOW_DEFAULT = 60
        const val SCALE_DEFAULT = 2
        /** The internal resolutions offered, in quarters (0.5x and 0.75x help fillrate-bound entry GPUs). */
        val SCALE_STEPS = listOf(2, 3, 4, 5, 6, 7, 8, 10, 12, 16, 20, 24, 32)
        const val ASPECT_DEFAULT = 0              // 0 = the screen's own shape (the engine measures it)
    }
}

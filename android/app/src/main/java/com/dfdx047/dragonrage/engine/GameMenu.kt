package com.dfdx047.dragonrage.engine

import android.app.Activity
import android.view.ViewGroup
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.VolumeUp
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Build
import androidx.compose.material.icons.rounded.Check
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.Dashboard
import androidx.compose.material.icons.rounded.Extension
import androidx.compose.material.icons.rounded.LockOpen
import androidx.compose.material.icons.rounded.Public
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material.icons.rounded.Speed
import androidx.compose.material.icons.rounded.SportsEsports
import androidx.compose.material.icons.rounded.Star
import androidx.compose.material.icons.rounded.Tune
import androidx.compose.material.icons.rounded.Tv
import androidx.compose.material3.Button
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Slider
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.roundToInt
import com.dfdx047.dragonrage.data.EngineSettings
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.GpuProfiles
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.screens.CompactGamepadDialog
import kotlinx.coroutines.delay

/**
 * Compact minimalist in-game overlay drawer for BT3 and BT4.
 * Exposes all launcher & live engine options with short legends; options that only take effect
 * after restarting are clearly marked with [RestartBadge] in EN / PT / ES.
 */
class GameMenu(
    private val activity: Activity,
    private val game: Game,
    private val settings: () -> EngineSettings,
    private val actions: Actions,
) {
    interface Actions {
        fun resumed()
        fun quit()
        fun editTouchLayout()
        fun touchOptions()
        fun padButtons()
    }

    private var view: ComposeView? = null
    private val owner = OverlayLifecycleOwner()

    val isShown: Boolean get() = view != null

    fun show(parent: ViewGroup): Boolean {
        if (view != null) return true
        if (!MenuBridge.open(true)) return false
        view = attachOverlayComposeView(activity, parent, owner, game) {
            GameOverlayScreen(
                activity = activity,
                game = game,
                settings = settings,
                onResume = { close(resume = true) },
                actions = actions,
                closeMenu = { close(resume = false) },
            )
        }
        return true
    }

    fun close(resume: Boolean = true) {
        val v = view ?: return
        view = null
        (v.parent as? ViewGroup)?.removeView(v)
        MenuBridge.open(false)
        if (resume) actions.resumed() else (activity as? GameActivity)?.onOverlayClosed()
    }
}

private enum class GameTab { VIDEO, PERFORMANCE, CONTROLS, EXTRAS, EFFECTS, AUDIO, INTERFACE, ONLINE }

private class MenuValues(private val file: () -> EngineSettings) {
    val map = mutableStateMapOf<String, Int>()
    var texts by mutableStateOf(mapOf<String, String>())
    var ready by mutableStateOf(false)

    fun get(k: String, d: Int): Int = map[k] ?: d

    fun set(k: String, v: Int, fromPreset: Boolean = false) {
        map[k] = v
        MenuBridge.set(k, v)
        if (!fromPreset && k in GpuProfiles.PRESET_KEYS) {
            val matched = GpuProfiles.activePreset(texts["gpu"].orEmpty(), map, ignoreSaved = true)
            map[EngineSettings.GPU_PRESET] = matched
            MenuBridge.set(EngineSettings.GPU_PRESET, matched)
        }
    }

    suspend fun load() {
        runCatching { map.putAll(file().snapshot()) }
        val start = MenuBridge.gen()
        var waited = 0
        while (MenuBridge.gen() == start && waited < 1500) {
            delay(30)
            waited += 30
        }
        if (MenuBridge.gen() != start) {
            for (k in KEYS) {
                val v = MenuBridge.get(k, Int.MIN_VALUE)
                if (v != Int.MIN_VALUE) map[k] = v
            }
            texts = TEXT_KEYS.associateWith { MenuBridge.text(it) }
        }
        ready = true
    }

    companion object {
        val KEYS = listOf(
            "scale4", "aspect_milli", "filter", "smooth_2d", "texture_pack", "texture_count", "gpu_api", "running_gl",
            "frag_depth", "interp", "zero_fg", "zero_fg_profile", "camera_style", "present", "meter", "fx_off", "tag_lite", "glow", "glare",
            "music", "effects", "voices", "stage_sounds", "music_follows_speed", "hud_layout", "menus_43", "side_bars",
            "menu_font_id", "battle_font_id", "text_font_id", "clash_square", "clash_square_x", "chat", "game_speed",
            "skip_logos", "skip_intro", "skip_copyright", "dr_lite", "astc", "adpf", "dr_sustained", "frame_skip",
            "fast_postfx", "drs", "spu_fast",
            "remaster_preset", "remaster_style", "remaster_tex_hd", "remaster_aniso", "remaster_shadows",
            "remaster_night", "remaster_water", "remaster_wind", "remaster_skybox", "remaster_vfx",
            "remaster_destruct", "remaster_bloom", "remaster_cas", "remaster_maxpower_storm", "storm",
            "select_classic", "stage_select_classic", "hud_style", "dr_orient", "dr_gpu_preset", "unlock_done", "online", "in_battle", "fps", "net_spectators",
            "lobby_match", "lobby_owner", "spectating", "spec_view",
        )
        val TEXT_KEYS = listOf("gpu", "device", "fonts_menu", "fonts_battle", "fonts_text", "lobby_code", "lobby_server", "spec_names", "mods_list")
    }
}

@Composable
private fun GameOverlayScreen(
    activity: Activity,
    game: Game,
    settings: () -> EngineSettings,
    onResume: () -> Unit,
    actions: GameMenu.Actions,
    closeMenu: () -> Unit,
) {
    val context = LocalContext.current
    val l = remember { OverlayLang(context.resources.configuration.locales[0].language) }
    val v = remember { MenuValues(settings) }
    LaunchedEffect(Unit) { v.load() }

    val bt4 = game == Game.BT4
    val tabs = remember(l) {
        listOf(
            DrawerTab(GameTab.VIDEO, l.t("Video", "Vídeo", "Video"), Icons.Rounded.Tv),
            DrawerTab(GameTab.PERFORMANCE, l.t("Perf", "Desempenho", "Rendim."), Icons.Rounded.Speed),
            DrawerTab(GameTab.CONTROLS, l.t("Controls", "Controles", "Controles"), Icons.Rounded.SportsEsports),
            DrawerTab(GameTab.EXTRAS, l.t("Extras", "Extras", "Extras"), Icons.Rounded.Star),
            DrawerTab(GameTab.EFFECTS, l.t("FX", "Efeitos", "Efectos"), Icons.Rounded.AutoAwesome),
            DrawerTab(GameTab.AUDIO, l.t("Audio", "Áudio", "Audio"), Icons.AutoMirrored.Rounded.VolumeUp),
            DrawerTab(GameTab.INTERFACE, l.t("UI", "Interface", "Interfaz"), Icons.Rounded.Dashboard),
            DrawerTab(GameTab.ONLINE, l.t("Online", "Online", "Online"), Icons.Rounded.Public),
        )
    }
    var tab by remember { mutableStateOf(GameTab.VIDEO) }
    var askQuit by remember { mutableStateOf(false) }
    var showPadMapper by remember { mutableStateOf(false) }
    var showLuaMods by remember { mutableStateOf(false) }

    val gl = v.get("running_gl", 0) != 0
    val scale4 = v.get("scale4", 8)
    val gpu = v.texts["gpu"].orEmpty()
    val footer = buildString {
        append(if (gl) "OpenGL ES" else "Vulkan")
        append(" · ")
        append(if (scale4 % 4 == 0) "${scale4 / 4}x" else "${scale4 / 4.0}x")
        if (gpu.isNotEmpty()) append(" · ").append(gpu)
    }

    val showNetBanner = v.get("lobby_match", 0) != 0 || v.get("spectating", 0) != 0

    OverlaySideDrawer(
        game = game,
        lang = l,
        tabs = tabs,
        selectedTab = tab,
        onSelectTab = { tab = it },
        onResume = onResume,
        onRequestQuit = { askQuit = true },
        onBack = {
            when {
                showLuaMods -> showLuaMods = false
                showPadMapper -> showPadMapper = false
                askQuit -> askQuit = false
                else -> onResume()
            }
        },
        topBanner = if (showNetBanner) ({ CompactNetBar(l, v, onDone = onResume) }) else null,
        footerText = footer,
    ) {
        when (tab) {
            GameTab.VIDEO -> VideoTab(activity, l, v, gpu)
            GameTab.PERFORMANCE -> PerformanceTab(activity, l, v, bt4)
            GameTab.EFFECTS -> EffectsTab(l, v, bt4)
            GameTab.AUDIO -> AudioTab(l, v)
            GameTab.CONTROLS -> ControlsTab(l, v, actions, closeMenu) { showPadMapper = true }
            GameTab.INTERFACE -> InterfaceTab(l, v, onOpenLuaMods = { showLuaMods = true })
            GameTab.ONLINE -> OnlineTab(l, v, game, onOpenOnline = {
                MenuBridge.action(MenuBridge.ACTION_OPEN_ONLINE)
                onResume()
            })
            GameTab.EXTRAS -> ExtrasTab(l, v)
        }
    }

    if (showLuaMods) {
        CompactLuaModsDialog(
            l = l,
            onDismiss = { showLuaMods = false },
        )
    }

    if (showPadMapper) {
        CompactGamepadDialog(
            bt2 = false,
            get = { k, d -> v.get(k, d) },
            set = { k, value ->
                v.set(k, value)
                runCatching { settings().set(k, value) }
            },
            onDismiss = { showPadMapper = false },
        )
    }

    if (askQuit) {
        OverlayQuitDialog(l, onDismiss = { askQuit = false }, onConfirm = { askQuit = false; actions.quit() })
    }
}

@Composable
private fun CompactNetBar(l: OverlayLang, v: MenuValues, onDone: () -> Unit) {
    val lobby = v.get("lobby_match", 0) != 0
    val owner = v.get("lobby_owner", 0) != 0
    val watching = v.get("spectating", 0) != 0
    val names = v.texts["spec_names"].orEmpty().split('|')
    val code = v.texts["lobby_code"].orEmpty()
    fun act(a: Int) { MenuBridge.action(a); onDone() }
    val scheme = MaterialTheme.colorScheme

    Surface(
        shape = RoundedCornerShape(12.dp),
        color = scheme.primary.copy(alpha = 0.14f),
        border = BorderStroke(1.dp, scheme.primary.copy(alpha = 0.45f)),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Column(Modifier.padding(horizontal = 10.dp, vertical = 7.dp), verticalArrangement = Arrangement.spacedBy(5.dp)) {
            val title = if (watching) {
                val view = when (v.get("spec_view", 0)) {
                    0 -> names.getOrNull(0)?.ifEmpty { "P1" } ?: "P1"
                    1 -> names.getOrNull(1)?.ifEmpty { "P2" } ?: "P2"
                    else -> l.t("Split", "Dividida", "Dividida")
                }
                "${l.t("Watching", "Assistindo", "Viendo")} · $view"
            } else {
                "Lobby" + if (code.isNotEmpty()) " · $code" else ""
            }
            Text(title, fontSize = 11.5.sp, fontWeight = FontWeight.Bold, color = scheme.primary)
            Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                if (watching) {
                    SmallPillButton(l.t("Camera", "Câmera", "Cámara")) {
                        MenuBridge.action(MenuBridge.ACTION_SPEC_VIEW)
                        v.map["spec_view"] = (v.get("spec_view", 0) + 1) % 3
                    }
                }
                if (lobby && owner) {
                    SmallPillButton(l.t("Back to lobby", "Voltar ao lobby", "Volver al lobby")) { act(MenuBridge.ACTION_LOBBY_BACK) }
                }
                if (lobby) {
                    SmallPillButton(if (owner) l.t("Close lobby", "Fechar lobby", "Cerrar lobby") else l.t("Leave", "Sair", "Salir")) {
                        act(MenuBridge.ACTION_LOBBY_LEAVE)
                    }
                } else if (watching) {
                    SmallPillButton(l.t("Stop", "Parar", "Dejar")) { act(MenuBridge.ACTION_SPEC_STOP) }
                }
            }
        }
    }
}

@Composable
private fun SmallPillButton(label: String, selected: Boolean = false, onClick: () -> Unit) {
    val scheme = MaterialTheme.colorScheme
    Surface(
        onClick = onClick,
        shape = RoundedCornerShape(7.dp),
        color = if (selected) scheme.primary else scheme.surfaceContainerHigh,
        border = BorderStroke(1.dp, if (selected) scheme.primary else scheme.outlineVariant.copy(alpha = 0.4f)),
        modifier = Modifier.gamepadFocusRing(RoundedCornerShape(7.dp), playSfx = false),
    ) {
        Row(
            modifier = Modifier.padding(horizontal = 8.dp, vertical = 4.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(4.dp),
        ) {
            if (selected) {
                Icon(Icons.Rounded.Check, null, Modifier.size(12.dp), tint = scheme.onPrimary)
            }
            Text(
                label,
                fontSize = 11.sp,
                fontWeight = if (selected) FontWeight.Bold else FontWeight.SemiBold,
                color = if (selected) scheme.onPrimary else scheme.onSurface,
            )
        }
    }
}

@Composable
private fun VideoTab(activity: Activity, l: OverlayLang, v: MenuValues, gpu: String) {
    val gl = v.get("running_gl", 0) != 0
    val scales = listOf(2, 3, 4, 5, 6, 7, 8, 10, 12, 16, 20, 24)
    val s = v.get("scale4", 8)
    val nearestScale = scales.minByOrNull { kotlin.math.abs(it - s) } ?: 8
    val activePreset = GpuProfiles.activePreset(gpu, v.map)

    CompactGroup(l.t("Quick Profile", "Perfil Rápido", "Perfil Rápido")) {
        CompactNote(l.t("Applies balanced graphics for your GPU immediately.", "Aplica os gráficos ideais para sua GPU na hora.", "Aplica gráficos ideales para tu GPU al instante."))
        Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            fun applyPreset(preset: GpuProfiles.Preset) {
                val spec = GpuProfiles.specFor(preset, gpu)
                v.set("scale4", spec.scale4, fromPreset = true)
                v.set("frag_depth", spec.fragDepth, fromPreset = true)
                v.set("fx_off", spec.fxOff, fromPreset = true)
                v.set("glow", spec.glow, fromPreset = true)
                v.set("glare", spec.glare, fromPreset = true)
                if (!GpuProfiles.keepsInterp(preset)) v.set("interp", spec.interp, fromPreset = true)
                v.set("zero_fg", spec.zeroFg, fromPreset = true)
                v.set("filter", spec.filter, fromPreset = true)
                v.set("dr_lite", spec.lite, fromPreset = true)
                v.set("tag_lite", spec.tagLite, fromPreset = true)
                v.set("fast_postfx", spec.fastPostFx, fromPreset = true)
                v.set("drs", spec.drs, fromPreset = true)
                v.set("spu_fast", spec.spuFast, fromPreset = true)
                v.set(EngineSettings.GPU_PRESET, preset.ordinal, fromPreset = true)
                (activity as? GameActivity)?.let { it.applyPreferredRefreshRate(it.pictureRate(v.get("interp", 0), spec.zeroFg), spec.zeroFg >= 2) }
            }
            SmallPillButton(l.t("Auto", "Auto", "Auto"), selected = activePreset == GpuProfiles.Preset.AUTO.ordinal) {
                applyPreset(GpuProfiles.Preset.AUTO)
            }
            SmallPillButton(l.t("60 FPS Low-End", "60 FPS Low-End", "60 FPS Gama Baja"), selected = activePreset == GpuProfiles.Preset.LOW_END_60.ordinal) {
                applyPreset(GpuProfiles.Preset.LOW_END_60)
            }
            SmallPillButton(l.t("Ultra Light", "Ultra Leve", "Ultra Ligero"), selected = activePreset == GpuProfiles.Preset.ULTRA_LITE.ordinal) {
                applyPreset(GpuProfiles.Preset.ULTRA_LITE)
            }
            SmallPillButton(l.t("Balanced", "Equilibrado", "Equilibrado"), selected = activePreset == GpuProfiles.Preset.BALANCED.ordinal) {
                applyPreset(GpuProfiles.Preset.BALANCED)
            }
            SmallPillButton(l.t("Quality", "Qualidade", "Calidad"), selected = activePreset == GpuProfiles.Preset.QUALITY.ordinal) {
                applyPreset(GpuProfiles.Preset.QUALITY)
            }
        }
    }

    CompactGroup(l.t("Complete Remaster", "Modo Remaster Completo", "Modo Remaster Completo")) {
        val remPreset = v.get(EngineSettings.REMASTER_PRESET, 0).coerceIn(0, 3)
        fun remEff(key: String, leveDef: Int, ultraDef: Int): Int = when (remPreset) {
            0 -> 0
            1 -> v.get(key, leveDef)
            2 -> v.get(key, ultraDef)
            else -> v.get(key, 0)
        }
        fun applyRemPreset(p: Int) {
            v.set(EngineSettings.REMASTER_PRESET, p)
            if (p == 0) {
                v.set(EngineSettings.REMASTER_STYLE, 0)
                v.set(EngineSettings.REMASTER_TEX_HD, 0)
                v.set(EngineSettings.REMASTER_ANISO, 0)
                v.set(EngineSettings.REMASTER_SHADOWS, 0)
                v.set(EngineSettings.REMASTER_NIGHT, 0)
                v.set(EngineSettings.REMASTER_WATER, 0)
                v.set(EngineSettings.REMASTER_WIND, 0)
                v.set(EngineSettings.REMASTER_SKYBOX, 0)
                v.set(EngineSettings.REMASTER_VFX, 0)
                v.set(EngineSettings.REMASTER_DESTRUCT, 0)
                v.set(EngineSettings.REMASTER_BLOOM, 0)
                v.set(EngineSettings.REMASTER_CAS, 0)
            } else if (p == 1 || p == 2) {
                v.set(EngineSettings.REMASTER_STYLE, if (p >= 2) 2 else 1)
                v.set(EngineSettings.REMASTER_TEX_HD, if (p >= 2) 2 else 1)
                v.set(EngineSettings.REMASTER_ANISO, if (p >= 2) 16 else 8)
                v.set(EngineSettings.REMASTER_SHADOWS, 1)
                v.set(EngineSettings.REMASTER_NIGHT, 1)
                v.set(EngineSettings.REMASTER_WATER, 1)
                v.set(EngineSettings.REMASTER_WIND, 1)
                v.set(EngineSettings.REMASTER_SKYBOX, 1)
                v.set(EngineSettings.REMASTER_VFX, 1)
                v.set(EngineSettings.REMASTER_DESTRUCT, 1)
                v.set(EngineSettings.REMASTER_BLOOM, 1)
                v.set(EngineSettings.REMASTER_CAS, 1)
            }
        }
        fun setManualRem(changedKey: String, newVal: Int) {
            val cur = linkedMapOf(
                EngineSettings.REMASTER_STYLE to remEff(EngineSettings.REMASTER_STYLE, 1, 2),
                EngineSettings.REMASTER_TEX_HD to remEff(EngineSettings.REMASTER_TEX_HD, 1, 2),
                EngineSettings.REMASTER_ANISO to remEff(EngineSettings.REMASTER_ANISO, 8, 16),
                EngineSettings.REMASTER_SHADOWS to remEff(EngineSettings.REMASTER_SHADOWS, 1, 1),
                EngineSettings.REMASTER_NIGHT to remEff(EngineSettings.REMASTER_NIGHT, 1, 1),
                EngineSettings.REMASTER_WATER to remEff(EngineSettings.REMASTER_WATER, 1, 1),
                EngineSettings.REMASTER_WIND to remEff(EngineSettings.REMASTER_WIND, 1, 1),
                EngineSettings.REMASTER_SKYBOX to remEff(EngineSettings.REMASTER_SKYBOX, 1, 1),
                EngineSettings.REMASTER_VFX to remEff(EngineSettings.REMASTER_VFX, 1, 1),
                EngineSettings.REMASTER_DESTRUCT to remEff(EngineSettings.REMASTER_DESTRUCT, 1, 1),
                EngineSettings.REMASTER_BLOOM to remEff(EngineSettings.REMASTER_BLOOM, 1, 1),
                EngineSettings.REMASTER_CAS to remEff(EngineSettings.REMASTER_CAS, 1, 1),
            )
            cur[changedKey] = newVal
            val allOff = cur.values.all { it == 0 }
            val isLeve = cur[EngineSettings.REMASTER_STYLE] == 1 && cur[EngineSettings.REMASTER_TEX_HD] == 1 &&
                cur[EngineSettings.REMASTER_ANISO] == 8 && cur[EngineSettings.REMASTER_SHADOWS] == 1 &&
                cur[EngineSettings.REMASTER_NIGHT] == 1 && cur[EngineSettings.REMASTER_WATER] == 1 &&
                cur[EngineSettings.REMASTER_WIND] == 1 && cur[EngineSettings.REMASTER_SKYBOX] == 1 &&
                cur[EngineSettings.REMASTER_VFX] == 1 && cur[EngineSettings.REMASTER_DESTRUCT] == 1 &&
                cur[EngineSettings.REMASTER_BLOOM] == 1 && cur[EngineSettings.REMASTER_CAS] == 1
            val isUltra = cur[EngineSettings.REMASTER_STYLE] == 2 && cur[EngineSettings.REMASTER_TEX_HD] == 2 &&
                cur[EngineSettings.REMASTER_ANISO] == 16 && cur[EngineSettings.REMASTER_SHADOWS] == 1 &&
                cur[EngineSettings.REMASTER_NIGHT] == 1 && cur[EngineSettings.REMASTER_WATER] == 1 &&
                cur[EngineSettings.REMASTER_WIND] == 1 && cur[EngineSettings.REMASTER_SKYBOX] == 1 &&
                cur[EngineSettings.REMASTER_VFX] == 1 && cur[EngineSettings.REMASTER_DESTRUCT] == 1 &&
                cur[EngineSettings.REMASTER_BLOOM] == 1 && cur[EngineSettings.REMASTER_CAS] == 1
            val nextPreset = when {
                allOff -> 0
                isLeve -> 1
                isUltra -> 2
                else -> 3
            }
            cur.forEach { (k, value) -> v.set(k, value) }
            v.set(EngineSettings.REMASTER_PRESET, nextPreset)
        }

        CompactChoice(
            title = l.t("Remaster Preset", "Preset do Remaster", "Perfil Remaster"),
            subtitle = l.t("100% visual & online-safe (0 desync). Fine-tune every option manually below.", "100% visual e seguro no Online (0 desync). Ajuste tudo manualmente abaixo.", "100% visual y seguro Online (0 desync). Ajusta cada opción manualmente abajo."),
            options = listOf(
                l.t("Classic PS2", "Clássico PS2", "Clásico PS2") to 0,
                l.t("Light", "Leve", "Ligero") to 1,
                "Ultra" to 2,
                l.t("Custom", "Personalizado", "Personalizado") to 3,
            ),
            selected = remPreset,
        ) { applyRemPreset(it) }

        CompactDivider()
        CompactChoice(
            title = l.t("Art Style", "Estilo de Arte", "Estilo de Arte"),
            options = listOf(
                l.t("Original", "Original", "Original") to 0,
                "Kakarot" to 1,
                "Sparking! ZERO" to 2,
                l.t("Manga", "Mangá", "Manga") to 3,
            ),
            selected = remEff(EngineSettings.REMASTER_STYLE, 1, 2).coerceIn(0, 3),
        ) { setManualRem(EngineSettings.REMASTER_STYLE, it) }

        CompactDivider()
        CompactChoice(
            title = l.t("Auto Anime HD Textures", "Texturas HD Automáticas", "Texturas HD Automáticas"),
            subtitle = l.t("Texture Packs always keep 100% priority.", "Texture Packs sempre têm 100% de prioridade.", "Packs de Texturas mantienen 100% prioridad."),
            options = listOf(
                l.t("Off", "Off", "Off") to 0,
                l.t("2x Anime", "2x Anime", "2x Anime") to 1,
                l.t("4x Ultra", "4x Ultra", "4x Ultra") to 2,
            ),
            selected = remEff(EngineSettings.REMASTER_TEX_HD, 1, 2).coerceIn(0, 2),
        ) { setManualRem(EngineSettings.REMASTER_TEX_HD, it) }

        CompactDivider()
        CompactChoice(
            title = l.t("Anisotropic Filtering", "Filtragem Anisotrópica", "Filtrado Anisotrópico"),
            options = listOf(l.t("Off", "Off", "Off") to 0, "8x" to 8, "16x" to 16),
            selected = remEff(EngineSettings.REMASTER_ANISO, 8, 16),
        ) { setManualRem(EngineSettings.REMASTER_ANISO, it) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Remastered Skybox", "Skybox Remasterizado", "Skybox Remasterizado"),
            subtitle = l.t(
                "Sky debanding, atmospheric horizon haze, drifting clouds, sun & starfield.",
                "Debanding no céu, névoa de horizonte, nuvens suaves, sol e estrelas.",
                "Suavizado del cielo, niebla de horizonte, nubes suaves, sol y estrellas.",
            ),
            checked = remEff(EngineSettings.REMASTER_SKYBOX, 1, 1) != 0,
        ) { setManualRem(EngineSettings.REMASTER_SKYBOX, if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Wind Breeze Effect", "Efeito de Vento (Brisa)", "Efecto de Brisa (Viento)"),
            subtitle = l.t(
                "Ground-skimming 3D white anime wind ribbons in open arenas.",
                "Brisa branca 3D rasteira no chão em arenas abertas.",
                "Brisa blanca 3D rasante en arenas abiertas.",
            ),
            checked = remEff(EngineSettings.REMASTER_WIND, 1, 1) != 0,
        ) { setManualRem(EngineSettings.REMASTER_WIND, if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Living Water", "Água Viva (Ondas e Reflexos)", "Agua Viva (Olas y Reflejos)"),
            checked = remEff(EngineSettings.REMASTER_WATER, 1, 1) != 0,
        ) { setManualRem(EngineSettings.REMASTER_WATER, if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Contact Shadows & SSAO", "Sombras de Contato e SSAO", "Sombras de Contacto y SSAO"),
            checked = remEff(EngineSettings.REMASTER_SHADOWS, 1, 1) != 0,
        ) { setManualRem(EngineSettings.REMASTER_SHADOWS, if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Night Map Remaster", "Remaster de Mapas Noturnos", "Remaster de Mapas Nocturnos"),
            checked = remEff(EngineSettings.REMASTER_NIGHT, 1, 1) != 0,
        ) { setManualRem(EngineSettings.REMASTER_NIGHT, if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Evolved Auras & VFX", "Auras e VFX Evoluídos", "Auras y VFX Evolucionados"),
            checked = remEff(EngineSettings.REMASTER_VFX, 1, 1) != 0,
        ) { setManualRem(EngineSettings.REMASTER_VFX, if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Explosions & Debris", "Explosões, Detritos e Crateras", "Explosiones y Escombros"),
            checked = remEff(EngineSettings.REMASTER_DESTRUCT, 1, 1) != 0,
        ) { setManualRem(EngineSettings.REMASTER_DESTRUCT, if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Surgical HDR Bloom", "Bloom HDR Emissivo", "Bloom HDR Emisivo"),
            checked = remEff(EngineSettings.REMASTER_BLOOM, 1, 1) != 0,
        ) { setManualRem(EngineSettings.REMASTER_BLOOM, if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("CAS / SGSR Sharpening", "Nitidez Final (CAS / SGSR)", "Nitidez Final (CAS / SGSR)"),
            checked = remEff(EngineSettings.REMASTER_CAS, 1, 1) != 0,
        ) { setManualRem(EngineSettings.REMASTER_CAS, if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Max Power Storm Effect", "Tempestade no Ki Máximo (Max Power)", "Efecto de Tormenta (Ki Máximo)"),
            subtitle = l.t(
                "Dark sky, lightning & thunder in Max Power (visual only).",
                "Escurecimento do céu, raios e trovões no Max Power (apenas visual).",
                "Cielo oscuro, rayos y truenos en Ki Máximo (solo visual).",
            ),
            checked = v.get(EngineSettings.REMASTER_MAXPOWER_STORM, v.get(EngineSettings.STORM, 1)) != 0,
        ) { enabled ->
            val on = if (enabled) 1 else 0
            v.set(EngineSettings.REMASTER_MAXPOWER_STORM, on)
            v.set(EngineSettings.STORM, on)
        }
    }

    CompactGroup(l.t("Picture", "Imagem", "Imagen")) {
        CompactChoice(
            title = l.t("Resolution", "Resolução", "Resolución"),
            options = scales.map { q -> (if (q % 4 == 0) "${q / 4}x" else "${q / 4.0}x") to q },
            selected = nearestScale,
            subtitle = "${128 * s} × ${112 * s} · ${l.t("1x is lightest for weak GPUs.", "1x é o mais leve em GPUs fracas.", "1x es más ligero en GPUs débiles.")}",
        ) { v.set("scale4", it) }

        CompactDivider()
        val aspects = listOf(l.t("Screen", "Tela", "Pantalla") to 0, "1:1" to 1000, "16:10" to 1600, "16:9" to 1778, "20:9" to 2222, "21:9" to 2389, "32:9" to 3556)
        val curAspect = v.get("aspect_milli", 0)
        val bestAspect = aspects.minByOrNull { kotlin.math.abs(it.second - curAspect) }?.second ?: 0
        CompactChoice(
            title = l.t("Aspect ratio", "Proporção", "Proporción"),
            options = aspects,
            selected = bestAspect,
            subtitle = l.t("Screen fills the display without stretching fighters.", "Tela preenche o aparelho sem esticar os personagens.", "Pantalla llena el visor sin estirar luchadores."),
        ) { v.set("aspect_milli", it) }

        if (!gl) {
            CompactDivider()
            CompactChoice(
                title = l.t("Screen filter", "Filtro de tela", "Filtro de pantalla"),
                options = listOf(l.t("Bilinear", "Bilinear", "Bilineal") to 0, l.t("Sharp", "Nítido", "Nítido") to 1, "FXAA" to 2, "FSR 1" to 3, "GSR" to 4),
                selected = v.get("filter", 0).coerceIn(0, 4),
                subtitle = l.t("Post-upscaling filter. Bilinear has zero GPU overhead.", "Filtro final. Bilinear tem custo zero na GPU.", "Filtro final. Bilineal tiene coste cero en GPU."),
            ) { v.set("filter", it) }
        }

        CompactDivider()
        CompactChoice(
            title = l.t("2D filtering", "Filtro 2D", "Filtro 2D"),
            options = listOf(l.t("Sharp", "Nítido", "Nítido") to 0, l.t("Smooth", "Suave", "Suave") to 1),
            selected = if (v.get("smooth_2d", 1) != 0) 1 else 0,
            subtitle = l.t("Menus, portraits and HUD textures.", "Menus, retratos e texturas da HUD.", "Menús, retratos y texturas del HUD."),
        ) { v.set("smooth_2d", it) }

        val texCount = v.get("texture_count", 0)
        if (texCount > 0) {
            CompactDivider()
            CompactSwitch(
                title = l.t("HD textures ($texCount)", "Texturas HD ($texCount)", "Texturas HD ($texCount)"),
                subtitle = l.t("Custom PCSX2 texture packs.", "Pacotes de texturas HD instalados.", "Paquetes de texturas HD instalados."),
                checked = v.get("texture_pack", 1) != 0,
            ) { v.set("texture_pack", if (it) 1 else 0) }
        }
    }

    CompactGroup(l.t("Renderer & Display", "Renderizador e Tela", "Render y Pantalla")) {
        CompactChoice(
            title = l.t("Graphics API", "API gráfica", "API gráfica"),
            subtitle = l.t("Vulkan is fastest on most chips; OpenGL ES is fallback.", "Vulkan é melhor na maioria; OpenGL ES é alternativa.", "Vulkan es más rápido; OpenGL ES es alternativa."),
            options = listOf("Vulkan" to 0, "OpenGL ES" to 1),
            selected = if (v.get("gpu_api", 0) == 1) 1 else 0,
            restartLabel = l.restartLabel,
        ) { v.set("gpu_api", it) }

        CompactDivider()
        CompactSwitch(
            title = l.t("ASTC texture cache", "Texturas ASTC", "Texturas ASTC"),
            subtitle = l.t("Cuts RAM usage of HD packs on mobile GPUs.", "Reduz uso de RAM de texturas HD.", "Reduce uso de RAM de texturas HD."),
            checked = v.get("astc", 0) != 0,
            restartLabel = l.restartLabel,
        ) { v.set("astc", if (it) 1 else 0) }

        CompactDivider()
        CompactChoice(
            title = l.t("Orientation", "Orientação da tela", "Orientación"),
            subtitle = l.t("Landscape, portrait or follow sensor.", "Deitado, em pé ou girar automático.", "Horizontal, vertical o sensor."),
            options = listOf(l.t("Land", "Deitado", "Horiz.") to 0, l.t("Port", "Em pé", "Vert.") to 1, l.t("Auto", "Auto", "Auto") to 2),
            selected = v.get("dr_orient", 0).coerceIn(0, 2),
            restartLabel = l.restartLabel,
        ) { v.set("dr_orient", it) }
    }
}

@Composable
private fun PerformanceTab(activity: Activity, l: OverlayLang, v: MenuValues, bt4: Boolean) {
    val gl = v.get("running_gl", 0) != 0
    val online = v.get("online", 0) != 0

    CompactGroup(l.t("Performance Overlay", "Medidor de Desempenho", "Medidor de Rendimiento")) {
        com.dfdx047.dragonrage.ui.components.OverlayPerfMeterSection(l) { cfg ->
            v.set("meter", if (cfg.enabled) 1 else 0)
            (activity as? GameActivity)?.refreshPerfOverlay()
        }
    }

    CompactGroup(l.t("Speed & Frame Generation", "Velocidade e Quadros", "Velocidad y Cuadros")) {
        CompactSwitch(
            title = l.t("Precise depth", "Profundidade precisa", "Profundidad precisa"),
            subtitle = l.t("Off is much faster on weaker GPUs (rare flicker).", "Desligado dá muito mais FPS em GPUs fracas.", "Apagado da mucho más FPS en GPUs débiles."),
            checked = v.get("frag_depth", 0) != 0,
        ) { v.set("frag_depth", if (it) 1 else 0) }

        if (!gl) {
            if (!online) {
                CompactDivider()
                val curFg = v.get("zero_fg", 0).let { if (it in listOf(0, 2, 3, 4)) it else 0 }
                CompactChoice(
                    title = "Frame Gen (ZeroFG 1.3)",
                    options = listOf(l.t("Off", "Off", "Off") to 0, "2x" to 2, "3x" to 3, "4x" to 4),
                    selected = curFg,
                    subtitle = l.t("GPU optical-flow frame gen (v1.3) · offline only.", "Geração de quadros GPU (ZeroFG 1.3) · só offline.", "Generación GPU (ZeroFG 1.3) · solo offline."),
                ) {
                    v.set("zero_fg", it)
                    if (it > 0) v.set("interp", 0)
                    (activity as? GameActivity)?.let { a -> a.applyPreferredRefreshRate(a.pictureRate(0, it), it >= 2) }
                }
                if (curFg >= 2) {
                    CompactDivider()
                    CompactChoice(
                        title = l.t("ZeroFG 1.3 Profile", "Perfil ZeroFG 1.3", "Perfil ZeroFG 1.3"),
                        options = listOf(l.t("Perf", "Desemp.", "Rend.") to 0, l.t("Balanced", "Equil.", "Equil.") to 1, l.t("Quality", "Qualid.", "Calidad") to 2),
                        selected = v.get("zero_fg_profile", 1).coerceIn(0, 2),
                    ) { v.set("zero_fg_profile", it) }
                }
            }

            CompactDivider()
            val curInterp = v.get("interp", 0).coerceIn(0, 3)
            CompactChoice(
                title = l.t("Smooth motion (3D interp)", "Movimento suave (Interp.)", "Movimiento suave (Interp.)"),
                options = listOf(l.t("Off", "Off", "Off") to 0, "60" to 1, "120" to 2, "240" to 3),
                selected = curInterp,
                subtitle = l.t("3D geometry interpolation · works online too.", "Interpolação 3D clássica · funciona também online.", "Interpolación 3D clásica · funciona también online."),
            ) {
                v.set("interp", it)
                if (it > 0) v.set("zero_fg", 0)
                (activity as? GameActivity)?.let { a -> a.applyPreferredRefreshRate(a.pictureRate(it, 0), zeroFgActive = false) }
            }

            CompactDivider()
            CompactChoice(
                title = l.t("Present mode", "Apresentação", "Presentación"),
                subtitle = l.t("FIFO steady · Mailbox low lag · Immediate fastest.", "FIFO estável · Mailbox sem cortes · Immediate menor lag.", "FIFO estable · Mailbox sin cortes · Immediate menos lag."),
                options = listOf(l.t("Auto", "Auto", "Auto") to 0, "FIFO" to 1, "Mailbox" to 2, "Immediate" to 3),
                selected = v.get("present", 0).coerceIn(0, 3),
            ) { v.set("present", it) }
        }
    }

    CompactGroup(l.t("Device Optimization", "Otimização do Aparelho", "Optimización")) {
        CompactSwitch(
            title = l.t("Fast Post-FX (0.5x glow/blur)", "Post-FX Rápido (0.5x brilho/blur)", "Post-FX Rápido (0.5x brillo/blur)"),
            subtitle = l.t("Half-res glow & blur passes (Passada 2 GPU boost).", "Passes de brilho e blur em meia resolução (otimização Passada 2).", "Pases de brillo y blur a media resolución (optimización Passada 2)."),
            checked = v.get("fast_postfx", 0) != 0,
        ) { v.set("fast_postfx", if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Dynamic Resolution (DRS)", "Resolução Dinâmica (DRS)", "Resolución Dinámica (DRS)"),
            subtitle = l.t("Automatically scales 0.75x–1.0x to keep steady FPS.", "Ajusta 0.75x–1.0x automaticamente para manter FPS estável.", "Ajusta 0.75x–1.0x automáticamente para mantener FPS estables."),
            checked = v.get("drs", 0) != 0,
        ) { v.set("drs", if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Lite mode (weak GPUs)", "Modo Lite (GPUs fracas)", "Modo Lite (GPUs débiles)"),
            subtitle = l.t("Cuts render area and heavy passes for entry phones.", "Reduz passes pesados para celulares fracos.", "Reduce pases pesados para móviles básicos."),
            checked = v.get("dr_lite", 0) != 0,
            restartLabel = l.restartLabel,
        ) { v.set("dr_lite", if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Skip pictures instead of slowing down", "Pular quadros em vez de ficar lento", "Saltar cuadros en vez de ir lento"),
            subtitle = l.t("When the phone is behind, the fight keeps its speed and leaves a picture out.",
                "Quando o aparelho atrasa, a luta mantém a velocidade e pula um quadro.",
                "Cuando el móvil se atrasa, la pelea mantiene la velocidad y salta un cuadro."),
            checked = v.get("frame_skip", 1) != 0,
        ) { v.set("frame_skip", if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("ADPF performance hints", "Dicas de desempenho ADPF", "Sugerencias ADPF"),
            subtitle = l.t("Asks Android 13+ to hold steady CPU/GPU clocks.", "Pede ao Android 13+ clocks mais estáveis.", "Pide a Android 13+ frecuencias estables."),
            checked = v.get("adpf", 1) != 0,
            restartLabel = l.restartLabel,
        ) { v.set("adpf", if (it) 1 else 0) }

        CompactDivider()
        CompactSwitch(
            title = l.t("Sustained performance", "Desempenho sustentado", "Rendimiento sostenido"),
            subtitle = l.t("Prevents thermal throttling in long sessions.", "Evita quedas por calor em sessões longas.", "Evita caídas térmicas en sesiones largas."),
            checked = v.get("dr_sustained", 0) != 0,
            restartLabel = l.restartLabel,
        ) { v.set("dr_sustained", if (it) 1 else 0) }
    }
}

@Composable
private fun EffectsTab(l: OverlayLang, v: MenuValues, bt4: Boolean) {
    CompactGroup(l.t("PS2 Effects", "Efeitos de PS2", "Efectos de PS2")) {
        CompactNote(l.t("Turning heavy effects off boosts FPS on weak devices.", "Desligar efeitos pesados aumenta muito o FPS em celulares fracos.", "Desactivar efectos pesados mejora los FPS en equipos débiles."))
        CompactSwitch(
            title = l.t("Tag Team light graphics", "Gráficos leves no Tag Team", "Gráficos ligeros Tag Team"),
            subtitle = if (bt4) l.t("Only in Tag Team fights: effects off, at most 1x.", "Só nas lutas de Tag Team: efeitos desligados, no máximo 1x.", "Solo en peleas Tag Team: efectos apagados, máximo 1x.")
            else l.t("Simplifies shading in multi-fighter battles.", "Simplifica sombreamento em lutas com vários lutadores.", "Simplifica sombreado en peleas múltiples."),
            checked = v.get("tag_lite", 0) != 0,
        ) { v.set("tag_lite", if (it) 1 else 0) }
        CompactDivider()
        val names = listOf(
            l.t("Outline", "Contorno", "Contorno") to l.t("Anime ink outlines on fighters.", "Contorno estilo anime nos personagens.", "Contorno anime en luchadores."),
            l.t("See-through tint", "Tom através do cenário", "Tono tras escenario") to l.t("Tint when behind obstacles.", "Tom ao passar atrás de objetos.", "Tono al pasar tras obstáculos."),
            l.t("Depth fog", "Névoa de distância", "Niebla de distancia") to l.t("Atmospheric horizon haze.", "Névoa no horizonte do cenário.", "Niebla del horizonte."),
            l.t("Glare & glow", "Brilho e reflexo", "Brillo y resplandor") to l.t("Heavy on weak GPUs.", "Pesado em GPUs fracas.", "Pesado en GPUs débiles."),
            l.t("Distance blur", "Desfoque de distância", "Desenfoque distancia") to l.t("Depth-of-field blur (heavy).", "Desfoque de fundo (pesado).", "Desenfoque de fondo (pesado)."),
            l.t("Motion blur", "Desfoque de movimento", "Desenfoque movimiento") to l.t("Camera dash blur (heavy).", "Desfoque de câmera (pesado).", "Desenfoque de cámara (pesado)."),
        )
        val off = v.get("fx_off", 0)
        names.forEachIndexed { i, (name, sub) ->
            if (i > 0) CompactDivider()
            CompactSwitch(
                title = name,
                subtitle = sub,
                checked = (off and (1 shl i)) == 0,
            ) { on -> v.set("fx_off", if (on) off and (1 shl i).inv() else off or (1 shl i)) }
        }
        CompactDivider()
        CompactSlider(
            title = l.t("Glow strength", "Intensidade do brilho", "Intensidad del brillo"),
            value = v.get("glow", 60),
            range = 0..200,
            step = 10,
            unit = "%",
        ) { v.set("glow", it) }
    }
}

@Composable
private fun AudioTab(l: OverlayLang, v: MenuValues) {
    CompactGroup(l.t("Volume", "Volume", "Volumen")) {
        val channels = listOf(
            "music" to l.t("Music", "Música", "Música"),
            "effects" to l.t("Effects", "Efeitos", "Efectos"),
            "voices" to l.t("Voices", "Vozes", "Voces"),
            "stage_sounds" to l.t("Stage", "Cenário", "Escenario"),
        )
        channels.forEachIndexed { i, (k, name) ->
            if (i > 0) CompactDivider()
            CompactSlider(title = name, value = v.get(k, 100), range = 0..200, step = 10, unit = "%") { v.set(k, it) }
        }
        CompactDivider()
        CompactSwitch(
            title = l.t("Music follows speed", "Música segue velocidade", "Música sigue velocidad"),
            subtitle = l.t("Pitches music with custom game speed.", "Ajusta a música à velocidade do jogo.", "Ajusta la música a la velocidad."),
            checked = v.get("music_follows_speed", 0) != 0,
        ) { v.set("music_follows_speed", if (it) 1 else 0) }
    }
}

@Composable
private fun ControlsTab(
    l: OverlayLang,
    v: MenuValues,
    actions: GameMenu.Actions,
    closeMenu: () -> Unit,
    onOpenPadMapper: () -> Unit,
) {
    CompactGroup(l.t("On-screen Touch", "Controle na Tela", "Control en Pantalla")) {
        CompactAction(
            title = l.t("Edit layout", "Editar layout", "Editar diseño"),
            subtitle = l.t("Move and resize buttons live.", "Mova e redimensione os botões.", "Mueve y cambia el tamaño."),
            icon = Icons.Rounded.Tune,
            primary = true,
        ) { closeMenu(); actions.editTouchLayout() }
        CompactAction(
            title = l.t("Look & opacity", "Visual e transparência", "Aspecto y opacidad"),
            subtitle = l.t("Skin, transparency and Touch Pro options.", "Estilo, opacidade e opções Touch Pro.", "Estilo, opacidad y Touch Pro."),
            icon = Icons.Rounded.Dashboard,
        ) { closeMenu(); actions.touchOptions() }
    }

    CompactGroup(l.t("Physical Gamepad (P1 / P2)", "Controle Físico (P1 / P2)", "Control Físico (P1 / P2)")) {
        CompactAction(
            title = l.t("Remap P1/P2 & Hotkeys", "Mapear P1/P2 e Atalhos", "Mapear P1/P2 y Atajos"),
            subtitle = l.t("Configure 2-player local pads & quick shortcuts live.", "Configure 2 controles locais e hotkeys em tempo real.", "Configura 2 mandos locales y atajos en vivo."),
            icon = Icons.Rounded.Build,
            primary = true,
            onClick = onOpenPadMapper,
        )
        CompactAction(
            title = l.t("Auto PS2 layout", "Configuração automática PS2", "Diseño PS2 automático"),
            subtitle = l.t("Resets wireless gamepad to standard PS2 layout.", "Restaura layout padrão PS2 no controle conectado.", "Restaura diseño PS2 estándar."),
            icon = Icons.Rounded.SportsEsports,
        ) { MenuBridge.action(MenuBridge.ACTION_PAD_AUTO) }
    }

    CompactGroup(l.t("Clashes", "Choques", "Choques")) {
        val cs = v.get("clash_square", 0) != 0
        CompactSwitch(
            title = l.t("Square counts in clashes", "Quadrado conta nos choques", "Cuadrado cuenta en choques"),
            subtitle = l.t("Easier beam/rush clashes without ruining sticks.", "Facilita choques sem desgastar o analógico.", "Facilita choques sin dañar los sticks."),
            checked = cs,
        ) { v.set("clash_square", if (it) 1 else 0) }
        if (cs) {
            CompactDivider()
            val curX = v.get("clash_square_x", 4)
            val opts = listOf("1x" to 4, "1.5x" to 6, "1.75x" to 7, "2x" to 8)
            val bestX = opts.minByOrNull { kotlin.math.abs(it.second - curX) }?.second ?: 4
            CompactChoice(
                title = l.t("Worth per press", "Valor por toque", "Valor por toque"),
                options = opts,
                selected = bestX,
            ) { v.set("clash_square_x", it) }
        }
    }
}

@Composable
private fun InterfaceTab(l: OverlayLang, v: MenuValues, onOpenLuaMods: () -> Unit) {
    CompactGroup(l.t("Layout", "Layout", "Diseño")) {
        CompactChoice(
            title = l.t("Wide HUD", "HUD largo", "HUD ancho"),
            subtitle = l.t("Adapts health/ki bars to 16:9 and Ultrawide.", "Adapta barras de vida e ki à tela 16:9 e Ultrawide.", "Adapta barras de vida y ki a 16:9 y Ultrawide."),
            options = listOf(l.t("Edges", "Bordas", "Bordes") to 0, l.t("Long bars", "Barras longas", "Barras largas") to 1),
            selected = v.get("hud_layout", 0).coerceIn(0, 1),
        ) { v.set("hud_layout", it) }
        CompactDivider()
        CompactChoice(
            title = l.t("Health bar style", "Estilo da barra de vida", "Estilo de barra de vida"),
            subtitle = l.t("Original PS2, Sparking! ZERO or BT3 Rebuild.", "Original PS2, Sparking! ZERO ou BT3 Rebuild.", "Original PS2, Sparking! ZERO o BT3 Rebuild."),
            options = listOf(l.t("Original", "Original", "Original") to 0, "Sparking! ZERO" to 1, "BT3 Rebuild" to 2),
            selected = v.get("hud_style", 1).coerceIn(0, 2),
        ) { v.set("hud_style", it) }
        CompactDivider()
        CompactChoice(
            title = l.t("Battle camera", "Câmera de batalha", "Cámara de batalla"),
            subtitle = l.t("Original PS2 vs wider Sparking! ZERO framing.", "Original PS2 vs câmera afastada Sparking! ZERO.", "Original PS2 vs cámara amplia Sparking! ZERO."),
            options = listOf(l.t("Original", "Original", "Original") to 0, "Sparking! ZERO" to 1),
            selected = v.get("camera_style", 0).coerceIn(0, 1),
        ) { v.set("camera_style", it) }
        CompactDivider()
        CompactChoice(
            title = l.t("Character select style", "Seleção de personagens", "Selección de personajes"),
            subtitle = l.t("DragonRage New, BT3 Rebuild or Classic PS2.", "Nova DragonRage, BT3 Rebuild ou Clássica PS2.", "Nueva DragonRage, BT3 Rebuild o Clásica PS2."),
            options = listOf(l.t("New 3D", "Novo 3D", "Nuevo 3D") to 0, "Rebuild" to 2, l.t("Classic", "Clássico", "Clásico") to 1),
            selected = v.get("select_classic", 0).coerceIn(0, 2),
            restartLabel = l.restartLabel,
        ) { v.set("select_classic", it) }
        CompactDivider()
        CompactChoice(
            title = l.t("Stage select style", "Seleção de mapas", "Selección de mapas"),
            subtitle = l.t("New 3D/Cinema map selector or Classic PS2.", "Nova seleção de mapas 3D/Cinema ou Clássica PS2.", "Nueva selección de mapas 3D/Cine o Clásica PS2."),
            options = listOf(l.t("New", "Nova", "Nueva") to 0, l.t("Classic", "Clássica", "Clásica") to 1),
            selected = if (v.get("stage_select_classic", 0) != 0) 1 else 0,
        ) { v.set("stage_select_classic", it) }
    }

    val fontGroups = listOf(
        Triple("menu_font_id", "fonts_menu", l.t("Menu font", "Fonte menus", "Fuente menús")),
        Triple("battle_font_id", "fonts_battle", l.t("Battle font", "Fonte luta", "Fuente pelea")),
        Triple("text_font_id", "fonts_text", l.t("Dialogue font", "Fonte diálogos", "Fuente diálogos")),
    ).map { (key, list, title) ->
        val options = v.texts[list].orEmpty().split('|').mapNotNull { e ->
            val id = e.substringBefore(':').toIntOrNull() ?: return@mapNotNull null
            val name = e.substringAfter(':', "").ifEmpty { "Original" }
            name to id
        }.ifEmpty { listOf("Original" to 0) }
        Triple(key, title, options)
    }
    if (fontGroups.any { it.third.size > 1 }) {
        CompactGroup(l.t("Fonts", "Fontes", "Fuentes")) {
            var first = true
            fontGroups.forEach { (key, title, options) ->
                if (options.size > 1) {
                    if (!first) CompactDivider()
                    first = false
                    val cur = v.get(key, 0)
                    val best = options.minByOrNull { kotlin.math.abs(it.second - cur) }?.second ?: 0
                    CompactChoice(title = title, options = options, selected = best) { v.set(key, it) }
                }
            }
        }
    }

    CompactGroup(l.t("Script Mods", "Mods em Lua", "Mods en Lua")) {
        CompactAction(
            title = l.t("Manage Lua scripts", "Gerenciar mods Lua", "Gestionar mods Lua"),
            subtitle = l.t("HUD, camera and look mods (100% online-safe).", "HUD, câmera e visual (100% seguro no online).", "HUD, cámara y aspecto (100% seguro online)."),
            icon = Icons.Rounded.Extension,
            primary = true,
        ) { onOpenLuaMods() }
    }
}

private data class LuaModSettingEntry(
    val modIdx: Int,
    val setIdx: Int,
    val kind: Int, // 0 toggle, 1 slider, 2 choice
    val id: String,
    val label: String,
    val tip: String,
    val min: Double,
    val max: Double,
    val step: Double,
    val value: Double,
    val choices: List<String>,
)

private data class LuaModEntry(
    val idx: Int,
    val enabled: Boolean,
    val folder: String,
    val name: String,
    val version: String,
    val author: String,
    val about: String,
    val error: String,
    val hooks: Int,
    val settings: List<LuaModSettingEntry>,
)

private fun parseLuaModsList(raw: String): List<LuaModEntry> {
    if (raw.isBlank()) return emptyList()
    val mods = linkedMapOf<Int, MutableList<LuaModSettingEntry>>()
    val headers = linkedMapOf<Int, LuaModEntry>()
    for (line in raw.lineSequence()) {
        if (line.isBlank()) continue
        val p = line.split('\t')
        when (p.getOrNull(0)) {
            "M" -> if (p.size >= 10) {
                val idx = p[1].toIntOrNull() ?: continue
                headers[idx] = LuaModEntry(
                    idx = idx,
                    enabled = (p[2].toIntOrNull() ?: 0) != 0,
                    folder = p[3],
                    name = p[4].ifBlank { p[3] },
                    version = p[5],
                    author = p[6],
                    about = p[7],
                    error = p[8],
                    hooks = p[9].toIntOrNull() ?: 0,
                    settings = emptyList(),
                )
                mods.putIfAbsent(idx, mutableListOf())
            }
            "S" -> if (p.size >= 11) {
                val mIdx = p[1].toIntOrNull() ?: continue
                val sIdx = p[2].toIntOrNull() ?: continue
                val kind = p[3].toIntOrNull() ?: 0
                val choices = p.getOrNull(11).orEmpty().split('|').filter { it.isNotEmpty() }
                mods.getOrPut(mIdx) { mutableListOf() }.add(
                    LuaModSettingEntry(
                        modIdx = mIdx,
                        setIdx = sIdx,
                        kind = kind,
                        id = p[4],
                        label = p[5].ifBlank { p[4] },
                        tip = p[6],
                        min = p[7].toDoubleOrNull() ?: 0.0,
                        max = p[8].toDoubleOrNull() ?: 1.0,
                        step = p[9].toDoubleOrNull() ?: 1.0,
                        value = p[10].toDoubleOrNull() ?: 0.0,
                        choices = choices,
                    )
                )
            }
        }
    }
    return headers.entries.sortedBy { it.key }.map { (k, h) ->
        h.copy(settings = mods[k].orEmpty().sortedBy { it.setIdx })
    }
}

@Composable
private fun CompactLuaModsDialog(
    l: OverlayLang,
    onDismiss: () -> Unit,
) {
    val scheme = MaterialTheme.colorScheme
    var refreshTick by remember { mutableIntStateOf(0) }
    var mods by remember { mutableStateOf(parseLuaModsList(MenuBridge.text("mods_list"))) }
    var expandedIdx by remember { mutableStateOf<Int?>(null) }

    LaunchedEffect(refreshTick) {
        if (refreshTick > 0) delay(140)
        mods = parseLuaModsList(MenuBridge.text("mods_list"))
    }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(Color.Black.copy(alpha = 0.68f))
            .clickable(onClick = onDismiss),
        contentAlignment = Alignment.Center,
    ) {
        Surface(
            modifier = Modifier
                .padding(horizontal = 20.dp, vertical = 16.dp)
                .widthIn(min = 320.dp, max = 560.dp)
                .heightIn(max = 460.dp)
                .clickable(enabled = false, onClick = {}),
            shape = RoundedCornerShape(18.dp),
            color = scheme.surface,
            border = BorderStroke(1.2.dp, scheme.primary.copy(alpha = 0.55f)),
            shadowElevation = 12.dp,
        ) {
            Column(modifier = Modifier.padding(14.dp)) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.SpaceBetween,
                ) {
                    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        Icon(Icons.Rounded.Extension, contentDescription = null, tint = scheme.primary, modifier = Modifier.size(20.dp))
                        Text(
                            l.t("Lua Script Mods", "Mods em Lua", "Mods en Lua"),
                            style = MaterialTheme.typography.titleMedium,
                            fontWeight = FontWeight.Bold,
                            color = scheme.onSurface,
                        )
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(4.dp), verticalAlignment = Alignment.CenterVertically) {
                        OutlinedButton(
                            onClick = {
                                MenuBridge.action(MenuBridge.ACTION_MODS_RELOAD)
                                refreshTick++
                            },
                            modifier = Modifier.height(32.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                            contentPadding = PaddingValues(horizontal = 10.dp, vertical = 0.dp),
                        ) {
                            Icon(Icons.Rounded.Refresh, contentDescription = null, modifier = Modifier.size(15.dp))
                            Spacer(Modifier.size(4.dp))
                            Text(l.t("Reload", "Recarregar", "Recargar"), fontSize = 11.sp)
                        }
                        IconButton(
                            onClick = onDismiss,
                            modifier = Modifier.size(32.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                        ) {
                            Icon(Icons.Rounded.Close, contentDescription = l.t("Close", "Fechar", "Cerrar"), tint = scheme.onSurfaceVariant)
                        }
                    }
                }

                Spacer(Modifier.height(8.dp))

                if (mods.isEmpty()) {
                    CompactNote(
                        l.t(
                            "No Lua scripts found in mods/ folder. Install or add mod.lua scripts to configure HUD, camera and visual enhancements.",
                            "Nenhum script Lua encontrado na pasta mods/. Adicione scripts mod.lua para personalizar HUD, câmera e visuais.",
                            "No se encontraron scripts Lua en la carpeta mods/. Agrega scripts mod.lua para personalizar HUD, cámara y visuales.",
                        )
                    )
                } else {
                    Column(
                        modifier = Modifier
                            .weight(1f, fill = false)
                            .verticalScroll(rememberScrollState()),
                        verticalArrangement = Arrangement.spacedBy(8.dp),
                    ) {
                        mods.forEach { mod ->
                            val isExpanded = expandedIdx == mod.idx
                            Surface(
                                shape = RoundedCornerShape(12.dp),
                                color = scheme.surfaceVariant.copy(alpha = 0.45f),
                                border = BorderStroke(
                                    1.dp,
                                    if (mod.error.isNotEmpty()) scheme.error.copy(alpha = 0.6f)
                                    else if (mod.enabled) scheme.primary.copy(alpha = 0.35f)
                                    else scheme.outlineVariant.copy(alpha = 0.35f),
                                ),
                            ) {
                                Column(modifier = Modifier.fillMaxWidth().padding(10.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                                    Row(
                                        modifier = Modifier.fillMaxWidth(),
                                        verticalAlignment = Alignment.CenterVertically,
                                        horizontalArrangement = Arrangement.SpaceBetween,
                                    ) {
                                        Column(
                                            modifier = Modifier
                                                .weight(1f)
                                                .padding(end = 8.dp)
                                                .clickable(enabled = mod.settings.isNotEmpty()) {
                                                    expandedIdx = if (isExpanded) null else mod.idx
                                                },
                                        ) {
                                            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                                                Text(mod.name, fontWeight = FontWeight.SemiBold, fontSize = 13.sp, color = scheme.onSurface)
                                                if (mod.version.isNotEmpty()) {
                                                    Text("v${mod.version}", fontSize = 10.5.sp, color = scheme.onSurfaceVariant)
                                                }
                                            }
                                            if (mod.about.isNotEmpty()) {
                                                Text(mod.about, fontSize = 11.sp, color = scheme.onSurfaceVariant, lineHeight = 14.sp)
                                            }
                                            if (mod.error.isNotEmpty()) {
                                                Text(mod.error, fontSize = 11.sp, color = scheme.error, fontWeight = FontWeight.Medium)
                                            }
                                        }
                                        Switch(
                                            checked = mod.enabled,
                                            onCheckedChange = { checked ->
                                                MenuBridge.set("mod_en_${mod.idx}", if (checked) 1 else 0)
                                                mods = mods.map { if (it.idx == mod.idx) it.copy(enabled = checked) else it }
                                            },
                                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(14.dp)),
                                        )
                                    }

                                    if (mod.settings.isNotEmpty()) {
                                        OutlinedButton(
                                            onClick = { expandedIdx = if (isExpanded) null else mod.idx },
                                            modifier = Modifier.height(28.dp).gamepadFocusRing(RoundedCornerShape(8.dp)),
                                            contentPadding = PaddingValues(horizontal = 10.dp, vertical = 0.dp),
                                        ) {
                                            Icon(Icons.Rounded.Tune, contentDescription = null, modifier = Modifier.size(13.dp))
                                            Spacer(Modifier.size(4.dp))
                                            Text(
                                                if (isExpanded) l.t("Hide options", "Ocultar opções", "Ocultar opciones")
                                                else l.t("Options (${mod.settings.size})", "Opções (${mod.settings.size})", "Opciones (${mod.settings.size})"),
                                                fontSize = 11.sp,
                                            )
                                        }
                                    }

                                    if (isExpanded && mod.settings.isNotEmpty()) {
                                        mod.settings.forEach { st ->
                                            CompactDivider()
                                            when (st.kind) {
                                                0 -> { // TOGGLE
                                                    val checked = st.value != 0.0
                                                    Row(
                                                        modifier = Modifier.fillMaxWidth(),
                                                        verticalAlignment = Alignment.CenterVertically,
                                                        horizontalArrangement = Arrangement.SpaceBetween,
                                                    ) {
                                                        Column(modifier = Modifier.weight(1f).padding(end = 8.dp)) {
                                                            Text(st.label, fontSize = 12.sp, color = scheme.onSurface)
                                                            if (st.tip.isNotEmpty()) Text(st.tip, fontSize = 10.5.sp, color = scheme.onSurfaceVariant)
                                                        }
                                                        Switch(
                                                            checked = checked,
                                                            onCheckedChange = { on ->
                                                                MenuBridge.set("mod_set_${st.modIdx}_${st.setIdx}", if (on) 1 else 0)
                                                                mods = mods.map { m ->
                                                                    if (m.idx != mod.idx) m
                                                                    else m.copy(settings = m.settings.map {
                                                                        if (it.setIdx == st.setIdx) it.copy(value = if (on) 1.0 else 0.0) else it
                                                                    })
                                                                }
                                                            },
                                                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(14.dp)),
                                                        )
                                                    }
                                                }
                                                2 -> { // CHOICE
                                                    val cur = st.value.roundToInt().coerceIn(0, (st.choices.size - 1).coerceAtLeast(0))
                                                    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                                                        Text(st.label, fontSize = 12.sp, color = scheme.onSurface)
                                                        Row(
                                                            modifier = Modifier.horizontalScroll(rememberScrollState()),
                                                            horizontalArrangement = Arrangement.spacedBy(6.dp),
                                                        ) {
                                                            st.choices.forEachIndexed { ci, clabel ->
                                                                SmallPillButton(clabel, selected = cur == ci) {
                                                                    MenuBridge.set("mod_set_${st.modIdx}_${st.setIdx}", ci)
                                                                    mods = mods.map { m ->
                                                                        if (m.idx != mod.idx) m
                                                                        else m.copy(settings = m.settings.map {
                                                                            if (it.setIdx == st.setIdx) it.copy(value = ci.toDouble()) else it
                                                                        })
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                                else -> { // SLIDER
                                                    val lo = st.min.toFloat()
                                                    val hi = if (st.max > st.min) st.max.toFloat() else (st.min + 1.0).toFloat()
                                                    val cur = st.value.toFloat().coerceIn(lo, hi)
                                                    Column {
                                                        Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                                                            Text(st.label, fontSize = 12.sp, color = scheme.onSurface)
                                                            Text(
                                                                if (st.step >= 1.0) cur.roundToInt().toString() else String.format("%.2f", cur),
                                                                fontSize = 11.5.sp,
                                                                fontWeight = FontWeight.Bold,
                                                                color = scheme.primary,
                                                            )
                                                        }
                                                        Slider(
                                                            value = cur,
                                                            onValueChange = { nv ->
                                                                val snapped = if (st.step > 0.0) {
                                                                    val k = ((nv - lo) / st.step.toFloat()).roundToInt()
                                                                    (lo + k * st.step.toFloat()).coerceIn(lo, hi)
                                                                } else nv
                                                                MenuBridge.set("mod_set_${st.modIdx}_${st.setIdx}", (snapped * 1000f).roundToInt())
                                                                mods = mods.map { m ->
                                                                    if (m.idx != mod.idx) m
                                                                    else m.copy(settings = m.settings.map {
                                                                        if (it.setIdx == st.setIdx) it.copy(value = snapped.toDouble()) else it
                                                                    })
                                                                }
                                                            },
                                                            valueRange = lo..hi,
                                                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                                                        )
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun OnlineTab(l: OverlayLang, v: MenuValues, game: Game, onOpenOnline: () -> Unit) {
    val inBattle = v.get("in_battle", 0) != 0
    val inOnline = v.get("online", 0) != 0
    val hubName = if (game == Game.BT4) "Tenkaichi Budokai Online" else "Dragon Net"
    if (!inBattle && !inOnline) {
        CompactGroup(l.t("Online Hub", "Acesso Online", "Acceso Online")) {
            CompactAction(
                title = l.t("Open Online Menu ($hubName)", "Abrir Menu Online ($hubName)", "Abrir Menú Online ($hubName)"),
                subtitle = l.t(
                    "Jump straight to Ranked, Quick Match, Rooms & Tag Online.",
                    "Entra direto no Ranked, Partida Rápida, Salas e Tag Online.",
                    "Entra directo a Clasificatoria, Rápida, Salas y Tag Online.",
                ),
                icon = Icons.Rounded.Public,
                primary = true,
            ) { onOpenOnline() }
        }
    }
    CompactGroup(l.t("Online Options", "Opções Online", "Opciones Online")) {
        CompactSwitch(
            title = l.t("Show rival chat", "Mostrar chat do rival", "Mostrar chat rival"),
            subtitle = l.t("Displays live chat messages during matches.", "Mostra mensagens do oponente na partida.", "Muestra mensajes del rival en partida."),
            checked = v.get("chat", 1) != 0,
        ) { v.set("chat", if (it) 1 else 0) }
        CompactDivider()
        CompactSwitch(
            title = l.t("Allow spectators", "Permitir espectadores", "Permitir espectadores"),
            subtitle = l.t("Up to 6 viewers in hosted rooms.", "Até 6 pessoas assistindo suas salas.", "Hasta 6 personas viendo tus salas."),
            checked = v.get("net_spectators", 1) != 0,
        ) { v.set("net_spectators", if (it) 1 else 0) }
    }
}

@Composable
private fun ExtrasTab(l: OverlayLang, v: MenuValues) {
    val online = v.get("online", 0) != 0

    if (!online) {
        CompactGroup(l.t("Game Speed", "Velocidade do Jogo", "Velocidad del Juego")) {
            CompactSlider(
                title = l.t("Speed", "Velocidade", "Velocidad"),
                value = v.get("game_speed", 100),
                range = 50..200,
                step = 1,
                unit = "%",
            ) { v.set("game_speed", it) }
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                val curSpd = v.get("game_speed", 100)
                listOf(100, 114, 150).forEach { pct ->
                    SmallPillButton("$pct%", selected = curSpd == pct) { v.set("game_speed", pct) }
                }
            }
        }
    }

    CompactGroup(l.t("Unlock All", "Desbloquear Tudo", "Desbloquear Todo")) {
        var sure by remember { mutableStateOf(false) }
        var unlockedNow by remember { mutableStateOf(false) }
        val done = unlockedNow || v.get("unlock_done", 0) != 0
        if (done) {
            CompactNote(l.t("Everything unlocked. Save in-game to keep.", "Tudo desbloqueado. Salve no jogo para manter.", "Todo desbloqueado. Guarda en el juego para conservar."))
        } else if (!sure) {
            CompactAction(
                title = l.t("Unlock all characters & items", "Desbloquear tudo", "Desbloquear todo"),
                subtitle = l.t("Use from main menu. Permanent once saved.", "Use no menu principal. Fica salvo no save.", "Úsalo en el menú principal."),
                icon = Icons.Rounded.LockOpen,
                primary = true,
            ) { sure = true }
        } else {
            CompactNote(l.t("Confirm? Cannot be undone once saved.", "Confirmar? Não pode desfazer após salvar.", "¿Confirmar? No se deshace tras guardar."))
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Button(
                    onClick = { v.set("unlock_all", 1); sure = false; unlockedNow = true },
                    modifier = Modifier.height(34.dp),
                    contentPadding = PaddingValues(horizontal = 12.dp, vertical = 0.dp),
                ) { Text(l.t("Unlock", "Desbloquear", "Desbloquear"), fontSize = 11.5.sp) }
                OutlinedButton(
                    onClick = { sure = false },
                    modifier = Modifier.height(34.dp),
                    contentPadding = PaddingValues(horizontal = 12.dp, vertical = 0.dp),
                ) { Text(l.t("Cancel", "Cancelar", "Cancelar"), fontSize = 11.5.sp) }
            }
        }
    }

    CompactGroup(l.t("Startup", "Inicialização", "Inicio")) {
        CompactSwitch(
            title = l.t("Skip logos", "Pular logos", "Saltar logos"),
            checked = v.get("skip_logos", 0) != 0,
            restartLabel = l.restartLabel,
        ) { v.set("skip_logos", if (it) 1 else 0) }
        CompactDivider()
        CompactSwitch(
            title = l.t("Skip intro video", "Pular abertura", "Saltar apertura"),
            checked = v.get("skip_intro", 0) != 0,
            restartLabel = l.restartLabel,
        ) { v.set("skip_intro", if (it) 1 else 0) }
        CompactDivider()
        CompactSwitch(
            title = l.t("Skip copyright", "Pular copyright", "Saltar copyright"),
            checked = v.get("skip_copyright", 0) != 0,
            restartLabel = l.restartLabel,
        ) { v.set("skip_copyright", if (it) 1 else 0) }
    }
}

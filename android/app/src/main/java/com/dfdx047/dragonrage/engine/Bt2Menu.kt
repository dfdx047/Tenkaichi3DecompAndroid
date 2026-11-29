package com.dfdx047.dragonrage.engine

import android.view.ViewGroup
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.VolumeUp
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Build
import androidx.compose.material.icons.rounded.Check
import androidx.compose.material.icons.rounded.Dashboard
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material.icons.rounded.Speed
import androidx.compose.material.icons.rounded.SportsEsports
import androidx.compose.material.icons.rounded.Star
import androidx.compose.material.icons.rounded.Tune
import androidx.compose.material.icons.rounded.Tv
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.Bt2Gamepad
import com.dfdx047.dragonrage.data.Bt2Renderer
import com.dfdx047.dragonrage.data.Bt2Settings
import com.dfdx047.dragonrage.data.Bt2Unlock
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.GamePaths
import com.dfdx047.dragonrage.data.GpuProfiles
import com.dfdx047.dragonrage.data.Renderer
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.screens.CompactGamepadDialog

/**
 * Compact minimalist in-game overlay drawer for Budokai Tenkaichi 2, sharing [OverlaySideDrawer]
 * with BT3 and BT4 in BT2's scouter-green theme. Includes ZeroFG, quick GPU presets, P1/P2
 * gamepad remapping + hotkeys, Unlock All with 1-tap restart, and [RestartBadge] on restart options.
 */
class Bt2Menu(
    private val activity: Bt2GameActivity,
    private val paths: GamePaths,
    private val onEditLayout: () -> Unit,
    private val onControls: () -> Unit,
    private val onClose: () -> Unit,
) {
    private val store = Bt2Settings(paths)
    private val rstore = Bt2Renderer(paths)
    private val gpu = runCatching { Renderer.gpuName(paths) }.getOrDefault("")
    private val owner = OverlayLifecycleOwner()
    private var view: ComposeView? = null

    val isShown: Boolean get() = view != null

    fun show(into: ViewGroup) {
        if (isShown) return
        Bt2Bridge.setPaused(true)
        view = attachOverlayComposeView(activity, into, owner, Game.BT2) {
            Bt2OverlayScreen(
                activity = activity,
                paths = paths,
                store = store,
                rstore = rstore,
                gpu = gpu,
                onResume = { close() },
                onQuit = { activity.quitToApp() },
                onEditLayout = { close(); onEditLayout() },
                onControls = { close(); onControls() },
            )
        }
    }

    fun close() {
        val v = view ?: return
        view = null
        (v.parent as? ViewGroup)?.removeView(v)
        Bt2Bridge.setPaused(false)
        onClose()
        activity.onOverlayClosed()
    }
}

private enum class Bt2Tab { VIDEO, PERFORMANCE, CONTROLS, EXTRAS, EFFECTS, AUDIO }

@Composable
private fun Bt2OverlayScreen(
    activity: Bt2GameActivity,
    paths: GamePaths,
    store: Bt2Settings,
    rstore: Bt2Renderer,
    gpu: String,
    onResume: () -> Unit,
    onQuit: () -> Unit,
    onEditLayout: () -> Unit,
    onControls: () -> Unit,
) {
    val context = LocalContext.current
    val l = remember { OverlayLang(context.resources.configuration.locales[0].language) }
    var v by remember { mutableStateOf(store.load()) }
    var r by remember { mutableStateOf(rstore.load()) }
    var unlockOn by remember { mutableStateOf(Bt2Unlock.isOn(paths)) }
    var tab by remember { mutableStateOf(Bt2Tab.VIDEO) }
    var askQuit by remember { mutableStateOf(false) }
    var showPadMapper by remember { mutableStateOf(false) }
    val padStore = remember(paths) { Bt2Gamepad(paths) }
    var padMap by remember { mutableStateOf(padStore.loadMap()) }

    fun saveV(next: Bt2Settings.Values) {
        v = next
        store.save(next)
    }

    fun saveR(next: Bt2Renderer.Values, fromPreset: Boolean = false) {
        val resolved = if (fromPreset) next else next.copy(preset = Bt2Renderer.activePreset(gpu, next, ignoreSaved = true))
        r = resolved
        rstore.save(resolved)
        Bt2Bridge.reloadSettings()
    }

    val tabs = remember(l) {
        listOf(
            DrawerTab(Bt2Tab.VIDEO, l.t("Video", "Vídeo", "Video"), Icons.Rounded.Tv),
            DrawerTab(Bt2Tab.PERFORMANCE, l.t("Perf", "Desempenho", "Rendim."), Icons.Rounded.Speed),
            DrawerTab(Bt2Tab.CONTROLS, l.t("Controls", "Controles", "Controles"), Icons.Rounded.SportsEsports),
            DrawerTab(Bt2Tab.EXTRAS, l.t("Extras", "Extras", "Extras"), Icons.Rounded.Star),
            DrawerTab(Bt2Tab.EFFECTS, l.t("FX", "Efeitos", "Efectos"), Icons.Rounded.AutoAwesome),
            DrawerTab(Bt2Tab.AUDIO, l.t("Audio", "Áudio", "Audio"), Icons.AutoMirrored.Rounded.VolumeUp),
        )
    }

    val footer = buildString {
        append(if (r.bt3) (if (r.openGl) "OpenGL ES" else "Vulkan · Fast") else "paraLLEl-GS")
        append(" · ")
        append(if (r.bt3) Bt2Renderer.scaleLabel(r.scale4) else "${v.outputScale}%")
        if (gpu.isNotEmpty()) append(" · ").append(gpu)
    }

    OverlaySideDrawer(
        game = Game.BT2,
        lang = l,
        tabs = tabs,
        selectedTab = tab,
        onSelectTab = { tab = it },
        onResume = onResume,
        onRequestQuit = { askQuit = true },
        onBack = {
            when {
                showPadMapper -> showPadMapper = false
                askQuit -> askQuit = false
                else -> onResume()
            }
        },
        footerText = footer,
    ) {
        when (tab) {
            Bt2Tab.VIDEO -> Bt2VideoTab(activity, l, v, r, gpu, ::saveV, ::saveR)
            Bt2Tab.PERFORMANCE -> Bt2PerformanceTab(activity, l, v, r, ::saveV) { saveR(it) }
            Bt2Tab.EFFECTS -> Bt2EffectsTab(activity, l, v, r, ::saveV) { saveR(it) }
            Bt2Tab.AUDIO -> Bt2AudioTab(activity, l, v, ::saveV)
            Bt2Tab.CONTROLS -> Bt2ControlsTab(activity, l, v, ::saveV, onEditLayout, onControls) { showPadMapper = true }
            Bt2Tab.EXTRAS -> Bt2ExtrasTab(activity, l, v, ::saveV, unlockOn) { on ->
                Bt2Unlock.set(activity, paths, on)
                unlockOn = Bt2Unlock.isOn(paths)
                v = store.load()
            }
        }
    }

    if (showPadMapper) {
        CompactGamepadDialog(
            bt2 = true,
            get = { k, d -> padMap[k] ?: d },
            set = { k, value ->
                padStore.set(k, value)
                padMap = padMap + (k to value)
                Bt2Bridge.reloadSettings()
            },
            onDismiss = { showPadMapper = false },
        )
    }

    if (askQuit) {
        OverlayQuitDialog(l, onDismiss = { askQuit = false }, onConfirm = { askQuit = false; onQuit() })
    }
}

@Composable
private fun Bt2QuickPill(label: String, selected: Boolean = false, onClick: () -> Unit) {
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
private fun Bt2VideoTab(
    activity: Bt2GameActivity,
    l: OverlayLang,
    v: Bt2Settings.Values,
    r: Bt2Renderer.Values,
    gpu: String,
    saveV: (Bt2Settings.Values) -> Unit,
    saveR: (Bt2Renderer.Values, Boolean) -> Unit,
) {
    val activePreset = Bt2Renderer.activePreset(gpu, r)
    if (r.bt3) {
        CompactGroup(l.t("Quick Profile", "Perfil Rápido", "Perfil Rápido")) {
            CompactNote(l.t("Applies balanced graphics for your GPU immediately.", "Aplica os gráficos ideais para sua GPU na hora.", "Aplica gráficos ideales para tu GPU al instante."))
            Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                fun applyPreset(preset: GpuProfiles.Preset) {
                    val nextR = Bt2Renderer.presetValues(preset, gpu, r)
                    val nextV = Bt2Renderer.settingsForPreset(preset, gpu, v)
                    saveV(nextV)
                    saveR(nextR, true)
                    activity.applyPreferredRefreshRate(nextR.smoothMotion > 0 || nextR.zeroFg >= 2)
                }
                Bt2QuickPill(l.t("Auto", "Auto", "Auto"), selected = activePreset == GpuProfiles.Preset.AUTO.ordinal) {
                    applyPreset(GpuProfiles.Preset.AUTO)
                }
                Bt2QuickPill(l.t("Ultra Light", "Ultra Leve", "Ultra Ligero"), selected = activePreset == GpuProfiles.Preset.ULTRA_LITE.ordinal) {
                    applyPreset(GpuProfiles.Preset.ULTRA_LITE)
                }
                Bt2QuickPill(l.t("Balanced", "Equilibrado", "Equilibrado"), selected = activePreset == GpuProfiles.Preset.BALANCED.ordinal) {
                    applyPreset(GpuProfiles.Preset.BALANCED)
                }
                Bt2QuickPill(l.t("Quality", "Qualidade", "Calidad"), selected = activePreset == GpuProfiles.Preset.QUALITY.ordinal) {
                    applyPreset(GpuProfiles.Preset.QUALITY)
                }
            }
        }
    }

    CompactGroup(l.t("Picture", "Imagem", "Imagen")) {
        if (r.bt3) {
            CompactChoice(
                title = l.t("Resolution", "Resolução", "Resolución"),
                subtitle = l.t("1x is lightest for weak GPUs.", "1x é o mais leve em GPUs fracas.", "1x es más ligero en GPUs débiles."),
                options = Bt2Renderer.SCALES.map { Bt2Renderer.scaleLabel(it) to it },
                selected = r.scale4,
            ) { saveR(r.copy(scale4 = it), false) }

            CompactDivider()
            CompactChoice(
                title = l.t("Screen filter", "Filtro de tela", "Filtro de pantalla"),
                subtitle = l.t("Bilinear has zero extra GPU load.", "Bilinear não pesa na GPU.", "Bilineal no pesa en la GPU."),
                options = listOf(l.t("Bilinear", "Bilinear", "Bilineal") to 0, l.t("Sharp", "Nítido", "Nítido") to 1, "FXAA" to 2, "FSR 1" to 3, "GSR" to 4),
                selected = r.filter.coerceIn(0, 4),
            ) { saveR(r.copy(filter = it), false) }

            CompactDivider()
            CompactChoice(
                title = l.t("2D filtering", "Filtro 2D", "Filtro 2D"),
                subtitle = l.t("Menus, portraits and HUD.", "Menus, retratos e HUD.", "Menús, retratos y HUD."),
                options = listOf(l.t("Sharp", "Nítido", "Nítido") to false, l.t("Smooth", "Suave", "Suave") to true),
                selected = r.smooth2d,
            ) { saveR(r.copy(smooth2d = it), false) }
        } else {
            CompactChoice(
                title = l.t("Output scale", "Escala de saída", "Escala de salida"),
                options = Bt2Settings.OUTPUT_SCALES.map { "$it%" to it },
                selected = v.outputScale,
            ) {
                saveV(v.copy(outputScale = it))
                activity.applyOutputScale(it)
            }

            CompactDivider()
            CompactSwitch(
                title = activity.getString(R.string.bt2_set_integer),
                checked = v.integerScaling,
            ) {
                saveV(v.copy(integerScaling = it))
                Bt2Bridge.reloadSettings()
            }

            CompactDivider()
            val ssSteps = listOf("1x" to 1, "2x" to 2, "4x" to 4, "8x" to 8, "16x" to 16)
            CompactChoice(
                title = activity.getString(R.string.bt2_set_ss),
                options = ssSteps,
                selected = v.superSampling,
                restartLabel = l.restartLabel,
            ) { saveV(v.copy(superSampling = it)) }

            CompactDivider()
            CompactSwitch(
                title = activity.getString(R.string.bt2_hd_outline),
                subtitle = activity.getString(R.string.bt2_hd_outline_text),
                checked = v.hdOutline,
                restartLabel = l.restartLabel,
            ) { saveV(v.copy(hdOutline = it)) }

            CompactDivider()
            CompactSwitch(
                title = activity.getString(R.string.bt2_light_dof),
                subtitle = activity.getString(R.string.bt2_light_dof_text),
                checked = v.lightDepthOfField,
                restartLabel = l.restartLabel,
            ) { saveV(v.copy(lightDepthOfField = it)) }
        }

        CompactDivider()
        CompactSwitch(
            title = l.t("Show FPS", "Mostrar FPS", "Mostrar FPS"),
            checked = v.showFrameRate,
        ) {
            saveV(v.copy(showFrameRate = it))
            Bt2Bridge.reloadSettings()
            activity.refreshPerfOverlay()
        }

        CompactDivider()
        CompactSwitch(
            title = activity.getString(R.string.bt2_tex_hd),
            subtitle = l.t("PCSX2 HD textures in bt2/data/textures.", "Texturas HD em bt2/data/textures.", "Texturas HD en bt2/data/textures."),
            checked = v.hdTextures,
            restartLabel = l.restartLabel,
        ) { saveV(v.copy(hdTextures = it)) }
    }

    CompactGroup(l.t("Display & Renderer", "Tela e Renderizador", "Pantalla y Render")) {
        CompactChoice(
            title = activity.getString(R.string.bt2_renderer),
            subtitle = l.t("Fast uses Dragon Rage Vulkan; Exact uses paraLLEl-GS.", "Rápido usa Vulkan leve; Exato usa paraLLEl-GS.", "Rápido usa Vulkan ligero; Exacto usa paraLLEl-GS."),
            options = listOf(activity.getString(R.string.bt2_renderer_fast) to true, activity.getString(R.string.bt2_renderer_exact) to false),
            selected = r.bt3,
            restartLabel = l.restartLabel,
        ) { saveR(r.copy(bt3 = it), false) }

        if (r.bt3 && Renderer.isMali(gpu)) {
            CompactDivider()
            CompactChoice(
                title = l.t("Graphics API", "API gráfica", "API gráfica"),
                options = listOf("Vulkan" to false, "OpenGL ES" to true),
                selected = r.openGl,
                restartLabel = l.restartLabel,
            ) { saveR(r.copy(openGl = it), false) }
        }

        CompactDivider()
        CompactSwitch(
            title = activity.getString(R.string.bt2_screen_fill),
            checked = v.screenFill,
            restartLabel = l.restartLabel,
        ) { saveV(v.copy(screenFill = it)) }

        CompactDivider()
        CompactSwitch(
            title = activity.getString(R.string.bt2_patch_widescreen),
            checked = v.widescreen,
            restartLabel = l.restartLabel,
        ) { saveV(v.copy(widescreen = it)) }
    }
}

@Composable
private fun Bt2PerformanceTab(
    activity: Bt2GameActivity,
    l: OverlayLang,
    v: Bt2Settings.Values,
    r: Bt2Renderer.Values,
    saveV: (Bt2Settings.Values) -> Unit,
    saveR: (Bt2Renderer.Values) -> Unit,
) {
    CompactGroup(l.t("Speed & Frame Generation", "Velocidade e Quadros", "Velocidad y Cuadros")) {
        CompactSwitch(
            title = l.t("Show FPS", "Mostrar FPS", "Mostrar FPS"),
            checked = v.showFrameRate,
        ) {
            saveV(v.copy(showFrameRate = it))
            Bt2Bridge.reloadSettings()
            activity.refreshPerfOverlay()
        }

        if (r.bt3) {
            CompactDivider()
            CompactSwitch(
                title = l.t("Precise depth", "Profundidade precisa", "Profundidad precisa"),
                subtitle = l.t("Off is much faster on weaker GPUs.", "Desligado é bem mais leve em GPUs fracas.", "Apagado es más ligero en GPUs débiles."),
                checked = r.preciseDepth,
            ) { saveR(r.copy(preciseDepth = it)) }

            if (!r.openGl) {
                CompactDivider()
                CompactChoice(
                    title = l.t("Smooth motion", "Movimento suave", "Movimiento suave"),
                    subtitle = l.t("Interpolates 3D motion without changing fight physics.", "Interpola o 3D sem alterar a física da luta.", "Interpola el 3D sin cambiar la física."),
                    options = listOf("30" to 0, "60" to 1, "120" to 2, "240" to 3),
                    selected = r.smoothMotion.coerceIn(0, 3),
                ) {
                    val next = r.copy(smoothMotion = it, zeroFg = if (it > 0) 0 else r.zeroFg)
                    saveR(next)
                    activity.applyPreferredRefreshRate(next.smoothMotion > 0 || next.zeroFg >= 2)
                }

                if (!activity.isOnlineMatch()) {
                    CompactDivider()
                    val curFg = if (r.zeroFg in listOf(0, 2, 3, 4)) r.zeroFg else 0
                    CompactChoice(
                        title = "Frame Gen (ZeroFG)",
                        options = listOf(l.t("Off", "Off", "Off") to 0, "2x" to 2, "3x" to 3, "4x" to 4),
                        selected = curFg,
                        subtitle = l.t("Vulkan frame gen · offline only.", "Geração de quadros Vulkan · só offline.", "Generación de cuadros Vulkan · solo offline."),
                    ) {
                        val next = r.copy(zeroFg = it, smoothMotion = if (it > 0) 0 else r.smoothMotion)
                        saveR(next)
                        activity.applyPreferredRefreshRate(next.zeroFg >= 2 || next.smoothMotion > 0)
                    }
                }
            }

            CompactDivider()
            CompactChoice(
                title = l.t("Present mode", "Apresentação", "Presentación"),
                options = listOf(l.t("Auto", "Auto", "Auto") to 0, "FIFO" to 1, "Mailbox" to 2, "Immediate" to 3),
                selected = r.present.coerceIn(0, 3),
            ) { saveR(r.copy(present = it)) }

            CompactDivider()
            CompactSwitch(
                title = activity.getString(R.string.bt2_render_thread),
                subtitle = l.t("Draws GIF packets on a dedicated CPU thread.", "Desenha em thread separada (mais FPS).", "Dibuja en hilo separado (más FPS)."),
                checked = r.renderThread,
                restartLabel = l.restartLabel,
            ) { saveR(r.copy(renderThread = it)) }
        } else {
            CompactDivider()
            CompactChoice(
                title = l.t("Present mode", "Apresentação", "Presentación"),
                options = listOf(l.t("Auto", "Auto", "Auto") to 0, "FIFO" to 1, "Mailbox" to 2, "Immediate" to 3),
                selected = v.presentMode.coerceIn(0, 3),
            ) {
                saveV(v.copy(presentMode = it))
                Bt2Bridge.setPresentMode(it)
            }

            CompactDivider()
            CompactSwitch(title = activity.getString(R.string.bt2_set_light), checked = v.blendDemote) {
                val next = v.copy(blendDemote = it)
                saveV(next); Bt2Bridge.setGsHacks(next.hacks())
            }
            CompactDivider()
            CompactSwitch(title = activity.getString(R.string.bt2_set_unsynced), checked = v.unsyncedReadbacks) {
                val next = v.copy(unsyncedReadbacks = it)
                saveV(next); Bt2Bridge.setGsHacks(next.hacks())
            }
            CompactDivider()
            CompactSwitch(title = activity.getString(R.string.bt2_set_promote), checked = v.backbufferPromotion) {
                val next = v.copy(backbufferPromotion = it)
                saveV(next); Bt2Bridge.setGsHacks(next.hacks())
            }
            CompactDivider()
            CompactSwitch(
                title = activity.getString(R.string.bt2_patch_60),
                checked = v.sixtyFps,
                restartLabel = l.restartLabel,
            ) { saveV(v.copy(sixtyFps = it)) }
        }

        CompactDivider()
        CompactSwitch(
            title = activity.getString(R.string.bt2_low_lag),
            subtitle = activity.getString(R.string.bt2_low_lag_text),
            checked = v.lowInputLag,
            restartLabel = l.restartLabel,
        ) { saveV(v.copy(lowInputLag = it)) }
    }
}

@Composable
private fun Bt2EffectsTab(
    activity: Bt2GameActivity,
    l: OverlayLang,
    v: Bt2Settings.Values,
    r: Bt2Renderer.Values,
    saveV: (Bt2Settings.Values) -> Unit,
    saveR: (Bt2Renderer.Values) -> Unit,
) {
    CompactGroup(l.t("Visual Effects", "Efeitos Visuais", "Efectos Visuales")) {
        CompactNote(l.t("Disabling heavy effects boosts FPS on weak devices.", "Desligar efeitos pesados melhora o FPS em celulares fracos.", "Desactivar efectos pesados mejora los FPS."))
        if (r.bt3) {
            val fx = listOf(
                1 to l.t("Outline", "Contorno", "Contorno"),
                2 to l.t("See-through tint", "Tom através do cenário", "Tono tras escenario"),
                4 to l.t("Depth fog", "Névoa de distância", "Niebla de distancia"),
                8 to l.t("Glare & glow", "Brilho e reflexo", "Brillo y resplandor"),
                16 to l.t("Distance blur", "Desfoque de distância", "Desenfoque distancia"),
                32 to l.t("Motion blur", "Desfoque de movimento", "Desenfoque movimiento"),
            )
            fx.forEachIndexed { i, (bit, name) ->
                if (i > 0) CompactDivider()
                CompactSwitch(
                    title = name,
                    checked = (r.fxOff and bit) == 0,
                ) { on -> saveR(r.copy(fxOff = if (on) r.fxOff and bit.inv() else r.fxOff or bit)) }
            }
            CompactDivider()
            CompactSlider(
                title = l.t("Glow strength", "Intensidade do brilho", "Intensidad del brillo"),
                value = r.glow.coerceIn(0, 100),
                range = 0..100,
                step = 5,
                unit = "%",
            ) { saveR(r.copy(glow = it)) }
        } else {
            CompactSwitch(title = activity.getString(R.string.bt2_fx_screen), checked = v.screenEffects) {
                val next = v.copy(screenEffects = it)
                saveV(next); Bt2Bridge.setGsHacks(next.hacks())
            }
            CompactDivider()
            CompactSwitch(title = activity.getString(R.string.bt2_fx_fog), checked = v.fog) {
                val next = v.copy(fog = it)
                saveV(next); Bt2Bridge.setGsHacks(next.hacks())
            }
            CompactDivider()
            CompactSwitch(title = activity.getString(R.string.bt2_fx_mipmaps), checked = !v.noMipmaps) {
                val next = v.copy(noMipmaps = !it)
                saveV(next); Bt2Bridge.setGsHacks(next.hacks())
            }
        }
    }
}

@Composable
private fun Bt2AudioTab(
    activity: Bt2GameActivity,
    l: OverlayLang,
    v: Bt2Settings.Values,
    saveV: (Bt2Settings.Values) -> Unit,
) {
    CompactGroup(l.t("Volume", "Volume", "Volumen")) {
        CompactSlider(
            title = l.t("Master", "Geral", "General"),
            value = v.masterVolume.coerceIn(0, 100),
            range = 0..100,
            step = 5,
            unit = "%",
        ) {
            saveV(v.copy(masterVolume = it))
            Bt2Bridge.reloadSettings()
        }
        CompactDivider()
        CompactSlider(
            title = l.t("Music", "Música", "Música"),
            value = v.musicVolume.coerceIn(0, 100),
            range = 0..100,
            step = 5,
            unit = "%",
        ) {
            saveV(v.copy(musicVolume = it))
            Bt2Bridge.reloadSettings()
        }
        CompactDivider()
        CompactSlider(
            title = l.t("Effects", "Efeitos", "Efectos"),
            value = v.effectsVolume.coerceIn(0, 100),
            range = 0..100,
            step = 5,
            unit = "%",
        ) {
            saveV(v.copy(effectsVolume = it))
            Bt2Bridge.reloadSettings()
        }
        CompactDivider()
        CompactSlider(
            title = activity.getString(R.string.bt2_set_voices),
            value = v.voiceVolume.coerceIn(0, 100),
            range = 0..100,
            step = 5,
            unit = "%",
        ) {
            saveV(v.copy(voiceVolume = it))
            Bt2Bridge.reloadSettings()
        }
    }
}

@Composable
private fun Bt2ControlsTab(
    activity: Bt2GameActivity,
    l: OverlayLang,
    v: Bt2Settings.Values,
    saveV: (Bt2Settings.Values) -> Unit,
    onEditLayout: () -> Unit,
    onControls: () -> Unit,
    onOpenPadMapper: () -> Unit,
) {
    CompactGroup(l.t("On-screen Touch", "Controle na Tela", "Control en Pantalla")) {
        CompactAction(
            title = l.t("Edit layout", "Editar layout", "Editar diseño"),
            subtitle = l.t("Move and resize buttons live.", "Mova e redimensione os botões.", "Mueve y cambia el tamaño."),
            icon = Icons.Rounded.Tune,
            primary = true,
            onClick = onEditLayout,
        )
        CompactAction(
            title = l.t("Look & opacity", "Visual e transparência", "Aspecto y opacidad"),
            icon = Icons.Rounded.Dashboard,
            onClick = onControls,
        )
    }

    CompactGroup(l.t("Physical Gamepad (P1 / P2)", "Controle Físico (P1 / P2)", "Control Físico (P1 / P2)")) {
        CompactSwitch(
            title = activity.getString(R.string.bt2_second_controller),
            subtitle = activity.getString(R.string.bt2_second_controller_text),
            checked = v.secondController,
            restartLabel = l.restartLabel,
        ) { saveV(v.copy(secondController = it)) }
        CompactDivider()
        CompactAction(
            title = l.t("Remap P1/P2 & Hotkeys", "Mapear P1/P2 e Atalhos", "Mapear P1/P2 y Atajos"),
            subtitle = l.t("Configure 2-player local pads & quick shortcuts live.", "Configure 2 controles locais e hotkeys em tempo real.", "Configura 2 mandos locales y atajos en vivo."),
            icon = Icons.Rounded.Build,
            primary = true,
            onClick = onOpenPadMapper,
        )
    }
}

@Composable
private fun Bt2ExtrasTab(
    activity: Bt2GameActivity,
    l: OverlayLang,
    v: Bt2Settings.Values,
    saveV: (Bt2Settings.Values) -> Unit,
    unlockOn: Boolean,
    onToggleUnlock: (Boolean) -> Unit,
) {
    var toggled by remember { mutableStateOf(false) }
    CompactGroup(activity.getString(R.string.bt2_page_game)) {
        CompactSwitch(
            title = activity.getString(R.string.bt2_struggle_buttons),
            subtitle = activity.getString(R.string.bt2_struggle_buttons_text),
            checked = v.struggleButtons,
            restartLabel = l.restartLabel,
        ) { saveV(v.copy(struggleButtons = it)) }
        CompactDivider()
        CompactSwitch(
            title = activity.getString(R.string.bt2_fast_loading),
            subtitle = activity.getString(R.string.bt2_fast_loading_text),
            checked = v.fastLoading,
            restartLabel = l.restartLabel,
        ) { saveV(v.copy(fastLoading = it)) }
        CompactDivider()
        CompactSwitch(
            title = activity.getString(R.string.bt2_quick_start),
            subtitle = activity.getString(R.string.bt2_quick_start_text),
            checked = v.quickStart,
            restartLabel = l.restartLabel,
        ) { saveV(v.copy(quickStart = it)) }
    }

    CompactGroup(activity.getString(R.string.bt2_unlock_title)) {
        if (!Bt2Unlock.available(activity)) {
            CompactNote(activity.getString(R.string.bt2_unlock_missing))
        } else {
            CompactSwitch(
                title = activity.getString(R.string.bt2_unlock_title),
                subtitle = l.t("100% save card with all fighters.", "Save 100% com todos os lutadores.", "Partida 100% con todos los luchadores."),
                checked = unlockOn,
                restartLabel = l.restartLabel,
                onChange = {
                    onToggleUnlock(it)
                    toggled = true
                },
            )
            if (toggled) {
                CompactDivider()
                CompactAction(
                    title = l.t("Restart now to apply", "Reiniciar agora para aplicar", "Reiniciar ahora para aplicar"),
                    subtitle = l.t("Reloads BT2 with the selected save card.", "Recarrega o BT2 com o save selecionado.", "Recarga BT2 con la partida elegida."),
                    icon = Icons.Rounded.Refresh,
                    primary = true,
                    onClick = { activity.restartEngine(forMatch = false) },
                )
            }
        }
    }
}

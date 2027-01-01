// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.components

import android.view.InputDevice
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.slideOutVertically
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.focusable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.VolumeUp
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Gamepad
import androidx.compose.material.icons.rounded.MusicNote
import androidx.compose.material.icons.rounded.Remove
import androidx.compose.material3.FilterChip
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.Stable
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.composed
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.shadow
import androidx.compose.ui.focus.FocusDirection
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Shape
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.key.type
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.audio.LauncherAudio
import com.dfdx047.dragonrage.data.LauncherButtonLayout
import com.dfdx047.dragonrage.data.LauncherIconStyle
import com.dfdx047.dragonrage.data.LauncherInputMode
import com.dfdx047.dragonrage.data.UiPrefs
import com.dfdx047.dragonrage.data.UiState
import com.dfdx047.dragonrage.data.WelcomeAnimMode
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlin.math.roundToInt

/** High-level physical gamepad shortcuts dispatched across the entire launcher. */
enum class LauncherAction {
    PREV_TAB, NEXT_TAB, BACK, QUICK_PLAY, SWITCH_GAME,
    WELCOME_PREV, WELCOME_NEXT, WELCOME_CONFIRM,
    OPEN_STUDIO_HUB,
}

@Stable
class LauncherController {
    @Volatile var capturingGamepadBind: Boolean = false
    /** Optional sub-tab interceptor (e.g. inside Creation Studio so L1/R1 cycles Studio tabs cleanly). */
    @Volatile var subTabHandler: ((Int) -> Boolean)? = null
    var recentGamepad by mutableStateOf(hasPhysicalGamepad())
        private set
    var detectedStyle by mutableStateOf(detectGamepadStyle())
        private set

    private val _actions = MutableSharedFlow<LauncherAction>(extraBufferCapacity = 8)
    val actions: SharedFlow<LauncherAction> = _actions.asSharedFlow()

    fun onGamepadInput(device: InputDevice?) {
        recentGamepad = true
        device?.let { detectedStyle = classifyDevice(it) }
    }

    fun onTouchInput() {
        recentGamepad = false
    }

    fun refreshDevices() {
        detectedStyle = detectGamepadStyle()
        if (hasPhysicalGamepad()) recentGamepad = true
    }

    fun emit(action: LauncherAction) {
        _actions.tryEmit(action)
    }

    fun isGamepadUiVisible(mode: LauncherInputMode): Boolean = when (mode) {
        LauncherInputMode.GAMEPAD_ONLY -> true
        LauncherInputMode.TOUCH_ONLY -> false
        LauncherInputMode.AUTO -> recentGamepad
    }

    fun resolvedIconStyle(pref: LauncherIconStyle): LauncherIconStyle =
        if (pref == LauncherIconStyle.AUTO) detectedStyle else pref

    companion object {
        private fun isRealGamepadDevice(d: InputDevice): Boolean {
            if (d.id < 0) return false
            val hasPad = (d.sources and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
            val hasJoy = (d.sources and InputDevice.SOURCE_CLASS_JOYSTICK) != 0
            if (!hasPad && !hasJoy) return false
            val low = d.name?.lowercase().orEmpty()
            if (low.contains("consumer control") || low.contains("avrcp") ||
                low.contains("fingerprint") || low.contains("uinput-fpc") ||
                low.contains("gpio-keys") || low.contains("pwrkey") || low.contains("headset")
            ) {
                return d.motionRanges.any { (it.source and InputDevice.SOURCE_CLASS_JOYSTICK) != 0 }
            }
            return true
        }

        fun hasPhysicalGamepad(): Boolean = runCatching {
            InputDevice.getDeviceIds().any { id ->
                val d = InputDevice.getDevice(id) ?: return@any false
                isRealGamepadDevice(d)
            }
        }.getOrDefault(false)

        fun detectGamepadStyle(): LauncherIconStyle = runCatching {
            val dev = InputDevice.getDeviceIds().asList().mapNotNull { id -> InputDevice.getDevice(id) }
                .firstOrNull { isRealGamepadDevice(it) }
            if (dev != null) classifyDevice(dev) else LauncherIconStyle.XBOX
        }.getOrDefault(LauncherIconStyle.XBOX)

        private fun classifyDevice(d: InputDevice): LauncherIconStyle {
            val n = d.name.lowercase()
            return when {
                "dualshock" in n || "dualsense" in n || "wireless controller" in n && d.vendorId == 0x054C || "playstation" in n ->
                    LauncherIconStyle.PLAYSTATION
                "nintendo" in n || "pro controller" in n || "joy-con" in n || "switch" in n ->
                    LauncherIconStyle.NINTENDO
                else -> LauncherIconStyle.XBOX
            }
        }
    }
}

val LocalLauncherController = compositionLocalOf { LauncherController() }
val LocalLauncherUi = compositionLocalOf { UiState() }

data class ButtonGlyphs(val confirm: String, val back: String, val l1: String, val r1: String, val start: String, val select: String)

fun glyphsFor(style: LauncherIconStyle, layout: LauncherButtonLayout): ButtonGlyphs {
    val nint = layout == LauncherButtonLayout.NINTENDO
    return when (style) {
        LauncherIconStyle.PLAYSTATION -> ButtonGlyphs(
            confirm = if (nint) "○" else "✕",
            back = if (nint) "✕" else "○",
            l1 = "L1", r1 = "R1", start = "START", select = "SELECT",
        )
        LauncherIconStyle.NINTENDO -> ButtonGlyphs(
            confirm = if (nint) "A" else "B",
            back = if (nint) "B" else "A",
            l1 = "L", r1 = "R", start = "+", select = "-",
        )
        else -> ButtonGlyphs(
            confirm = if (nint) "B" else "A",
            back = if (nint) "A" else "B",
            l1 = "LB", r1 = "RB", start = "START", select = "BACK",
        )
    }
}

/** Subtle focus ring shown when navigating with a physical controller (completely invisible in touch mode). */
fun Modifier.gamepadFocusRing(
    shape: Shape = RoundedCornerShape(14.dp),
    color: Color? = null,
    playSfx: Boolean = true,
): Modifier = composed {
    val ctx = LocalContext.current
    val ctl = LocalLauncherController.current
    val ui = LocalLauncherUi.current
    val show = ctl.isGamepadUiVisible(ui.inputMode)
    val ringColor = color ?: MaterialTheme.colorScheme.primary
    var focused by remember { mutableStateOf(false) }
    this
        .onFocusChanged {
            if (it.isFocused && !focused && show && playSfx) {
                LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.MOVE)
            }
            focused = it.isFocused
        }
        .graphicsLayer {
            val s = if (focused && show) 1.018f else 1f
            scaleX = s
            scaleY = s
        }
        .then(
            if (focused && show) {
                Modifier
                    .border(2.dp, ringColor.copy(alpha = 0.92f), shape)
                    .background(ringColor.copy(alpha = 0.08f), shape)
            } else {
                Modifier
            },
        )
}

/**
 * Anti-Trap Slider for Touch + Physical Controller (Gamepad / D-Pad / Analog Stick):
 * - Left / Right adjusts the value cleanly step-by-step (with SFX feedback).
 * - Up / Down IMMEDIATELY releases focus to the neighbor above/below (NEVER traps focus!).
 * - Inner Material3 Slider has `canFocus = false` so touch dragging works smoothly while
 *   physical controller focus stays deterministic on the outer container.
 * - Labels wrap cleanly without ellipses or overlap even on 720x720 screens.
 */
@Composable
fun AntiTrapSlider(
    label: String,
    format: (Int) -> String,
    value: Int,
    range: IntRange,
    step: Int = 1,
    modifier: Modifier = Modifier,
    accent: Color = MaterialTheme.colorScheme.primary,
    onChange: (Int) -> Unit,
) {
    val ctx = LocalContext.current
    val focusManager = LocalFocusManager.current
    val clamped = value.coerceIn(range.first, range.last)
    var drag by remember(clamped) { mutableFloatStateOf(clamped.toFloat()) }
    val safeStep = step.coerceAtLeast(1)

    fun stepBy(delta: Int) {
        val next = (drag.roundToInt() + delta * safeStep).coerceIn(range.first, range.last)
        if (next != drag.roundToInt()) {
            drag = next.toFloat()
            LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.MOVE)
            onChange(next)
        }
    }

    Column(
        modifier = modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(12.dp))
            .gamepadFocusRing(RoundedCornerShape(12.dp), color = accent)
            .onPreviewKeyEvent { ev ->
                if (ev.type != KeyEventType.KeyDown) return@onPreviewKeyEvent false
                when (ev.key) {
                    Key.DirectionLeft -> {
                        stepBy(-1)
                        true
                    }
                    Key.DirectionRight -> {
                        stepBy(1)
                        true
                    }
                    Key.DirectionUp -> {
                        focusManager.moveFocus(FocusDirection.Up)
                        true
                    }
                    Key.DirectionDown -> {
                        focusManager.moveFocus(FocusDirection.Down)
                        true
                    }
                    else -> false
                }
            }
            .focusable()
            .padding(horizontal = 8.dp, vertical = 6.dp),
        verticalArrangement = Arrangement.spacedBy(2.dp),
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            Text(
                text = label,
                style = MaterialTheme.typography.bodyMedium,
                fontWeight = FontWeight.Medium,
                modifier = Modifier.weight(1f),
            )
            Box(
                Modifier
                    .clip(RoundedCornerShape(8.dp))
                    .background(accent.copy(alpha = 0.16f))
                    .padding(horizontal = 8.dp, vertical = 2.dp),
            ) {
                Text(
                    text = format(drag.roundToInt()),
                    style = MaterialTheme.typography.labelMedium,
                    fontWeight = FontWeight.Bold,
                    color = accent,
                )
            }
        }
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(4.dp),
        ) {
            IconButton(
                onClick = { stepBy(-1) },
                modifier = Modifier.size(30.dp).focusProperties { canFocus = false },
            ) {
                Icon(Icons.Rounded.Remove, contentDescription = "Diminuir $label", modifier = Modifier.size(16.dp), tint = MaterialTheme.colorScheme.onSurfaceVariant)
            }
            Slider(
                value = drag,
                onValueChange = { raw ->
                    val snapped = ((raw - range.first) / safeStep).roundToInt() * safeStep + range.first
                    drag = snapped.coerceIn(range.first, range.last).toFloat()
                },
                onValueChangeFinished = { onChange(drag.roundToInt().coerceIn(range.first, range.last)) },
                valueRange = range.first.toFloat()..range.last.toFloat(),
                steps = (((range.last - range.first) / safeStep) - 1).coerceAtLeast(0),
                modifier = Modifier.weight(1f).focusProperties { canFocus = false },
            )
            IconButton(
                onClick = { stepBy(1) },
                modifier = Modifier.size(30.dp).focusProperties { canFocus = false },
            ) {
                Icon(Icons.Rounded.Add, contentDescription = "Aumentar $label", modifier = Modifier.size(16.dp), tint = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
    }
}

/** Sleek floating frosted-glass controller HUD capsule (auto-hidden when touching screen or in Touch-Only mode). */
@Composable
fun GamepadHintBar(
    hints: List<Pair<String, String>>,
    modifier: Modifier = Modifier,
) {
    val ctl = LocalLauncherController.current
    val ui = LocalLauncherUi.current
    val visible = ctl.isGamepadUiVisible(ui.inputMode) && hints.isNotEmpty()
    AnimatedVisibility(
        visible = visible,
        enter = fadeIn() + slideInVertically { it / 2 },
        exit = fadeOut() + slideOutVertically { it / 2 },
        modifier = modifier,
    ) {
        val colors = MaterialTheme.colorScheme
        val pillShape = RoundedCornerShape(999.dp)
        val fillBrush = Brush.horizontalGradient(
            listOf(
                colors.surfaceContainerLowest.copy(alpha = 0.88f),
                colors.surfaceContainer.copy(alpha = 0.82f),
                colors.surfaceContainerLowest.copy(alpha = 0.88f),
            ),
        )
        val borderBrush = Brush.horizontalGradient(
            listOf(
                colors.primary.copy(alpha = 0.36f),
                colors.onSurface.copy(alpha = 0.15f),
                colors.primary.copy(alpha = 0.36f),
            ),
        )
        Row(
            Modifier
                .shadow(
                    elevation = 10.dp,
                    shape = pillShape,
                    ambientColor = Color.Black.copy(alpha = 0.55f),
                    spotColor = colors.primary.copy(alpha = 0.22f),
                )
                .clip(pillShape)
                .background(fillBrush, pillShape)
                .border(1.dp, borderBrush, pillShape)
                .horizontalScroll(rememberScrollState())
                .padding(horizontal = 14.dp, vertical = 6.dp),
            horizontalArrangement = Arrangement.spacedBy(10.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            hints.forEachIndexed { idx, (badge, label) ->
                if (idx > 0) {
                    Box(
                        Modifier
                            .width(1.dp)
                            .height(11.dp)
                            .background(colors.onSurface.copy(alpha = 0.13f)),
                    )
                }
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(6.dp),
                ) {
                    val isFaceBtn = badge.length == 1
                    if (isFaceBtn) {
                        Box(
                            Modifier
                                .size(20.dp)
                                .clip(CircleShape)
                                .background(colors.primary.copy(alpha = 0.18f))
                                .border(1.dp, colors.primary.copy(alpha = 0.60f), CircleShape),
                            contentAlignment = Alignment.Center,
                        ) {
                            Text(
                                badge,
                                color = colors.primary,
                                fontSize = 10.sp,
                                fontWeight = FontWeight.Bold,
                                maxLines = 1,
                            )
                        }
                    } else {
                        val capShape = RoundedCornerShape(6.dp)
                        Box(
                            Modifier
                                .defaultMinSize(minHeight = 20.dp)
                                .clip(capShape)
                                .background(colors.onSurface.copy(alpha = 0.08f))
                                .border(1.dp, colors.onSurface.copy(alpha = 0.22f), capShape)
                                .padding(horizontal = 6.dp, vertical = 2.dp),
                            contentAlignment = Alignment.Center,
                        ) {
                            Text(
                                badge,
                                color = colors.onSurface.copy(alpha = 0.92f),
                                fontSize = 9.5.sp,
                                fontWeight = FontWeight.SemiBold,
                                letterSpacing = 0.3.sp,
                                maxLines = 1,
                            )
                        }
                    }
                    Text(
                        label,
                        color = colors.onSurface.copy(alpha = 0.84f),
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Medium,
                        maxLines = 1,
                    )
                }
            }
        }
    }
}

/**
 * Shared Launcher Navigation & Audio customization card shown in Controls and Settings of ALL 3 games
 * (BT3, BT4, BT2). Lets the player pick Auto / Touch-Only / Gamepad-Only, customize buttons & shortcuts,
 * adjust subtle per-game BGM & UI SFX volumes, and configure the Welcome Screen animation.
 */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun LauncherExperienceSection(modifier: Modifier = Modifier) {
    val ctx = LocalContext.current
    val prefs = remember { UiPrefs.get(ctx) }
    val audio = remember { LauncherAudio.get(ctx) }
    val ui by prefs.state.collectAsStateWithLifecycle()
    val lang = ctx.resources.configuration.locales[0].language
    fun lt(en: String, pt: String, es: String) = when (lang) { "pt" -> pt; "es" -> es; else -> en }

    Column(modifier, verticalArrangement = Arrangement.spacedBy(16.dp)) {
        // 1. Launcher Controller & Input Mode customization
        SectionCard(
            title = lt("Launcher Navigation (Touch / Gamepad)", "Navegação da Launcher (Toque / Controle)", "Navegación del Launcher (Táctil / Control)"),
            icon = Icons.Rounded.Gamepad,
            accent = MaterialTheme.colorScheme.primary,
        ) {
            Text(
                lt(
                    "Choose whether menus adapt automatically when you use a controller, stay touch-only, or keep gamepad focus & button hints always visible.",
                    "Escolha se os menus alternam sozinhos ao usar um controle, ficam só no toque ou mantêm foco e dicas de controle sempre ativos.",
                    "Elige si los menús cambian automáticamente con el control, solo táctil o siempre con foco y guía de botones.",
                ),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                listOf(
                    LauncherInputMode.AUTO to lt("Automatic", "Automático", "Automático"),
                    LauncherInputMode.TOUCH_ONLY to lt("Touch only", "Só toque", "Solo táctil"),
                    LauncherInputMode.GAMEPAD_ONLY to lt("Controller only", "Só controle", "Solo control"),
                ).forEach { (mode, label) ->
                    FilterChip(
                        selected = ui.inputMode == mode,
                        onClick = { audio.playSfx(LauncherAudio.Sfx.TOGGLE); prefs.setInputMode(mode) },
                        label = { Text(label) },
                        modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                    )
                }
            }

            if (ui.inputMode != LauncherInputMode.TOUCH_ONLY) {
                HorizontalDivider()
                Text(lt("Confirm / Back buttons", "Botões Confirmar / Voltar", "Botones Confirmar / Volver"), style = MaterialTheme.typography.titleSmall)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    listOf(
                        LauncherButtonLayout.STANDARD to lt("Standard (A/✕ Confirm)", "Padrão (A/✕ Confirma)", "Estándar (A/✕ Confirma)"),
                        LauncherButtonLayout.NINTENDO to lt("Nintendo (B Confirm)", "Nintendo (B Confirma)", "Nintendo (B Confirma)"),
                    ).forEach { (lay, label) ->
                        FilterChip(
                            selected = ui.buttonLayout == lay,
                            onClick = { audio.playSfx(LauncherAudio.Sfx.TOGGLE); prefs.setButtonLayout(lay) },
                            label = { Text(label) },
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                        )
                    }
                }

                Text(lt("Hint bar symbols", "Símbolos das dicas", "Símbolos de ayuda"), style = MaterialTheme.typography.titleSmall)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    listOf(
                        LauncherIconStyle.AUTO to lt("Auto", "Auto", "Auto"),
                        LauncherIconStyle.PLAYSTATION to "PlayStation",
                        LauncherIconStyle.XBOX to "Xbox",
                        LauncherIconStyle.NINTENDO to "Nintendo",
                    ).forEach { (st, label) ->
                        FilterChip(
                            selected = ui.iconStyle == st,
                            onClick = { audio.playSfx(LauncherAudio.Sfx.TOGGLE); prefs.setIconStyle(st) },
                            label = { Text(label) },
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                        )
                    }
                }

                SimpleSwitchRow(
                    title = lt("Switch tabs with L1 / R1", "Trocar abas com L1 / R1", "Cambiar pestañas con L1 / R1"),
                    subtitle = lt("Quickly jump across Home, Graphics, Controls, Drivers and More.", "Alterna rapidamente entre Início, Gráficos, Controles, Drivers e Mais.", "Cambia rápido entre Inicio, Gráficos, Controles, Drivers y Más."),
                    checked = ui.shoulderTabs,
                ) { audio.playSfx(LauncherAudio.Sfx.TOGGLE); prefs.setShoulderTabs(it) }

                SimpleSwitchRow(
                    title = lt("Press START to launch game", "START abre o jogo direto", "START inicia el juego directo"),
                    subtitle = lt("From any game's Home page, press START to play immediately.", "Na aba Início do jogo, apertar START entra direto na partida.", "En Inicio, pulsar START inicia el juego al instante."),
                    checked = ui.startQuickPlay,
                ) { audio.playSfx(LauncherAudio.Sfx.TOGGLE); prefs.setStartQuickPlay(it) }

                SimpleSliderRow(
                    label = lt("Left stick deadzone (menus)", "Zona morta do analógico (menus)", "Zona muerta del stick (menús)"),
                    value = ui.stickDeadzone,
                    range = 15..65,
                    format = { "$it%" },
                ) { prefs.setStickDeadzone(it) }
            }
        }

        // 2. Launcher Ambient Music & Subtle SFX
        SectionCard(
            title = lt("Launcher Music & Sound Effects", "Música e Efeitos Sonoros da Launcher", "Música y Efectos del Launcher"),
            icon = Icons.Rounded.MusicNote,
            accent = MaterialTheme.colorScheme.secondary,
        ) {
            Text(
                lt(
                    "Subtle minimalist ambient music tailored to each Dragon Ball game (BT3, BT4, BT2) plus gentle UI sound effects. Automatically pauses when a game starts.",
                    "Música ambiente sutil e minimalista personalizada para cada jogo (BT3, BT4, BT2) e efeitos sonoros leves nos menus. Pausa sozinha ao iniciar o jogo.",
                    "Música ambiental sutil para cada juego (BT3, BT4, BT2) y efectos suaves en menús. Se pausa automáticamente al iniciar el juego.",
                ),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            SimpleSwitchRow(
                title = lt("Ambient launcher music", "Música ambiente da launcher", "Música ambiental del launcher"),
                subtitle = lt("Unique subtle theme for Welcome, BT3, BT4 and BT2.", "Tema próprio e sutil para Seleção, BT3, BT4 e BT2.", "Tema propio y sutil para Selección, BT3, BT4 y BT2."),
                checked = ui.musicEnabled,
            ) {
                audio.playSfx(LauncherAudio.Sfx.TOGGLE)
                prefs.setMusicEnabled(it)
            }
            if (ui.musicEnabled) {
                SimpleSliderRow(
                    label = lt("Music volume", "Volume da música", "Volumen de música"),
                    value = ui.musicVolume,
                    range = 5..100,
                    format = { "$it%" },
                ) { prefs.setMusicVolume(it) }
            }
            HorizontalDivider()
            SimpleSwitchRow(
                title = lt("Menu sound effects", "Efeitos sonoros dos menus", "Efectos de sonido de menús"),
                subtitle = lt("Soft feedback for navigation, buttons, tabs and launch.", "Retorno suave ao navegar, confirmar, voltar e abrir o jogo.", "Sonidos suaves al navegar, confirmar, volver e iniciar."),
                checked = ui.sfxEnabled,
            ) {
                prefs.setSfxEnabled(it)
                if (it) audio.playSfx(LauncherAudio.Sfx.CONFIRM)
            }
            if (ui.sfxEnabled) {
                SimpleSliderRow(
                    label = lt("Effects volume", "Volume dos efeitos", "Volumen de efectos"),
                    value = ui.sfxVolume,
                    range = 5..100,
                    format = { "$it%" },
                ) {
                    prefs.setSfxVolume(it)
                    audio.playSfx(LauncherAudio.Sfx.MOVE)
                }
            }
        }

        // 3. Opening animation mode (V3 default + rare V1/V2 events)
        SectionCard(
            title = lt("Game Selector Animation", "Animação de Abertura", "Animación de Apertura"),
            icon = Icons.Rounded.AutoAwesome,
            accent = MaterialTheme.colorScheme.tertiary,
        ) {
            Text(
                lt(
                    "Default uses the lightweight interactive diagonal cut (V3) with V1 and V2 appearing as rare surprise events.",
                    "O padrão usa o corte diagonal interativo leve (V3), com as variações 1 e 2 surgindo como evento raro.",
                    "Por defecto usa el corte diagonal interactivo ligero (V3), con V1 y V2 como eventos raros.",
                ),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                listOf(
                    WelcomeAnimMode.DEFAULT_WITH_RARE to lt("V3 + Rare events", "V3 + Evento raro", "V3 + Evento raro"),
                    WelcomeAnimMode.ALWAYS_V3 to lt("Always V3 (Light)", "Sempre V3 (Leve)", "Siempre V3 (Ligero)"),
                    WelcomeAnimMode.ALWAYS_V1 to lt("Always V1 (Anime)", "Sempre V1 (Anime)", "Siempre V1 (Anime)"),
                    WelcomeAnimMode.ALWAYS_V2 to lt("Always V2 (Cards)", "Sempre V2 (Cards)", "Siempre V2 (Cartas)"),
                ).forEach { (mode, label) ->
                    FilterChip(
                        selected = ui.welcomeAnim == mode,
                        onClick = { audio.playSfx(LauncherAudio.Sfx.TOGGLE); prefs.setWelcomeAnim(mode) },
                        label = { Text(label) },
                        modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                    )
                }
            }
        }
    }
}

@Composable
private fun SimpleSwitchRow(title: String, subtitle: String, checked: Boolean, onChange: (Boolean) -> Unit) {
    Row(
        Modifier.fillMaxWidth().padding(vertical = 2.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f).padding(end = 8.dp)) {
            Text(title, style = MaterialTheme.typography.bodyLarge)
            Text(subtitle, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        Switch(
            checked = checked,
            onCheckedChange = onChange,
            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(16.dp)),
        )
    }
}

@Composable
private fun SimpleSliderRow(label: String, value: Int, range: IntRange, format: (Int) -> String, onChange: (Int) -> Unit) {
    var drag by remember(value) { mutableFloatStateOf(value.toFloat()) }
    Column {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.AutoMirrored.Rounded.VolumeUp, null, Modifier.size(16.dp), tint = MaterialTheme.colorScheme.onSurfaceVariant)
            Spacer(Modifier.width(6.dp))
            Text(label, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(1f))
            Text(format(drag.roundToInt()), style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.primary)
        }
        Slider(
            value = drag,
            onValueChange = { drag = it },
            onValueChangeFinished = { onChange(drag.roundToInt()) },
            valueRange = range.first.toFloat()..range.last.toFloat(),
            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(12.dp)),
        )
    }
}

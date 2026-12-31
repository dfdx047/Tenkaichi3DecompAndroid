// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.screens

import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Gamepad
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material.icons.rounded.RestartAlt
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.FilterChip
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.Bt2ViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.Bt2Gamepad
import com.dfdx047.dragonrage.ui.components.HelpButton
import com.dfdx047.dragonrage.ui.components.LocalLauncherController
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.theme.Dbz
import kotlin.math.abs

/**
 * Unified physical gamepad mapper + hotkeys for ALL 3 GAMES (BT3, BT4decomp, and BT2).
 * Supports Player 1 & Player 2 local multiplayer (and P3/P4 for BT3/BT4 Tag Team),
 * game-specific PS2 control hints, presets (PS2/Xbox & Nintendo), deadzones, vibration,
 * and deterministic launcher/game hotkeys.
 */
object GamepadMap {
    const val UNBOUND = -1
    const val SOUTH = 0
    const val EAST = 1
    const val WEST = 2
    const val NORTH = 3
    const val BACK = 4
    const val GUIDE = 5
    const val START = 6
    const val LSTICK = 7
    const val RSTICK = 8
    const val LB = 9
    const val RB = 10
    const val DPAD_UP = 11
    const val DPAD_DOWN = 12
    const val DPAD_LEFT = 13
    const val DPAD_RIGHT = 14
    const val LT = 100
    const val RT = 101

    data class Action(
        val key: String,
        val en: String,
        val pt: String,
        val es: String,
        val bt2En: String,
        val bt2Pt: String,
        val bt2Es: String,
        val defaultCode: Int,
    ) {
        fun title(bt2: Boolean, lang: String): String = if (bt2) {
            when (lang) { "pt" -> bt2Pt; "es" -> bt2Es; else -> bt2En }
        } else {
            when (lang) { "pt" -> pt; "es" -> es; else -> en }
        }
    }

    val ACTIONS = listOf(
        Action("cross",
            "✕  Cross · Dash / Confirm", "✕  Cruz · Dash / Confirmar", "✕  Cruz · Dash / Confirmar",
            "✕  Cross · Dash / Jump", "✕  Cruz · Dash / Pulo", "✕  Cruz · Dash / Salto", SOUTH),
        Action("circle",
            "○  Circle · Guard / Vanish", "○  Círculo · Defesa / Esquiva", "○  Círculo · Defensa / Esquiva",
            "○  Circle · Guard / Deflect", "○  Círculo · Defesa / Rebatida", "○  Círculo · Defensa / Desvío", EAST),
        Action("square",
            "□  Square · Melee Attack", "□  Quadrado · Ataque físico", "□  Cuadrado · Ataque físico",
            "□  Square · Melee Attack", "□  Quadrado · Ataque físico", "□  Cuadrado · Ataque físico", WEST),
        Action("triangle",
            "△  Triangle · Ki Blast", "△  Triângulo · Rajada de Ki", "△  Triángulo · Ráfaga de Ki",
            "△  Triangle · Ki Blast", "△  Triângulo · Rajada de Ki", "△  Triángulo · Ráfaga de Ki", NORTH),
        Action("l1",
            "L1 · Lock-on / Step", "L1 · Travar mira / Passo", "L1 · Fijar mira / Paso",
            "L1 · Lock-on / Target", "L1 · Travar mira / Alvo", "L1 · Fijar objetivo", LB),
        Action("r1",
            "R1 · Ascend / Jump", "R1 · Subir / Pular", "R1 · Subir / Saltar",
            "R1 · Ascend / Z-Counter", "R1 · Subir / Z-Counter", "R1 · Subir / Z-Counter", RB),
        Action("l2",
            "L2 · Charge Ki / Specials", "L2 · Carregar Ki / Especiais", "L2 · Cargar Ki / Especiales",
            "L2 · Charge Ki / Aura", "L2 · Carregar Ki / Aura", "L2 · Cargar Ki / Aura", LT),
        Action("r2",
            "R2 · Descend", "R2 · Descer", "R2 · Bajar",
            "R2 · Descend / Switch", "R2 · Descer / Trocar", "R2 · Bajar / Cambiar", RT),
        Action("l3",
            "L3 · Switch / Tag (with L2)", "L3 · Trocar lutador (com L2)", "L3 · Cambiar luchador (con L2)",
            "L3 · Switch / Tag", "L3 · Trocar lutador / Tag", "L3 · Cambiar luchador / Tag", LSTICK),
        Action("r3",
            "R3 · Transform / Fusion", "R3 · Transformação / Fusão", "R3 · Transformación / Fusión",
            "R3 · Transform / Fusion", "R3 · Transformação / Fusão", "R3 · Transformación / Fusión", RSTICK),
        Action("up", "D-Pad ↑", "Direcional ↑", "Cruceta ↑", "D-Pad ↑", "Direcional ↑", "Cruceta ↑", DPAD_UP),
        Action("down", "D-Pad ↓", "Direcional ↓", "Cruceta ↓", "D-Pad ↓", "Direcional ↓", "Cruceta ↓", DPAD_DOWN),
        Action("left", "D-Pad ←", "Direcional ←", "Cruceta ←", "D-Pad ←", "Direcional ←", "Cruceta ←", DPAD_LEFT),
        Action("right", "D-Pad →", "Direcional →", "Cruceta →", "D-Pad →", "Direcional →", "Cruceta →", DPAD_RIGHT),
        Action("start",
            "START · Pause", "START · Pausa", "START · Pausa",
            "START · Pause", "START · Pausa", "START · Pausa", START),
        Action("select",
            "SELECT · Taunt / Menu", "SELECT · Provocar / Menu", "SELECT · Burla / Menú",
            "SELECT · Camera / Menu", "SELECT · Câmera / Menu", "SELECT · Cámara / Menú", BACK),
    )

    data class Hotkey(val key: String, val en: String, val pt: String, val es: String)

    val HOTKEYS = listOf(
        Hotkey("pad_overlay", "Open / Close Side Menu", "Abrir / Fechar menu lateral", "Abrir / Cerrar menú lateral"),
        Hotkey("hk_fps", "Toggle FPS Counter", "Alternar contador de FPS", "Alternar contador de FPS"),
        Hotkey("hk_fast", "Fast Forward (Offline)", "Acelerar jogo (Offline)", "Cámara rápida (Offline)"),
        Hotkey("hk_touch", "Show / Hide Touch Pad", "Mostrar / Ocultar controle na tela", "Mostrar / Ocultar control táctil"),
        Hotkey("hk_quit", "Quick Exit (Double-press)", "Sair rápido (2 toques)", "Salida rápida (2 toques)"),
    )

    val ALL_SOURCES = listOf(
        SOUTH, EAST, WEST, NORTH, LB, RB, LT, RT, LSTICK, RSTICK,
        DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT, START, BACK, GUIDE,
    )

    fun sourceName(code: Int): String = when (code) {
        UNBOUND -> "—"
        SOUTH -> "A / ✕ (South)"
        EAST -> "B / ○ (East)"
        WEST -> "X / □ (West)"
        NORTH -> "Y / △ (North)"
        BACK -> "Select / Back"
        GUIDE -> "Guide / Home"
        START -> "Start"
        LSTICK -> "L3 (Stick L)"
        RSTICK -> "R3 (Stick R)"
        LB -> "L1 / LB"
        RB -> "R1 / RB"
        DPAD_UP -> "D-Pad ↑"
        DPAD_DOWN -> "D-Pad ↓"
        DPAD_LEFT -> "D-Pad ←"
        DPAD_RIGHT -> "D-Pad →"
        LT -> "L2 / LT"
        RT -> "R2 / RT"
        else -> "Btn #$code"
    }

    fun fromKeyCode(keyCode: Int): Int? = when (keyCode) {
        KeyEvent.KEYCODE_BUTTON_A -> SOUTH
        KeyEvent.KEYCODE_BUTTON_B -> EAST
        KeyEvent.KEYCODE_BUTTON_X -> WEST
        KeyEvent.KEYCODE_BUTTON_Y -> NORTH
        KeyEvent.KEYCODE_BUTTON_L1 -> LB
        KeyEvent.KEYCODE_BUTTON_R1 -> RB
        KeyEvent.KEYCODE_BUTTON_L2 -> LT
        KeyEvent.KEYCODE_BUTTON_R2 -> RT
        KeyEvent.KEYCODE_BUTTON_THUMBL -> LSTICK
        KeyEvent.KEYCODE_BUTTON_THUMBR -> RSTICK
        KeyEvent.KEYCODE_BUTTON_START -> START
        KeyEvent.KEYCODE_BUTTON_SELECT -> BACK
        KeyEvent.KEYCODE_BUTTON_MODE -> GUIDE
        KeyEvent.KEYCODE_DPAD_UP -> DPAD_UP
        KeyEvent.KEYCODE_DPAD_DOWN -> DPAD_DOWN
        KeyEvent.KEYCODE_DPAD_LEFT -> DPAD_LEFT
        KeyEvent.KEYCODE_DPAD_RIGHT -> DPAD_RIGHT
        else -> null
    }

    fun fromMotion(ev: MotionEvent): Int? {
        if (ev.getAxisValue(MotionEvent.AXIS_LTRIGGER) > 0.5f || ev.getAxisValue(MotionEvent.AXIS_BRAKE) > 0.5f) return LT
        if (ev.getAxisValue(MotionEvent.AXIS_RTRIGGER) > 0.5f || ev.getAxisValue(MotionEvent.AXIS_GAS) > 0.5f) return RT
        val hx = ev.getAxisValue(MotionEvent.AXIS_HAT_X)
        val hy = ev.getAxisValue(MotionEvent.AXIS_HAT_Y)
        if (abs(hx) > 0.5f) return if (hx < 0f) DPAD_LEFT else DPAD_RIGHT
        if (abs(hy) > 0.5f) return if (hy < 0f) DPAD_UP else DPAD_DOWN
        return null
    }

    fun connectedPads(): List<String> {
        val raw = InputDevice.getDeviceIds().toList().mapNotNull { id ->
            val d = InputDevice.getDevice(id) ?: return@mapNotNull null
            if (d.isVirtual) return@mapNotNull null
            val src = d.sources
            val isPad = (src and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ||
                (src and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK
            if (!isPad) null else d.name.ifBlank { "Gamepad #$id" }
        }
        val totals = raw.groupingBy { it }.eachCount()
        val seen = HashMap<String, Int>()
        return raw.map { name ->
            if ((totals[name] ?: 0) > 1) {
                val n = (seen[name] ?: 0) + 1
                seen[name] = n
                "$name #$n"
            } else {
                name
            }
        }
    }
}

@Composable
fun PhysicalGamepadSection(vm: AppViewModel, engine: Map<String, Int>) {
    PhysicalGamepadCard(
        bt2 = false,
        maxPlayers = 4,
        get = { k, d -> engine[k] ?: d },
        set = { k, v -> vm.setting(k, v) },
    )
}

@Composable
fun Bt2PhysicalGamepadSection(vm: Bt2ViewModel) {
    val store = remember(vm.paths) { Bt2Gamepad(vm.paths) }
    var map by remember { mutableStateOf(store.loadMap()) }
    val s by vm.settings.collectAsStateWithLifecycle()
    PhysicalGamepadCard(
        bt2 = true,
        maxPlayers = 2,
        get = { k, d -> map[k] ?: d },
        set = { k, v ->
            store.set(k, v)
            map = map + (k to v)
        },
        extraContent = {
            HorizontalDivider()
            ToggleRow(
                stringResource(R.string.bt2_second_controller),
                stringResource(R.string.bt2_second_controller_text),
                s.secondController,
            ) { on -> vm.update { it.copy(secondController = on) } }
            ToggleRow(
                stringResource(R.string.bt2_struggle_buttons),
                stringResource(R.string.bt2_struggle_buttons_text),
                s.struggleButtons,
            ) { on -> vm.update { it.copy(struggleButtons = on) } }
        },
    )
}

@Composable
private fun PhysicalGamepadCard(
    bt2: Boolean,
    maxPlayers: Int,
    get: (String, Int) -> Int,
    set: (String, Int) -> Unit,
    extraContent: (@Composable () -> Unit)? = null,
) {
    var expanded by remember { mutableStateOf(false) }
    var pads by remember { mutableStateOf(GamepadMap.connectedPads()) }

    SectionCard(stringResource(R.string.pad_mapper_title), Icons.Rounded.Gamepad, accent = Dbz.SaiyanGold) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(
                    if (pads.isEmpty()) stringResource(R.string.pad_mapper_none)
                    else stringResource(R.string.pad_mapper_connected, pads.joinToString(", ")),
                    style = MaterialTheme.typography.bodySmall,
                    color = if (pads.isEmpty()) MaterialTheme.colorScheme.onSurfaceVariant else Dbz.ShenronGreen,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis,
                )
            }
            IconButton(onClick = { pads = GamepadMap.connectedPads() }) {
                Icon(Icons.Rounded.Refresh, stringResource(R.string.drivers_refresh), Modifier.size(20.dp))
            }
            HelpButton(stringResource(R.string.pad_mapper_title), stringResource(R.string.pad_mapper_help))
        }

        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
            FilledTonalButton(onClick = { expanded = !expanded }, modifier = Modifier.weight(1f)) {
                Icon(Icons.Rounded.Gamepad, null, Modifier.size(18.dp))
                Spacer(Modifier.width(8.dp))
                Text(stringResource(if (expanded) R.string.pad_mapper_hide else R.string.pad_mapper_open))
            }
        }

        if (expanded) {
            PhysicalGamepadBody(bt2 = bt2, maxPlayers = maxPlayers, get = get, set = set)
        }

        extraContent?.invoke()
    }
}

/**
 * Compact modal dialog for live in-game remapping of Player 1, Player 2 & Hotkeys
 * inside the minimalist side drawer (BT3, BT4, and BT2) — replaces the legacy ImGui Controls screen.
 */
@Composable
fun CompactGamepadDialog(
    bt2: Boolean,
    get: (String, Int) -> Int,
    set: (String, Int) -> Unit,
    onDismiss: () -> Unit,
) {
    val lang = LocalContext.current.resources.configuration.locales[0].language
    val title = when (lang) {
        "pt" -> "Controles Físicos (P1 / P2) & Atalhos"
        "es" -> "Controles Físicos (P1 / P2) y Atajos"
        else -> "Physical Gamepad (P1 / P2) & Hotkeys"
    }
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(title, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold) },
        text = {
            Column(
                modifier = Modifier.heightIn(max = 420.dp).verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                PhysicalGamepadBody(bt2 = bt2, maxPlayers = if (bt2) 2 else 4, get = get, set = set)
            }
        },
        confirmButton = {
            TextButton(onClick = onDismiss) { Text(stringResource(R.string.close)) }
        },
    )
}

@Composable
private fun PhysicalGamepadBody(
    bt2: Boolean,
    maxPlayers: Int,
    get: (String, Int) -> Int,
    set: (String, Int) -> Unit,
) {
    var player by remember { mutableIntStateOf(1) }
    var capturing by remember { mutableStateOf<Pair<String, String>?>(null) }
    var livePads by remember { mutableStateOf(GamepadMap.connectedPads()) }
    val lang = LocalContext.current.resources.configuration.locales[0].language
    fun lt(en: String, pt: String, es: String) = when (lang) { "pt" -> pt; "es" -> es; else -> en }
    fun settingKey(action: String) = "pad_p${player}_$action"

    // Local 2P assignment (BT3 / BTBR / BT4): Touch P1 + Pad P2 toggle & live P1/P2 physical device slots
    if (!bt2) {
        val touchP1PadP2 = get(com.dfdx047.dragonrage.data.EngineSettings.SECOND_CONTROLLER, 0) != 0
        ToggleRow(
            lt("Touch P1 + Controller as P2", "Touch P1 + Controle como P2", "Táctil P1 + Control como P2"),
            lt(
                "With 1 physical gamepad, P1 plays on touch and the gamepad controls P2. With 2 gamepads, both play natively.",
                "Com 1 controle físico, o P1 usa o Touch na tela e o controle comanda o P2. Com 2 controles, ambos jogam normalmente.",
                "Con 1 control físico, P1 usa el táctil y el control maneja a P2. Con 2 controles, ambos juegan normalmente.",
            ),
            touchP1PadP2,
        ) { on -> set(com.dfdx047.dragonrage.data.EngineSettings.SECOND_CONTROLLER, if (on) 1 else 0) }
        val slotKey = "padslot_p$player"
        val curSlot = get(slotKey, player - 1)
        val slotOptions = buildList {
            add(lt("Touch / None", "Touch / Nenhum", "Táctil / Ninguno") to -1)
            val count = maxOf(livePads.size, 2)
            for (idx in 0 until count) {
                val nm = livePads.getOrNull(idx)?.take(18) ?: lt("Pad #${idx + 1}", "Controle #${idx + 1}", "Control #${idx + 1}")
                add(nm to idx)
            }
        }
        Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth()) {
            Text(
                lt("P$player Device Slot", "Controle do P$player", "Control de P$player"),
                style = MaterialTheme.typography.labelLarge,
                color = MaterialTheme.colorScheme.primary,
                modifier = Modifier.weight(1f),
            )
            TextButton(onClick = { livePads = GamepadMap.connectedPads() }) {
                Text(lt("Refresh", "Atualizar", "Actualizar"), style = MaterialTheme.typography.labelSmall)
            }
        }
        ChipRow(options = slotOptions, selected = curSlot, onSelect = { chosen ->
            set(slotKey, chosen)
            if (chosen >= 0 && player in 1..2) {
                val otherKey = if (player == 1) "padslot_p2" else "padslot_p1"
                if (get(otherKey, if (player == 1) 1 else 0) == chosen) {
                    set(otherKey, if (chosen == 0) 1 else 0)
                }
            }
        })
        HorizontalDivider()
    }

    // Player selector: P1 & P2 local multiplayer (+ P3/P4 for BT3/BT4 Tag Team)
    val playerChips = (1..maxPlayers).map { "P$it" to it }
    ChipRow(options = playerChips, selected = player, onSelect = { player = it })
    Text(
        lt(
            "Connect 2 physical controllers (Bluetooth/USB) for local 2-player versus mode.",
            "Conecte 2 controles físicos (Bluetooth/USB) para jogar multiplayer local 2P.",
            "Conecta 2 controles físicos (Bluetooth/USB) para multijugador local 2P.",
        ),
        style = MaterialTheme.typography.bodySmall,
        color = MaterialTheme.colorScheme.onSurfaceVariant,
    )

    // Presets: PS2/Xbox standard & Nintendo face-button swap
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
        OutlinedButton(
            onClick = { GamepadMap.ACTIONS.forEach { a -> set(settingKey(a.key), a.defaultCode) } },
            modifier = Modifier.weight(1f),
        ) { Text("PS2 / Xbox", maxLines = 1, overflow = TextOverflow.Ellipsis) }
        OutlinedButton(
            onClick = {
                GamepadMap.ACTIONS.forEach { a ->
                    val code = when (a.key) {
                        "cross" -> GamepadMap.EAST
                        "circle" -> GamepadMap.SOUTH
                        "square" -> GamepadMap.NORTH
                        "triangle" -> GamepadMap.WEST
                        else -> a.defaultCode
                    }
                    set(settingKey(a.key), code)
                }
            },
            modifier = Modifier.weight(1f),
        ) { Text("Nintendo", maxLines = 1, overflow = TextOverflow.Ellipsis) }
    }

    HorizontalDivider()

    // All 16 PS2 buttons with game-specific localized hints (BT2 vs BT3/BT4)
    GamepadMap.ACTIONS.forEach { a ->
        val k = settingKey(a.key)
        val cur = get(k, a.defaultCode)
        val label = a.title(bt2, lang)
        BindRow(label = label, value = GamepadMap.sourceName(cur)) {
            capturing = k to label
        }
    }

    HorizontalDivider()

    // Deterministic Hotkeys (Menu, FPS, Fast Forward, Touch Toggle, Quick Exit)
    Text(
        lt("Hotkeys (Launcher & Game)", "Atalhos (Hotkeys do Jogo e Launcher)", "Atajos (Hotkeys del Juego y App)"),
        style = MaterialTheme.typography.titleSmall,
        fontWeight = FontWeight.Bold,
        color = MaterialTheme.colorScheme.primary,
    )
    Text(
        lt(
            "START + SELECT always opens the side menu. Bind optional single-button shortcuts below:",
            "START + SELECT sempre abre o menu lateral. Opcionalmente, defina botões únicos de atalho abaixo:",
            "START + SELECT siempre abre el menú lateral. Opcionalmente, asigna botones rápidos abajo:",
        ),
        style = MaterialTheme.typography.bodySmall,
        color = MaterialTheme.colorScheme.onSurfaceVariant,
    )
    GamepadMap.HOTKEYS.forEach { hk ->
        val label = lt(hk.en, hk.pt, hk.es)
        val cur = get(hk.key, GamepadMap.UNBOUND)
        BindRow(label = label, value = GamepadMap.sourceName(cur)) {
            capturing = hk.key to label
        }
    }

    HorizontalDivider()

    // Deadzones (default 10% radial deadzone so resting sticks output exact 0x80)
    val dzL = get("deadzone_p${player}_ls", 10).let { if (it < 0) 10 else it }
    StepSlider(
        label = stringResource(R.string.pad_mapper_dz_l),
        format = { "${it * 5}%" },
        value = (dzL / 5).coerceIn(0, 10),
        range = 0..10,
    ) { set("deadzone_p${player}_ls", it * 5) }

    if (!bt2) {
        val dzR = get("deadzone_p${player}_rs", 10).let { if (it < 0) 10 else it }
        StepSlider(
            label = stringResource(R.string.pad_mapper_dz_r),
            format = { "${it * 5}%" },
            value = (dzR / 5).coerceIn(0, 10),
            range = 0..10,
        ) { set("deadzone_p${player}_rs", it * 5) }

        val vibOn = get("vibration_p$player", 1) != 0
        val vibStr = get("vibration_p${player}_strength", 100)
        ToggleRow(
            stringResource(R.string.pad_mapper_vib),
            stringResource(R.string.pad_mapper_vib_text),
            vibOn,
        ) { set("vibration_p$player", if (it) 1 else 0) }
        if (vibOn) {
            StepSlider(
                label = stringResource(R.string.pad_mapper_vib_str),
                format = { "${it * 10}%" },
                value = (vibStr / 10).coerceIn(0, 10),
                range = 0..10,
            ) { set("vibration_p${player}_strength", it * 10) }
        }
    }

    OutlinedButton(
        onClick = {
            GamepadMap.ACTIONS.forEach { a -> set(settingKey(a.key), a.defaultCode) }
            set("deadzone_p${player}_ls", 10)
            if (!bt2) {
                set("deadzone_p${player}_rs", 10)
                set("vibration_p$player", 1)
                set("vibration_p${player}_strength", 100)
            }
            if (player == 1) {
                GamepadMap.HOTKEYS.forEach { hk -> set(hk.key, GamepadMap.UNBOUND) }
            }
        },
        modifier = Modifier.fillMaxWidth(),
    ) {
        Icon(Icons.Rounded.RestartAlt, null, Modifier.size(18.dp))
        Spacer(Modifier.width(6.dp))
        Text(stringResource(R.string.pad_mapper_reset, player))
    }

    capturing?.let { (key, label) ->
        CaptureButtonDialog(
            actionLabel = label,
            onPicked = { code ->
                set(key, code)
                capturing = null
            },
            onDismiss = { capturing = null },
        )
    }
}

@Composable
private fun BindRow(label: String, value: String, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth()
            .clip(MaterialTheme.shapes.small)
            .gamepadFocusRing(MaterialTheme.shapes.small)
            .background(MaterialTheme.colorScheme.surfaceContainerHigh.copy(alpha = 0.65f))
            .clickable(onClick = onClick)
            .padding(horizontal = 12.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(label, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Medium, modifier = Modifier.weight(1f))
        Spacer(Modifier.width(8.dp))
        Text(value, style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.primary)
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun CaptureButtonDialog(actionLabel: String, onPicked: (Int) -> Unit, onDismiss: () -> Unit) {
    val ctl = LocalLauncherController.current
    DisposableEffect(ctl) {
        ctl.capturingGamepadBind = true
        onDispose { ctl.capturingGamepadBind = false }
    }
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(actionLabel) },
        text = {
            Column(
                modifier = Modifier.verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                Text(stringResource(R.string.pad_mapper_press_prompt), style = MaterialTheme.typography.bodyMedium)
                AndroidView(
                    factory = { ctx ->
                        object : View(ctx) {
                            init {
                                isFocusable = true
                                isFocusableInTouchMode = true
                            }
                            override fun onKeyDown(keyCode: Int, event: KeyEvent?): Boolean {
                                val mapped = GamepadMap.fromKeyCode(keyCode) ?: return super.onKeyDown(keyCode, event)
                                onPicked(mapped)
                                return true
                            }
                            override fun onGenericMotionEvent(event: MotionEvent?): Boolean {
                                val mapped = event?.let { GamepadMap.fromMotion(it) } ?: return super.onGenericMotionEvent(event)
                                onPicked(mapped)
                                return true
                            }
                        }
                    },
                    update = { v -> v.post { v.requestFocus() } },
                    modifier = Modifier.fillMaxWidth().height(1.dp),
                )
                Text(stringResource(R.string.pad_mapper_manual_pick), style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    GamepadMap.ALL_SOURCES.forEach { code ->
                        FilterChip(
                            selected = false,
                            onClick = { onPicked(code) },
                            label = { Text(GamepadMap.sourceName(code), style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
            }
        },
        confirmButton = {
            TextButton(onClick = { onPicked(GamepadMap.UNBOUND) }) { Text(stringResource(R.string.pad_mapper_clear)) }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) { Text(stringResource(R.string.cancel)) }
        },
    )
}

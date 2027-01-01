// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.components

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.MyLocation
import androidx.compose.material.icons.rounded.Speed
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.data.PerfMeterConfig
import com.dfdx047.dragonrage.data.PerfMeterPrefs
import com.dfdx047.dragonrage.engine.CompactAction
import com.dfdx047.dragonrage.engine.CompactDivider
import com.dfdx047.dragonrage.engine.CompactNote
import com.dfdx047.dragonrage.engine.CompactSwitch
import com.dfdx047.dragonrage.engine.OverlayLang

/**
 * Shared global Performance / FPS HUD customizer for the Launcher settings pages (BT3, BT4, and BT2).
 * Every toggle writes to `<filesDir>/perf_meter.properties` so all 3 games & in-game overlays stay in sync.
 */
@Composable
fun LauncherPerfMeterCard(
    onMasterChanged: ((Boolean) -> Unit)? = null,
) {
    val context = LocalContext.current
    val store = remember(context) { PerfMeterPrefs.get(context) }
    LaunchedEffect(store) { store.reload() }
    val cfg by store.state.collectAsStateWithLifecycle()
    val l = remember { OverlayLang(context.resources.configuration.locales[0].language) }

    SectionCard(
        title = l.t("Performance Meter (Global)", "Medidor de Desempenho (Global)", "Medidor de Rendimiento (Global)"),
        icon = Icons.Rounded.Speed,
        accent = MaterialTheme.colorScheme.primary,
    ) {
        LauncherMeterRow(
            title = l.t("Show performance overlay", "Mostrar medidor na tela", "Mostrar medidor en pantalla"),
            subtitle = l.t(
                "Synced across BT3, BT4, and BT2 · follows launcher theme · drag anywhere in-game.",
                "Sincronizado no BT3, BT4 e BT2 · segue o tema da launcher · arraste para qualquer lado no jogo.",
                "Sincronizado en BT3, BT4 y BT2 · sigue el tema del launcher · arrastra a cualquier lado en el juego.",
            ),
            checked = cfg.enabled,
            onChecked = { on ->
                store.setEnabled(on)
                onMasterChanged?.invoke(on)
            },
        )

        if (cfg.enabled) {
            HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.35f))
            LauncherMeterRow(
                title = l.t("FPS & game speed", "FPS e velocidade (%)", "FPS y velocidad (%)"),
                subtitle = null,
                checked = cfg.showFps,
                onChecked = { on -> store.update { it.copy(showFps = on) } },
            )
            LauncherMeterRow(
                title = l.t("CPU usage (%)", "Uso da CPU (%)", "Uso de CPU (%)"),
                subtitle = null,
                checked = cfg.showCpu,
                onChecked = { on -> store.update { it.copy(showCpu = on) } },
            )
            LauncherMeterRow(
                title = l.t("CPU temperature (°C)", "Temperatura da CPU (°C)", "Temperatura de CPU (°C)"),
                subtitle = null,
                checked = cfg.showCpuTemp,
                onChecked = { on -> store.update { it.copy(showCpuTemp = on) } },
            )
            LauncherMeterRow(
                title = l.t("GPU usage (%)", "Uso da GPU (%)", "Uso de GPU (%)"),
                subtitle = null,
                checked = cfg.showGpu,
                onChecked = { on -> store.update { it.copy(showGpu = on) } },
            )
            LauncherMeterRow(
                title = l.t("GPU temperature (°C)", "Temperatura da GPU (°C)", "Temperatura de GPU (°C)"),
                subtitle = null,
                checked = cfg.showGpuTemp,
                onChecked = { on -> store.update { it.copy(showGpuTemp = on) } },
            )
            LauncherMeterRow(
                title = l.t("Battery level (%)", "Nível da bateria (%)", "Nivel de batería (%)"),
                subtitle = null,
                checked = cfg.showBattery,
                onChecked = { on -> store.update { it.copy(showBattery = on) } },
            )
            LauncherMeterRow(
                title = l.t("Battery temperature (°C)", "Temperatura da bateria (°C)", "Temperatura de batería (°C)"),
                subtitle = null,
                checked = cfg.showBatteryTemp,
                onChecked = { on -> store.update { it.copy(showBatteryTemp = on) } },
            )
            OutlinedButton(
                onClick = { store.resetPosition() },
                modifier = Modifier.padding(top = 4.dp),
            ) {
                Icon(Icons.Rounded.MyLocation, null, Modifier.padding(end = 6.dp))
                Text(l.t("Reset overlay position", "Resetar posição do medidor", "Restablecer posición"))
            }
        }
    }
}

@Composable
private fun LauncherMeterRow(
    title: String,
    subtitle: String?,
    checked: Boolean,
    onChecked: (Boolean) -> Unit,
) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .padding(vertical = 2.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Column(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(title, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Medium)
            if (subtitle != null) {
                Text(subtitle, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
        Switch(checked = checked, onCheckedChange = onChecked)
    }
}

/**
 * Compact in-game side-drawer section for customizing the global Performance Meter live
 * inside BT3, BT4, and BT2. Every change updates both the live overlay and the Launcher globally.
 */
@Composable
internal fun OverlayPerfMeterSection(
    l: OverlayLang,
    onChanged: (PerfMeterConfig) -> Unit,
) {
    val context = LocalContext.current
    val store = remember(context) { PerfMeterPrefs.get(context) }
    LaunchedEffect(store) { store.reload() }
    val cfg by store.state.collectAsStateWithLifecycle()

    fun apply(block: (PerfMeterConfig) -> PerfMeterConfig) {
        val next = store.update(block)
        onChanged(next)
    }

    CompactSwitch(
        title = l.t("Show performance overlay", "Mostrar medidor de desempenho", "Mostrar medidor de rendimiento"),
        subtitle = l.t(
            "Global (BT3/BT4/BT2) · drag anywhere on screen.",
            "Global (BT3/BT4/BT2) · arraste para qualquer canto.",
            "Global (BT3/BT4/BT2) · arrastra a cualquier lado.",
        ),
        checked = cfg.enabled,
    ) { on -> apply { it.copy(enabled = on) } }

    if (cfg.enabled) {
        CompactDivider()
        CompactSwitch(
            title = l.t("FPS & speed (%)", "FPS e velocidade (%)", "FPS y velocidad (%)"),
            checked = cfg.showFps,
        ) { on -> apply { it.copy(showFps = on) } }

        CompactDivider()
        CompactSwitch(
            title = l.t("CPU usage (%)", "Uso da CPU (%)", "Uso de CPU (%)"),
            checked = cfg.showCpu,
        ) { on -> apply { it.copy(showCpu = on) } }

        CompactDivider()
        CompactSwitch(
            title = l.t("CPU temperature (°C)", "Temperatura da CPU (°C)", "Temperatura de CPU (°C)"),
            checked = cfg.showCpuTemp,
        ) { on -> apply { it.copy(showCpuTemp = on) } }

        CompactDivider()
        CompactSwitch(
            title = l.t("GPU usage (%)", "Uso da GPU (%)", "Uso de GPU (%)"),
            checked = cfg.showGpu,
        ) { on -> apply { it.copy(showGpu = on) } }

        CompactDivider()
        CompactSwitch(
            title = l.t("GPU temperature (°C)", "Temperatura da GPU (°C)", "Temperatura de GPU (°C)"),
            checked = cfg.showGpuTemp,
        ) { on -> apply { it.copy(showGpuTemp = on) } }

        CompactDivider()
        CompactSwitch(
            title = l.t("Battery level (%)", "Nível da bateria (%)", "Nivel de batería (%)"),
            checked = cfg.showBattery,
        ) { on -> apply { it.copy(showBattery = on) } }

        CompactDivider()
        CompactSwitch(
            title = l.t("Battery temperature (°C)", "Temperatura da bateria (°C)", "Temperatura de batería (°C)"),
            checked = cfg.showBatteryTemp,
        ) { on -> apply { it.copy(showBatteryTemp = on) } }

        CompactDivider()
        CompactAction(
            title = l.t("Reset overlay position", "Resetar posição do medidor", "Restablecer posición"),
            icon = Icons.Rounded.MyLocation,
        ) {
            val next = store.resetPosition()
            onChanged(next)
        }
        CompactNote(
            l.t(
                "Changes apply instantly to the launcher and all 3 games.",
                "As alterações sincronizam na hora com a launcher e os 3 jogos.",
                "Los cambios se sincronizan al instante con el launcher y los 3 juegos.",
            )
        )
    }
}

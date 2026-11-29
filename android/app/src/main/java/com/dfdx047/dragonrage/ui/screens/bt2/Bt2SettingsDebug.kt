package com.dfdx047.dragonrage.ui.screens.bt2

import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.rememberScrollState
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.BugReport
import androidx.compose.material.icons.rounded.History
import androidx.compose.material.icons.rounded.HighQuality
import androidx.compose.material.icons.rounded.Save
import androidx.compose.material.icons.rounded.Speed
import androidx.compose.material.icons.rounded.SportsEsports
import androidx.compose.material.icons.rounded.VolumeUp
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.Bt2ViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.Bt2Renderer
import com.dfdx047.dragonrage.data.Bt2Settings
import com.dfdx047.dragonrage.data.GpuProfiles
import com.dfdx047.dragonrage.data.Renderer
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.screens.ChipRow
import com.dfdx047.dragonrage.ui.screens.StepSlider

/** BT2's settings (Bt2Settings) besides the graphics: its sound and gameplay options. */
@Composable
fun Bt2SettingsScreen(vm: Bt2ViewModel) {
    val s by vm.settings.collectAsStateWithLifecycle()
    Bt2Page(stringResource(R.string.nav_settings), stringResource(R.string.bt2_next_start)) {
        SectionCard(stringResource(R.string.bt2_set_sound), Icons.Rounded.VolumeUp, accent = MaterialTheme.colorScheme.secondary) {
            Volume(stringResource(R.string.bt2_set_master), s.masterVolume) { v -> vm.update { it.copy(masterVolume = v) } }
            Volume(stringResource(R.string.bt2_set_music), s.musicVolume) { v -> vm.update { it.copy(musicVolume = v) } }
            Volume(stringResource(R.string.bt2_set_effects), s.effectsVolume) { v -> vm.update { it.copy(effectsVolume = v) } }
            Volume(stringResource(R.string.bt2_set_voices), s.voiceVolume) { v -> vm.update { it.copy(voiceVolume = v) } }
        }
        SectionCard(stringResource(R.string.bt2_page_game), Icons.Rounded.SportsEsports) {
            SwitchRow(stringResource(R.string.bt2_fast_loading), stringResource(R.string.bt2_fast_loading_text), s.fastLoading) { on -> vm.update { it.copy(fastLoading = on) } }
            SwitchRow(stringResource(R.string.bt2_quick_start), stringResource(R.string.bt2_quick_start_text), s.quickStart) { on -> vm.update { it.copy(quickStart = on) } }
            SwitchRow(stringResource(R.string.bt2_low_lag), stringResource(R.string.bt2_low_lag_text), s.lowInputLag) { on -> vm.update { it.copy(lowInputLag = on) } }
        }
        com.dfdx047.dragonrage.ui.components.LauncherExperienceSection()
    }
}

/** BT2's graphics (Bt2Settings + Bt2Renderer): 1-tap GPU presets, picture, speed and effects. */
@Composable
fun Bt2GraphicsScreen(vm: Bt2ViewModel) {
    val s by vm.settings.collectAsStateWithLifecycle()
    val rv by vm.renderer.collectAsStateWithLifecycle()
    val gpu by vm.gpuName.collectAsStateWithLifecycle()
    val lang = LocalContext.current.resources.configuration.locales[0].language
    fun lt(en: String, pt: String, es: String) = when (lang) { "pt" -> pt; "es" -> es; else -> en }
    val activePreset = Bt2Renderer.activePreset(gpu, rv)

    Bt2Page(stringResource(R.string.nav_graphics), stringResource(R.string.bt2_next_start)) {
        SectionCard(stringResource(R.string.debug_gpu_opt), Icons.Rounded.AutoAwesome, accent = MaterialTheme.colorScheme.primary) {
            Text(
                lt(
                    "One-tap graphics profiles tuned automatically for your device. Power users can fine-tune everything below.",
                    "Perfis rápidos configurados automaticamente para o seu aparelho. Quem quiser pode ajustar cada detalhe abaixo.",
                    "Perfiles rápidos ajustados automáticamente para tu equipo. Puedes personalizar todo abajo.",
                ),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            ChipRow(
                options = listOf(
                    lt("Auto (Best)", "Auto (Ideal)", "Auto (Ideal)") to GpuProfiles.Preset.AUTO.ordinal,
                    lt("Ultra Light", "Ultra Leve", "Ultra Ligero") to GpuProfiles.Preset.ULTRA_LITE.ordinal,
                    lt("Balanced", "Equilibrado", "Equilibrado") to GpuProfiles.Preset.BALANCED.ordinal,
                    lt("Quality", "Qualidade", "Calidad") to GpuProfiles.Preset.QUALITY.ordinal,
                ),
                selected = activePreset,
                exact = true,
                showCheck = true,
                onSelect = { idx ->
                    vm.applyGraphicsPreset(GpuProfiles.Preset.entries[idx])
                },
            )
        }

        SectionCard(stringResource(R.string.bt2_set_picture), Icons.Rounded.HighQuality) {
            Text(stringResource(R.string.bt2_renderer), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.bt2_renderer_fast) to 1,
                    stringResource(R.string.bt2_renderer_exact) to 0,
                ),
                selected = if (rv.bt3) 1 else 0,
                exact = true,
                onSelect = { v -> vm.updateRenderer { it.copy(bt3 = v == 1) } },
            )
            Text(stringResource(R.string.bt2_renderer_text), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)

            if (rv.bt3) {
                Text(stringResource(R.string.resolution), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = Bt2Renderer.SCALES.map { Bt2Renderer.scaleLabel(it) to it },
                    selected = rv.scale4,
                    exact = true,
                    onSelect = { q -> vm.updateRenderer { it.copy(scale4 = q) } },
                )
                if (!rv.openGl) {
                    Text(stringResource(R.string.screen_filter), style = MaterialTheme.typography.titleSmall)
                    ChipRow(
                        options = listOf(
                            stringResource(R.string.filter_bilinear) to 0,
                            stringResource(R.string.filter_sharp) to 1,
                            "FXAA" to 2,
                            "AMD FSR 1" to 3,
                            "Snapdragon GSR" to 4,
                        ),
                        selected = rv.filter.coerceIn(0, 4),
                        exact = true,
                        onSelect = { f -> vm.updateRenderer { it.copy(filter = f) } },
                    )
                }
                Text(lt("2D filtering", "Filtro 2D", "Filtro 2D"), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(
                        lt("Sharp", "Nítido", "Nítido") to 0,
                        lt("Smooth", "Suave", "Suave") to 1,
                    ),
                    selected = if (rv.smooth2d) 1 else 0,
                    exact = true,
                    onSelect = { sm -> vm.updateRenderer { it.copy(smooth2d = sm == 1) } },
                )
                if (Renderer.isMali(gpu)) {
                    Text(stringResource(R.string.renderer), style = MaterialTheme.typography.titleSmall)
                    ChipRow(
                        options = listOf("Vulkan" to 0, "OpenGL ES" to 1),
                        selected = if (rv.openGl) 1 else 0,
                        exact = true,
                        onSelect = { gl -> vm.updateRenderer { it.copy(openGl = gl == 1) } },
                    )
                }
            } else {
                SwitchRow(stringResource(R.string.bt2_hd_outline), stringResource(R.string.bt2_hd_outline_text), s.hdOutline) { on -> vm.update { it.copy(hdOutline = on) } }
                SwitchRow(stringResource(R.string.bt2_light_dof), stringResource(R.string.bt2_light_dof_text), s.lightDepthOfField) { on -> vm.update { it.copy(lightDepthOfField = on) } }
                Text(stringResource(R.string.bt2_set_ss), style = MaterialTheme.typography.titleSmall)
                val steps = listOf(
                    stringResource(R.string.bt2_ss_1) to 1, stringResource(R.string.bt2_ss_2) to 2,
                    stringResource(R.string.bt2_ss_4) to 4, stringResource(R.string.bt2_ss_8) to 8,
                    stringResource(R.string.bt2_ss_16) to 16,
                )
                ChipRow(options = steps, selected = s.superSampling, exact = true) { n -> vm.update { it.copy(superSampling = n) } }
                Text(stringResource(R.string.bt2_set_ss_text), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                Text(stringResource(R.string.bt2_set_output), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = Bt2Settings.OUTPUT_SCALES.map { "$it%" to it },
                    selected = s.outputScale,
                    exact = true,
                ) { n -> vm.update { it.copy(outputScale = n) } }
                Text(stringResource(R.string.bt2_set_output_text), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                SwitchRow(stringResource(R.string.bt2_set_integer), stringResource(R.string.bt2_set_integer_text), s.integerScaling) { on -> vm.update { it.copy(integerScaling = on) } }
            }

            SwitchRow(stringResource(R.string.bt2_screen_fill), stringResource(R.string.bt2_screen_fill_text), s.screenFill) { on -> vm.update { it.copy(screenFill = on) } }
            SwitchRow(stringResource(R.string.bt2_patch_widescreen), null, s.widescreen) { on -> vm.update { it.copy(widescreen = on) } }
            SwitchRow(stringResource(R.string.bt2_set_fps), stringResource(R.string.bt2_set_fps_text), s.showFrameRate) { on -> vm.update { it.copy(showFrameRate = on) } }
        }

        SectionCard(stringResource(R.string.bt2_set_speed), Icons.Rounded.Speed, accent = MaterialTheme.colorScheme.tertiary) {
            if (rv.bt3) {
                SwitchRow(stringResource(R.string.frag_depth), stringResource(R.string.help_frag_depth), rv.preciseDepth) { on ->
                    vm.updateRenderer { it.copy(preciseDepth = on) }
                }
                if (!rv.openGl) {
                    Text(stringResource(R.string.fps60), style = MaterialTheme.typography.titleSmall)
                    ChipRow(
                        options = listOf(stringResource(R.string.off) to 0, "60" to 1, "120" to 2, "240" to 3),
                        selected = rv.smoothMotion.coerceIn(0, 3),
                        exact = true,
                    ) { m ->
                        vm.updateRenderer { it.copy(smoothMotion = m, zeroFg = if (m > 0) 0 else it.zeroFg) }
                    }
                    Text(stringResource(R.string.zerofg_title), style = MaterialTheme.typography.titleSmall)
                    ChipRow(
                        options = listOf(stringResource(R.string.off) to 0, "2x" to 2, "3x" to 3, "4x" to 4),
                        selected = if (rv.zeroFg in listOf(0, 2, 3, 4)) rv.zeroFg else 0,
                        exact = true,
                    ) { fg ->
                        vm.updateRenderer { it.copy(zeroFg = fg, smoothMotion = if (fg > 0) 0 else it.smoothMotion) }
                    }
                }
                Text(stringResource(R.string.bt2_set_present), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(stringResource(R.string.bt2_present_auto) to 0, "FIFO (VSync)" to 1, "Mailbox" to 2, "Immediate" to 3),
                    selected = rv.present.coerceIn(0, 3),
                    exact = true,
                ) { pm -> vm.updateRenderer { it.copy(present = pm) } }
                SwitchRow(stringResource(R.string.bt2_render_thread), null, rv.renderThread) { on ->
                    vm.updateRenderer { it.copy(renderThread = on) }
                }
            } else {
                Text(stringResource(R.string.bt2_set_present), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(stringResource(R.string.bt2_present_auto) to 0, "FIFO (VSync)" to 1, "Mailbox" to 2, "Immediate" to 3),
                    selected = s.presentMode.coerceIn(0, 3),
                    exact = true,
                ) { n -> vm.update { it.copy(presentMode = n) } }
                Text(stringResource(R.string.bt2_set_present_text), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                SwitchRow(stringResource(R.string.bt2_set_light), stringResource(R.string.bt2_set_light_text), s.blendDemote) { on -> vm.update { it.copy(blendDemote = on) } }
                SwitchRow(stringResource(R.string.bt2_set_nomip), stringResource(R.string.bt2_set_nomip_text), s.noMipmaps) { on -> vm.update { it.copy(noMipmaps = on) } }
                SwitchRow(stringResource(R.string.bt2_set_unsynced), stringResource(R.string.bt2_set_unsynced_text), s.unsyncedReadbacks) { on -> vm.update { it.copy(unsyncedReadbacks = on) } }
                SwitchRow(stringResource(R.string.bt2_set_promote), stringResource(R.string.bt2_set_promote_text), s.backbufferPromotion) { on -> vm.update { it.copy(backbufferPromotion = on) } }
                Text(stringResource(R.string.bt2_set_live), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                SwitchRow(stringResource(R.string.bt2_patch_60), stringResource(R.string.bt2_patch_60_text), s.sixtyFps) { on -> vm.update { it.copy(sixtyFps = on) } }
            }
        }

        SectionCard(stringResource(R.string.bt2_fx_title), Icons.Rounded.AutoAwesome, accent = MaterialTheme.colorScheme.primary) {
            if (rv.bt3) {
                listOf(
                    Triple(1, R.string.fx_outline, R.string.fx_outline_text),
                    Triple(2, R.string.fx_see, R.string.fx_see_text),
                    Triple(4, R.string.fx_depth, R.string.fx_depth_text),
                    Triple(8, R.string.fx_glow, R.string.fx_glow_text),
                    Triple(16, R.string.fx_blur, R.string.fx_blur_text),
                    Triple(32, R.string.fx_motion, R.string.fx_motion_text),
                ).forEach { (bit, title, sub) ->
                    SwitchRow(stringResource(title), stringResource(sub), (rv.fxOff and bit) == 0) { on ->
                        vm.updateRenderer { it.copy(fxOff = if (on) it.fxOff and bit.inv() else it.fxOff or bit) }
                    }
                }
                StepSlider(
                    label = stringResource(R.string.glow_strength),
                    format = { "${it * 5}%" },
                    value = (rv.glow / 5).coerceIn(0, 20),
                    range = 0..20,
                ) { step -> vm.updateRenderer { it.copy(glow = step * 5) } }
            } else {
                SwitchRow(stringResource(R.string.bt2_fx_screen), stringResource(R.string.bt2_fx_screen_text), s.screenEffects) { on -> vm.update { it.copy(screenEffects = on) } }
                SwitchRow(stringResource(R.string.bt2_fx_fog), stringResource(R.string.bt2_fx_fog_text), s.fog) { on -> vm.update { it.copy(fog = on) } }
                Text(stringResource(R.string.bt2_fx_note), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
    }
}

@Composable
private fun Volume(label: String, value: Int, onChange: (Int) -> Unit) {
    Column {
        Text("$label: $value%", style = MaterialTheme.typography.bodyMedium)
        Slider(value = value.toFloat(), onValueChange = { onChange(it.toInt()) }, valueRange = 0f..100f, steps = 19, modifier = Modifier.fillMaxWidth())
    }
}

/** The logs of BT2's runs: the last one's end, the kept ones, and a report for sending. */
@Composable
fun Bt2DebugScreen(vm: Bt2ViewModel) {
    val last by vm.lastRun.collectAsStateWithLifecycle()
    val runs by vm.runHistory.collectAsStateWithLifecycle()
    Bt2Page(stringResource(R.string.nav_debug), stringResource(R.string.bt2_debug_sub)) {
        FilledTonalButton(onClick = { vm.saveReport() }) {
            Icon(Icons.Rounded.Save, null); Text("  " + stringResource(R.string.bt2_debug_save))
        }
        SectionCard(stringResource(R.string.bt2_debug_last_run), Icons.Rounded.BugReport) {
            if (last.isEmpty()) {
                Text(stringResource(R.string.bt2_debug_no_run), style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            } else {
                Text(
                    last.joinToString("\n"), fontFamily = FontFamily.Monospace, fontSize = 11.sp, lineHeight = 14.sp,
                    modifier = Modifier.horizontalScroll(rememberScrollState()),
                )
            }
        }
        SectionCard(stringResource(R.string.bt2_debug_runs, runs.size), Icons.Rounded.History, accent = MaterialTheme.colorScheme.secondary) {
            runs.forEach { Text(it.name, style = MaterialTheme.typography.bodySmall) }
            Text(stringResource(R.string.bt2_debug_runs_where), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
}

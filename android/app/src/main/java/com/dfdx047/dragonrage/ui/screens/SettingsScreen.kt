package com.dfdx047.dragonrage.ui.screens

import android.os.Build
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Code
import androidx.compose.material.icons.rounded.Info
import androidx.compose.material.icons.rounded.Public
import androidx.compose.material.icons.rounded.SystemUpdate
import androidx.compose.material.icons.rounded.Palette
import androidx.compose.material.icons.rounded.Speed
import androidx.compose.material.icons.rounded.SportsEsports
import androidx.compose.material.icons.rounded.Tv
import androidx.compose.material.icons.automirrored.rounded.VolumeUp
import androidx.compose.material3.FilterChip
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.OutlinedButton
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.size
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.platform.LocalContext
import androidx.compose.material3.TextButton
import androidx.compose.material3.AlertDialog
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.LazyColumn
import com.dfdx047.dragonrage.data.REPO_URL
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import com.dfdx047.dragonrage.R
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.BuildConfig
import com.dfdx047.dragonrage.data.EngineSettings
import com.dfdx047.dragonrage.data.Renderer
import com.dfdx047.dragonrage.data.NetplayOptions
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.theme.Dbz
import com.dfdx047.dragonrage.ui.theme.ThemeMode
import kotlin.math.roundToInt

@Composable
fun SettingsScreen(vm: AppViewModel) {
    val s by vm.engineSettings.collectAsStateWithLifecycle()
    val ui by vm.uiState.collectAsStateWithLifecycle()
    val netplay by vm.netplayOptions.collectAsStateWithLifecycle()
    fun get(k: String, d: Int) = s[k] ?: d

    Column(
        Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 16.dp).padding(bottom = 24.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        ScreenTitle(stringResource(R.string.settings_title), stringResource(R.string.settings_sub))

        SectionCard(stringResource(R.string.video), Icons.Rounded.Tv) {
            val steps = EngineSettings.SCALE_STEPS
            val q = get(EngineSettings.SCALE4, 0).takeIf { it > 0 } ?: (get(EngineSettings.SCALE, EngineSettings.SCALE_DEFAULT) * 4)
            val at = steps.indices.minByOrNull { kotlin.math.abs(steps[it] - q) } ?: 4
            StepSlider(
                label = stringResource(R.string.resolution),
                format = { i -> steps[i].let { "${if (it % 4 == 0) (it / 4).toString() else (it / 4.0).toString()}x · ${128 * it}×${112 * it}" } },
                value = at, range = 0..steps.lastIndex,
                onChange = { i ->
                    vm.setting(EngineSettings.SCALE4, steps[i])
                    vm.setting(EngineSettings.SCALE, (steps[i] + 2) / 4)
                },
            )
            Text(
                stringResource(R.string.resolution_hint),
                style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            Text(stringResource(R.string.screen_filter), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.filter_bilinear) to 0, stringResource(R.string.filter_sharp) to 1, "FXAA" to 2,
                    "AMD FSR 1" to 3, "Snapdragon GSR" to 4,
                ),
                selected = get(EngineSettings.FILTER, 0),
                onSelect = { vm.setting(EngineSettings.FILTER, it) },
            )
            Text(
                stringResource(R.string.screen_filter_hint),
                style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            Text(stringResource(R.string.aspect), style = MaterialTheme.typography.titleSmall)
            if (false) { // (test build: BT4decomp takes BT3's settings; the old BT4 engine's aspect and 60 fps rows are not its)
                ChipRow(
                    options = listOf("16:9" to 0, "4:3" to 1, stringResource(R.string.aspect_screen) to 2),
                    selected = get(EngineSettings.BT4_ASPECT, 0),
                    onSelect = { vm.setting(EngineSettings.BT4_ASPECT, it) },
                )
                Text(
                    stringResource(R.string.bt4_aspect_hint),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
                ToggleRow(
                    stringResource(R.string.bt4_fps60),
                    stringResource(R.string.bt4_fps60_text) +
                        if (get(EngineSettings.BT4_FPS60_DROPPED, 0) != 0) "\n" + stringResource(R.string.bt4_fps60_dropped) else "",
                    get(EngineSettings.BT4_FPS60, 0) != 0,
                ) {
                    vm.setting(EngineSettings.BT4_FPS60, if (it) 1 else 0)
                    if (it) vm.setting(EngineSettings.BT4_FPS60_DROPPED, 0)
                }
            } else {
                ChipRow(
                    options = listOf(
                        stringResource(R.string.aspect_screen) to 0, "4:3" to 1333, "16:10" to 1600, "16:9" to 1778, "20:9" to 2222,
                        "21:9" to 2389, "32:9" to 3556,
                    ),
                    selected = get(EngineSettings.ASPECT, EngineSettings.ASPECT_DEFAULT),
                    onSelect = { vm.setting(EngineSettings.ASPECT, it) },
                )
                Text(
                    stringResource(R.string.aspect_hint),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
            Text(stringResource(R.string.orientation), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.orientation_landscape) to 0, stringResource(R.string.orientation_portrait) to 1,
                    stringResource(R.string.orientation_sensor) to 2,
                ),
                selected = get(EngineSettings.ORIENTATION, 0),
                onSelect = { vm.setting(EngineSettings.ORIENTATION, it) },
            )
            Text(
                stringResource(R.string.orientation_text),
                style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            ToggleRow(stringResource(R.string.show_fps), stringResource(R.string.show_fps_text), get(EngineSettings.METER, 0) != 0) {
                vm.setting(EngineSettings.METER, if (it) 1 else 0)
            }
        }

        SectionCard(stringResource(R.string.ps2_effects), Icons.Rounded.AutoAwesome, accent = Dbz.SaiyanGold) {
            val fxOff = get(EngineSettings.FX_OFF, 0)
            listOf(
                Triple(1, R.string.fx_outline, R.string.fx_outline_text),
                Triple(2, R.string.fx_see, R.string.fx_see_text),
                Triple(4, R.string.fx_depth, R.string.fx_depth_text),
                Triple(8, R.string.fx_glow, R.string.fx_glow_text),
                Triple(16, R.string.fx_blur, R.string.fx_blur_text),
            ).forEach { (bit, title, sub) ->
                ToggleRow(stringResource(title), stringResource(sub), fxOff and bit == 0) { on ->
                    vm.setting(EngineSettings.FX_OFF, if (on) fxOff and bit.inv() else fxOff or bit)
                }
            }
            val glow = get(EngineSettings.GLOW, EngineSettings.GLOW_DEFAULT)
            StepSlider(stringResource(R.string.glow_strength), { "${it * 10}%" }, glow / 10, 0..20) { vm.setting(EngineSettings.GLOW, it * 10) }
        }

        SectionCard(stringResource(R.string.audio), Icons.AutoMirrored.Rounded.VolumeUp, accent = Dbz.ShenronGreen) {
            val music = get(EngineSettings.MUSIC, 100)
            StepSlider(stringResource(R.string.music), { "${it * 10}%" }, music / 10, 0..20) { vm.setting(EngineSettings.MUSIC, it * 10) }
            val fx = get(EngineSettings.EFFECTS, 100)
            StepSlider(stringResource(R.string.sfx), { "${it * 10}%" }, fx / 10, 0..20) { vm.setting(EngineSettings.EFFECTS, it * 10) }
        }

        if (vm.game == com.dfdx047.dragonrage.data.Game.BT3) { // (online: the BT3 engine's)
            SectionCard(stringResource(R.string.online_server_title), Icons.Rounded.Public, accent = MaterialTheme.colorScheme.secondary) {
                val netMode = get(com.dfdx047.dragonrage.data.OnlineStatus.MODE, 0).coerceIn(0, 1)
                Text(stringResource(R.string.online_mode_title), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(stringResource(R.string.online_mode_dragon) to 0, stringResource(R.string.online_mode_pc) to 1),
                    selected = netMode,
                    onSelect = { vm.setNetMode(it) },
                )
                Text(stringResource(R.string.online_mode_text), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                HorizontalDivider()
                Text(stringResource(R.string.netplay_delay), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(stringResource(R.string.netplay_auto) to NetplayOptions.AUTO, stringResource(R.string.off) to NetplayOptions.OFF) +
                        (0..8).map { "$it" to it },
                    selected = netplay.delay,
                    onSelect = { vm.setNetplayOptions(netplay.copy(delay = it)) },
                )
                Text(stringResource(R.string.netplay_delay_hint), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                Text(stringResource(R.string.netplay_rollback), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(stringResource(R.string.off) to 0) + listOf(2, 4, 6, 8).map { "$it" to it },
                    selected = netplay.rollback,
                    onSelect = { vm.setNetplayOptions(netplay.copy(rollback = it)) },
                )
                Text(stringResource(R.string.netplay_rollback_hint), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }

        SectionCard(stringResource(R.string.performance), Icons.Rounded.Speed, accent = MaterialTheme.colorScheme.secondary) {
            val gpu by vm.gpuName.collectAsStateWithLifecycle()
            val choice = get(EngineSettings.RENDERER, Renderer.AUTO).coerceIn(0, 2)
            Text(stringResource(R.string.renderer), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.renderer_auto) to Renderer.AUTO, "Vulkan" to Renderer.VULKAN, "OpenGL ES" to Renderer.OPENGL,
                ),
                selected = choice,
                onSelect = { vm.setRenderer(it) },
            )
            val picks = if (Renderer.gpuApi(choice, gpu) == 1) "OpenGL ES" else "Vulkan"
            Text(
                stringResource(R.string.renderer_now, gpu.ifEmpty { "?" }, picks),
                style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            if (vm.game == com.dfdx047.dragonrage.data.Game.BT4 && EngineSettings.hasArmsx2Renderer(androidx.compose.ui.platform.LocalContext.current)) {
                Text(stringResource(R.string.bt4_renderer), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(stringResource(R.string.bt4_renderer_armsx2) to 1, stringResource(R.string.bt4_renderer_dr) to 0) +
                        (if (EngineSettings.hasNominumRenderer(androidx.compose.ui.platform.LocalContext.current)) listOf(stringResource(R.string.bt4_renderer_nominum) to 2) else emptyList()),
                    selected = vm.bt4Renderer(),
                    onSelect = { vm.setting(EngineSettings.BT4_RENDERER, it) },
                )
                Text(
                    stringResource(R.string.bt4_renderer_text),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
            if (choice == Renderer.OPENGL && Renderer.isMali(gpu)) {
                Text(
                    stringResource(R.string.renderer_mali_gl),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.error,
                )
            }
            Text(
                stringResource(R.string.renderer_text),
                style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            ToggleRow(stringResource(R.string.frag_depth), stringResource(R.string.frag_depth_text), get(EngineSettings.FRAG_DEPTH, 1) != 0) {
                vm.setting(EngineSettings.FRAG_DEPTH, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.astc), stringResource(R.string.astc_text), get(EngineSettings.ASTC, 0) != 0) {
                vm.setting(EngineSettings.ASTC, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.frame_skip), stringResource(R.string.frame_skip_text), get(EngineSettings.FRAME_SKIP, 1) != 0) {
                vm.setting(EngineSettings.FRAME_SKIP, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.lite), stringResource(R.string.lite_text), get(EngineSettings.LITE, 0) != 0) {
                vm.setLite(it)
            }
            run { // (smooth motion: BT3's engine, and BT4decomp's)
                Text(stringResource(R.string.fps60), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(stringResource(R.string.off) to 0, "60" to 1, "120" to 2),
                    selected = get(EngineSettings.INTERP, 0).coerceIn(0, 2),
                    onSelect = { vm.setting(EngineSettings.INTERP, it) },
                )
                Text(
                    stringResource(R.string.fps60_text),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
            ToggleRow(stringResource(R.string.tag_lite), stringResource(R.string.tag_lite_text), get(EngineSettings.TAG_LITE, 0) != 0) {
                vm.setting(EngineSettings.TAG_LITE, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.adpf), stringResource(R.string.adpf_text), get(EngineSettings.ADPF, 1) != 0) {
                vm.setting(EngineSettings.ADPF, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.sustained), stringResource(R.string.sustained_text), get(EngineSettings.SUSTAINED, 0) != 0) {
                vm.setting(EngineSettings.SUSTAINED, if (it) 1 else 0)
            }
            Text(stringResource(R.string.present_mode), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.present_auto) to 0, "FIFO (VSync)" to 1, "Mailbox" to 2, "Immediate" to 3,
                ),
                selected = get(EngineSettings.PRESENT, 0).coerceIn(0, 3),
                onSelect = { vm.setting(EngineSettings.PRESENT, it) },
            )
            Text(
                stringResource(R.string.present_mode_text),
                style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }


        if (vm.game == com.dfdx047.dragonrage.data.Game.BT3 || vm.game == com.dfdx047.dragonrage.data.Game.BT4) { // (the new select: BT3 and the Tag Team; BT4's own, select_classic in its bt4/ settings)
            SectionCard(stringResource(R.string.select_style), Icons.Rounded.AutoAwesome, accent = Dbz.SaiyanGold) {
                val bt4 = vm.game == com.dfdx047.dragonrage.data.Game.BT4
                SelectStylePicker(get(EngineSettings.SELECT_CLASSIC, 0) != 0, { vm.setting(EngineSettings.SELECT_CLASSIC, if (it) 1 else 0) }, bt4 = bt4)
                Text(
                    stringResource(if (bt4) R.string.select_style_text_bt4 else R.string.select_style_text),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
                if (!bt4) {
                    HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.5f))
                    ToggleRow(
                        stringResource(R.string.stage_select_new),
                        stringResource(R.string.stage_select_new_text),
                        get(EngineSettings.STAGE_SELECT_CLASSIC, 0) == 0,
                    ) {
                        vm.setting(EngineSettings.STAGE_SELECT_CLASSIC, if (it) 0 else 1)
                    }
                }
            }
        }
        SectionCard(stringResource(R.string.appearance), Icons.Rounded.Palette, accent = MaterialTheme.colorScheme.tertiary) {
            Text(stringResource(R.string.theme), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(stringResource(R.string.theme_dark) to ThemeMode.DARK.ordinal, stringResource(R.string.theme_light) to ThemeMode.LIGHT.ordinal, stringResource(R.string.theme_system) to ThemeMode.SYSTEM.ordinal),
                selected = ui.theme.ordinal,
                onSelect = { vm.setTheme(ThemeMode.entries[it]) },
            )
            if (vm.canPickLanguage) {
                Text(stringResource(R.string.language), style = MaterialTheme.typography.titleSmall)
                var lang by remember { mutableStateOf(vm.language()) }
                val langs = listOf("", "en", "pt", "es")
                ChipRow(
                    options = listOf(stringResource(R.string.lang_system) to 0, "English" to 1, "Português" to 2, "Español" to 3),
                    selected = langs.indexOfFirst { it.isNotEmpty() && lang.startsWith(it) }.coerceAtLeast(0),
                    onSelect = { lang = langs[it]; vm.setLanguage(langs[it]) },
                )
            }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                ToggleRow(stringResource(R.string.material_you), stringResource(R.string.material_you_text), ui.dynamicColor) {
                    vm.setDynamicColor(it)
                }
            }
        }

        SectionCard(stringResource(R.string.about), Icons.Rounded.Info, accent = MaterialTheme.colorScheme.outline) {
            Text("Dragon Rage ${BuildConfig.VERSION_NAME}", style = MaterialTheme.typography.titleSmall)
            Text(stringResource(R.string.about_author), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            Text(
                stringResource(R.string.about_text),
                style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            Text(stringResource(R.string.about_team), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            val uri = LocalUriHandler.current
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedButton(onClick = { runCatching { uri.openUri(REPO_URL) } }) {
                    Icon(Icons.Rounded.Code, null, Modifier.size(18.dp))
                    Spacer(Modifier.size(6.dp))
                    Text(stringResource(R.string.github_repo))
                }
                OutlinedButton(onClick = { vm.checkForUpdate(manual = true) }) {
                    Icon(Icons.Rounded.SystemUpdate, null, Modifier.size(18.dp))
                    Spacer(Modifier.size(6.dp))
                    Text(stringResource(R.string.check_updates))
                }
            }
            var licences by remember { mutableStateOf<List<String>?>(null) }
            val context = LocalContext.current
            TextButton(onClick = {
                licences = runCatching { context.assets.open("licenses.txt").bufferedReader().readLines() }.getOrDefault(emptyList())
            }) { Text(stringResource(R.string.licences)) }
            licences?.let { lines ->
                AlertDialog(
                    onDismissRequest = { licences = null },
                    title = { Text(stringResource(R.string.licences)) },
                    text = {
                        LazyColumn { items(lines) { Text(it, style = MaterialTheme.typography.bodySmall) } }
                    },
                    confirmButton = { TextButton(onClick = { licences = null }) { Text(stringResource(R.string.close)) } },
                )
            }
            HorizontalDivider()
            Text(stringResource(R.string.game_folder), style = MaterialTheme.typography.titleSmall)
            Text(vm.paths.root.path, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
}

@Composable
internal fun ToggleRow(title: String, subtitle: String, checked: Boolean, enabled: Boolean = true, onChange: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f).padding(end = 12.dp)) {
            Text(title, style = MaterialTheme.typography.bodyLarge)
            Text(subtitle, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        Switch(checked = checked, onCheckedChange = onChange, enabled = enabled)
    }
}

/** A slider over whole steps that writes only when the finger lifts. */
@Composable
internal fun StepSlider(label: String, format: (Int) -> String, value: Int, range: IntRange, onChange: (Int) -> Unit) {
    var drag by remember(value) { mutableFloatStateOf(value.toFloat()) }
    Column {
        Row {
            Text(label, style = MaterialTheme.typography.bodyLarge, modifier = Modifier.weight(1f))
            Text(
                format(drag.roundToInt()),
                style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.primary,
            )
        }
        Slider(
            value = drag,
            onValueChange = { drag = it },
            onValueChangeFinished = { onChange(drag.roundToInt()) },
            valueRange = range.first.toFloat()..range.last.toFloat(),
            steps = (range.last - range.first - 1).coerceAtLeast(0),
        )
    }
}

@Composable
internal fun ChipRow(options: List<Pair<String, Int>>, selected: Int, onSelect: (Int) -> Unit) {
    // the nearest option counts as selected (an aspect written by the engine may be in between)
    val best = options.minByOrNull { kotlin.math.abs(it.second - selected) }?.second
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth().horizontalScroll(rememberScrollState())) {
        options.forEach { (label, v) ->
            FilterChip(selected = v == best, onClick = { onSelect(v) }, label = { Text(label) })
        }
    }
}

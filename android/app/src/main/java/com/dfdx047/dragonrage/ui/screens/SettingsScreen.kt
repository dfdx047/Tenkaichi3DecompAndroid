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
import androidx.compose.material.icons.rounded.Check
import androidx.compose.material.icons.rounded.Code
import androidx.compose.material.icons.rounded.Info
import androidx.compose.material.icons.rounded.Public
import androidx.compose.material.icons.rounded.SystemUpdate
import androidx.compose.material.icons.rounded.Palette
import androidx.compose.material.icons.rounded.Speed
import androidx.compose.material.icons.rounded.Tv
import androidx.compose.material.icons.rounded.Videocam
import androidx.compose.material.icons.automirrored.rounded.VolumeUp
import androidx.compose.material3.FilterChip
import androidx.compose.material3.FilterChipDefaults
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
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.GpuBenchmark
import com.dfdx047.dragonrage.data.GpuProfiles
import androidx.compose.runtime.rememberCoroutineScope
import kotlinx.coroutines.launch
import androidx.compose.material3.Button
import androidx.compose.material3.CircularProgressIndicator
import com.dfdx047.dragonrage.data.Renderer
import com.dfdx047.dragonrage.data.NetplayOptions
import com.dfdx047.dragonrage.audio.LauncherAudio
import com.dfdx047.dragonrage.ui.components.HelpButton
import com.dfdx047.dragonrage.ui.components.Hint
import com.dfdx047.dragonrage.ui.components.LauncherExperienceSection
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.components.shortCaption
import com.dfdx047.dragonrage.ui.theme.Dbz
import com.dfdx047.dragonrage.ui.theme.ThemeMode
import kotlin.math.roundToInt

/**
 * Graphics (a page of the bottom bar since 1.1): the picture, the PS2's effects and the speed options, for BT3 and BT4
 * (BT4decomp reads the same settings). What is BT3's alone (its Tag Team's light graphics) is left out of BT4's.
 */
@Composable
fun GraphicsScreen(vm: AppViewModel) {
    val s by vm.engineSettings.collectAsStateWithLifecycle()
    val gpu by vm.gpuName.collectAsStateWithLifecycle()
    fun get(k: String, d: Int) = s[k] ?: d
    val bt3 = vm.game == Game.BT3
    val activePreset = GpuProfiles.activePreset(gpu, s)

    Column(
        Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 16.dp).padding(bottom = 24.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        ScreenTitle(stringResource(R.string.nav_graphics), stringResource(R.string.graphics_sub))

        SectionCard(stringResource(R.string.debug_gpu_opt), Icons.Rounded.AutoAwesome, accent = Dbz.SaiyanGold) {
            val lang = androidx.compose.ui.platform.LocalContext.current.resources.configuration.locales[0].language
            fun lt(en: String, pt: String, es: String) = when (lang) { "pt" -> pt; "es" -> es; else -> en }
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
                    lt("Auto (Best)", "Auto (Ideal)", "Auto (Ideal)") to 0,
                    lt("60 FPS Low-End", "60 FPS Low-End", "60 FPS Gama Baja") to 4,
                    lt("Ultra Light", "Ultra Leve", "Ultra Ligero") to 1,
                    lt("Balanced", "Equilibrado", "Equilibrado") to 2,
                    lt("Quality", "Qualidade", "Calidad") to 3,
                ),
                selected = activePreset,
                exact = true,
                showCheck = true,
                onSelect = { idx ->
                    val preset = when (idx) {
                        1 -> GpuProfiles.Preset.ULTRA_LITE
                        2 -> GpuProfiles.Preset.BALANCED
                        3 -> GpuProfiles.Preset.QUALITY
                        4 -> GpuProfiles.Preset.LOW_END_60
                        else -> GpuProfiles.Preset.AUTO
                    }
                    vm.applyGraphicsPreset(preset)
                },
            )
            HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.5f))
            val benchScope = rememberCoroutineScope()
            var benchRunning by remember { mutableStateOf(false) }
            var benchResult by remember { mutableStateOf<GpuBenchmark.Result?>(null) }
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                OutlinedButton(
                    enabled = !benchRunning,
                    onClick = {
                        benchRunning = true
                        benchScope.launch {
                            benchResult = GpuBenchmark.run(gpu)
                            benchRunning = false
                        }
                    },
                    modifier = Modifier.gamepadFocusRing(),
                ) {
                    if (benchRunning) {
                        CircularProgressIndicator(modifier = Modifier.size(16.dp), strokeWidth = 2.dp)
                        Spacer(Modifier.size(8.dp))
                        Text(lt("Testing GPU…", "Testando GPU…", "Probando GPU…"))
                    } else {
                        Icon(Icons.Rounded.Speed, contentDescription = null, modifier = Modifier.size(18.dp))
                        Spacer(Modifier.size(6.dp))
                        Text(lt("Quick GPU Benchmark", "Mini-Benchmark GPU", "Mini-Benchmark GPU"))
                    }
                }
                benchResult?.let { res ->
                    Button(
                        enabled = !benchRunning,
                        onClick = { vm.applyBenchmarkRecommendation(res) },
                        modifier = Modifier.gamepadFocusRing(),
                    ) {
                        Icon(Icons.Rounded.Check, contentDescription = null, modifier = Modifier.size(18.dp))
                        Spacer(Modifier.size(4.dp))
                        Text(lt("Apply", "Aplicar", "Aplicar"))
                    }
                }
            }
            benchResult?.let { res ->
                val apiLabel = when (res.recommendedRenderer) {
                    Renderer.OPENGL -> "OpenGL ES 3.2"
                    Renderer.VULKAN -> "Vulkan"
                    else -> if (Renderer.gpuApi(Renderer.AUTO, res.gpuName) == 1) "Auto (OpenGL ES)" else "Auto (Vulkan)"
                }
                val scaleLabel = if (res.recommendedScale4 % 4 == 0) "${res.recommendedScale4 / 4}x" else "${res.recommendedScale4 / 4.0}x"
                val presetLabel = when (res.recommendedPreset) {
                    GpuProfiles.Preset.ULTRA_LITE -> lt("Ultra Light", "Ultra Leve", "Ultra Ligero")
                    GpuProfiles.Preset.BALANCED -> lt("Balanced", "Equilibrado", "Equilibrado")
                    GpuProfiles.Preset.QUALITY -> lt("Quality", "Qualidade", "Calidad")
                    GpuProfiles.Preset.LOW_END_60 -> lt("60 FPS Low-End", "60 FPS Low-End", "60 FPS Gama Baja")
                    GpuProfiles.Preset.AUTO -> "Auto"
                }
                val summary = if (res.error == null) {
                    lt(
                        "GPU: ${res.gpuName} · Score ${res.score} (${String.format("%.1f", res.avgFrameMs)} ms) → Recommended: $apiLabel · $scaleLabel · $presetLabel",
                        "GPU: ${res.gpuName} · Pontuação ${res.score} (${String.format("%.1f", res.avgFrameMs)} ms) → Recomendado: $apiLabel · $scaleLabel · $presetLabel",
                        "GPU: ${res.gpuName} · Puntuación ${res.score} (${String.format("%.1f", res.avgFrameMs)} ms) → Recomendado: $apiLabel · $scaleLabel · $presetLabel",
                    )
                } else {
                    lt(
                        "GPU: ${res.gpuName} (fallback profile) → Recommended: $apiLabel · $scaleLabel · $presetLabel",
                        "GPU: ${res.gpuName} (perfil padrão) → Recomendado: $apiLabel · $scaleLabel · $presetLabel",
                        "GPU: ${res.gpuName} (perfil base) → Recomendado: $apiLabel · $scaleLabel · $presetLabel",
                    )
                }
                Text(summary, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.primary)
            }
        }

        SectionCard(stringResource(R.string.remaster_title), Icons.Rounded.AutoAwesome, accent = Dbz.SaiyanGold) {
            val remPreset = get(EngineSettings.REMASTER_PRESET, 0).coerceIn(0, 3)
            val recPreset = GpuProfiles.recommendedRemasterPreset(gpu)
            val recName = when (recPreset) {
                2 -> stringResource(R.string.remaster_preset_ultra)
                1 -> stringResource(R.string.remaster_preset_leve)
                else -> stringResource(R.string.remaster_preset_classic)
            }
            fun remEff(key: String, leveDef: Int, ultraDef: Int): Int = when (remPreset) {
                0 -> 0
                1 -> get(key, leveDef)
                2 -> get(key, ultraDef)
                else -> get(key, 0)
            }
            fun applyRemasterPreset(p: Int) {
                val batch = linkedMapOf(EngineSettings.REMASTER_PRESET to p)
                if (p == 0) {
                    batch[EngineSettings.REMASTER_STYLE] = 0
                    batch[EngineSettings.REMASTER_TEX_HD] = 0
                    batch[EngineSettings.REMASTER_ANISO] = 0
                    batch[EngineSettings.REMASTER_SHADOWS] = 0
                    batch[EngineSettings.REMASTER_NIGHT] = 0
                    batch[EngineSettings.REMASTER_WATER] = 0
                    batch[EngineSettings.REMASTER_WIND] = 0
                    batch[EngineSettings.REMASTER_VFX] = 0
                    batch[EngineSettings.REMASTER_DESTRUCT] = 0
                    batch[EngineSettings.REMASTER_BLOOM] = 0
                    batch[EngineSettings.REMASTER_CAS] = 0
                    batch[EngineSettings.REMASTER_SKYBOX] = 0
                } else if (p == 1 || p == 2) {
                    batch[EngineSettings.REMASTER_STYLE] = if (p >= 2) 2 else 1
                    batch[EngineSettings.REMASTER_TEX_HD] = if (p >= 2) 2 else 1
                    batch[EngineSettings.REMASTER_ANISO] = if (p >= 2) 16 else 8
                    batch[EngineSettings.REMASTER_SHADOWS] = 1
                    batch[EngineSettings.REMASTER_NIGHT] = 1
                    batch[EngineSettings.REMASTER_WATER] = 1
                    batch[EngineSettings.REMASTER_WIND] = 1
                    batch[EngineSettings.REMASTER_VFX] = 1
                    batch[EngineSettings.REMASTER_DESTRUCT] = 1
                    batch[EngineSettings.REMASTER_BLOOM] = 1
                    batch[EngineSettings.REMASTER_CAS] = 1
                    batch[EngineSettings.REMASTER_SKYBOX] = 1
                }
                vm.settingsBatch(batch)
            }
            fun setManualRemaster(changedKey: String, newVal: Int) {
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
                val isLeve = cur[EngineSettings.REMASTER_STYLE] == 1 &&
                    cur[EngineSettings.REMASTER_TEX_HD] == 1 &&
                    cur[EngineSettings.REMASTER_ANISO] == 8 &&
                    cur[EngineSettings.REMASTER_SHADOWS] == 1 &&
                    cur[EngineSettings.REMASTER_NIGHT] == 1 &&
                    cur[EngineSettings.REMASTER_WATER] == 1 &&
                    cur[EngineSettings.REMASTER_WIND] == 1 &&
                    cur[EngineSettings.REMASTER_SKYBOX] == 1 &&
                    cur[EngineSettings.REMASTER_VFX] == 1 &&
                    cur[EngineSettings.REMASTER_DESTRUCT] == 1 &&
                    cur[EngineSettings.REMASTER_BLOOM] == 1 &&
                    cur[EngineSettings.REMASTER_CAS] == 1
                val isUltra = cur[EngineSettings.REMASTER_STYLE] == 2 &&
                    cur[EngineSettings.REMASTER_TEX_HD] == 2 &&
                    cur[EngineSettings.REMASTER_ANISO] == 16 &&
                    cur[EngineSettings.REMASTER_SHADOWS] == 1 &&
                    cur[EngineSettings.REMASTER_NIGHT] == 1 &&
                    cur[EngineSettings.REMASTER_WATER] == 1 &&
                    cur[EngineSettings.REMASTER_WIND] == 1 &&
                    cur[EngineSettings.REMASTER_SKYBOX] == 1 &&
                    cur[EngineSettings.REMASTER_VFX] == 1 &&
                    cur[EngineSettings.REMASTER_DESTRUCT] == 1 &&
                    cur[EngineSettings.REMASTER_BLOOM] == 1 &&
                    cur[EngineSettings.REMASTER_CAS] == 1
                val nextPreset = when {
                    allOff -> 0
                    isLeve -> 1
                    isUltra -> 2
                    else -> 3
                }
                cur[EngineSettings.REMASTER_PRESET] = nextPreset
                vm.settingsBatch(cur)
            }
            Text(
                stringResource(R.string.remaster_sub),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Text(
                    stringResource(R.string.remaster_rec_gpu, recName),
                    style = MaterialTheme.typography.labelMedium,
                    color = MaterialTheme.colorScheme.primary,
                    modifier = Modifier.weight(1f),
                )
                if (remPreset != recPreset) {
                    OutlinedButton(
                        onClick = { applyRemasterPreset(recPreset) },
                        modifier = Modifier.gamepadFocusRing(),
                    ) {
                        Text(stringResource(R.string.remaster_apply_rec))
                    }
                }
            }
            Text(stringResource(R.string.remaster_preset_title), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.remaster_preset_classic) to 0,
                    stringResource(R.string.remaster_preset_leve) to 1,
                    stringResource(R.string.remaster_preset_ultra) to 2,
                    stringResource(R.string.remaster_preset_custom) to 3,
                ),
                selected = remPreset,
                exact = true,
                showCheck = true,
                onSelect = { applyRemasterPreset(it) },
            )
            HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.5f))
            Text(stringResource(R.string.remaster_manual_title), style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.primary)
            Text(
                stringResource(R.string.remaster_manual_sub),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            Text(stringResource(R.string.remaster_style_title), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.remaster_style_orig) to 0,
                    stringResource(R.string.remaster_style_kakarot) to 1,
                    stringResource(R.string.remaster_style_sparking) to 2,
                    stringResource(R.string.remaster_style_manga) to 3,
                ),
                selected = remEff(EngineSettings.REMASTER_STYLE, 1, 2).coerceIn(0, 3),
                exact = true,
                onSelect = { setManualRemaster(EngineSettings.REMASTER_STYLE, it) },
            )
            Text(stringResource(R.string.remaster_tex_hd), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.off) to 0,
                    stringResource(R.string.remaster_tex_2x) to 1,
                    stringResource(R.string.remaster_tex_4x) to 2,
                ),
                selected = remEff(EngineSettings.REMASTER_TEX_HD, 1, 2).coerceIn(0, 2),
                exact = true,
                onSelect = { setManualRemaster(EngineSettings.REMASTER_TEX_HD, it) },
            )
            Text(
                stringResource(R.string.remaster_pack_prio),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            Text(stringResource(R.string.remaster_aniso), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(stringResource(R.string.off) to 0, "8x" to 8, "16x" to 16),
                selected = remEff(EngineSettings.REMASTER_ANISO, 8, 16),
                exact = true,
                onSelect = { setManualRemaster(EngineSettings.REMASTER_ANISO, it) },
            )
            ToggleRow(
                stringResource(R.string.remaster_skybox),
                stringResource(R.string.remaster_skybox_sub),
                remEff(EngineSettings.REMASTER_SKYBOX, 1, 1) != 0,
            ) { setManualRemaster(EngineSettings.REMASTER_SKYBOX, if (it) 1 else 0) }
            ToggleRow(
                stringResource(R.string.remaster_wind),
                stringResource(R.string.remaster_wind_sub),
                remEff(EngineSettings.REMASTER_WIND, 1, 1) != 0,
            ) { setManualRemaster(EngineSettings.REMASTER_WIND, if (it) 1 else 0) }
            ToggleRow(
                stringResource(R.string.remaster_water),
                "",
                remEff(EngineSettings.REMASTER_WATER, 1, 1) != 0,
            ) { setManualRemaster(EngineSettings.REMASTER_WATER, if (it) 1 else 0) }
            ToggleRow(
                stringResource(R.string.remaster_shadows),
                "",
                remEff(EngineSettings.REMASTER_SHADOWS, 1, 1) != 0,
            ) { setManualRemaster(EngineSettings.REMASTER_SHADOWS, if (it) 1 else 0) }
            ToggleRow(
                stringResource(R.string.remaster_night),
                "",
                remEff(EngineSettings.REMASTER_NIGHT, 1, 1) != 0,
            ) { setManualRemaster(EngineSettings.REMASTER_NIGHT, if (it) 1 else 0) }
            ToggleRow(
                stringResource(R.string.remaster_vfx),
                "",
                remEff(EngineSettings.REMASTER_VFX, 1, 1) != 0,
            ) { setManualRemaster(EngineSettings.REMASTER_VFX, if (it) 1 else 0) }
            ToggleRow(
                stringResource(R.string.remaster_destruct),
                "",
                remEff(EngineSettings.REMASTER_DESTRUCT, 1, 1) != 0,
            ) { setManualRemaster(EngineSettings.REMASTER_DESTRUCT, if (it) 1 else 0) }
            ToggleRow(
                stringResource(R.string.remaster_bloom),
                "",
                remEff(EngineSettings.REMASTER_BLOOM, 1, 1) != 0,
            ) { setManualRemaster(EngineSettings.REMASTER_BLOOM, if (it) 1 else 0) }
            ToggleRow(
                stringResource(R.string.remaster_cas),
                "",
                remEff(EngineSettings.REMASTER_CAS, 1, 1) != 0,
            ) { setManualRemaster(EngineSettings.REMASTER_CAS, if (it) 1 else 0) }
            ToggleRow(
                stringResource(R.string.remaster_maxpower_storm),
                stringResource(R.string.remaster_maxpower_storm_sub),
                get(EngineSettings.REMASTER_MAXPOWER_STORM, get(EngineSettings.STORM, 1)) != 0,
            ) { enabled ->
                vm.setting(EngineSettings.REMASTER_MAXPOWER_STORM, if (enabled) 1 else 0)
                vm.setting(EngineSettings.STORM, if (enabled) 1 else 0)
            }
        }

        SectionCard(stringResource(R.string.zerofg_title), Icons.Rounded.Speed, accent = Dbz.KiBlue) {
            val curFg = get(EngineSettings.ZERO_FG, 0).let { if (it in listOf(0, 2, 3, 4)) it else 0 }
            Text(stringResource(R.string.zerofg_mult_title), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(stringResource(R.string.off) to 0, "2x (60)" to 2, "3x (90)" to 3, "4x (120)" to 4),
                selected = curFg,
                exact = true,
                onSelect = {
                    vm.setting(EngineSettings.ZERO_FG, it)
                    if (it > 0) vm.setting(EngineSettings.INTERP, 0)
                },
            )
            Text(stringResource(R.string.zerofg_profile_title), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.zerofg_prof_perf) to 0,
                    stringResource(R.string.zerofg_prof_bal) to 1,
                    stringResource(R.string.zerofg_prof_qual) to 2,
                ),
                selected = get(EngineSettings.ZERO_FG_PROFILE, 1).coerceIn(0, 2),
                exact = true,
                onSelect = { vm.setting(EngineSettings.ZERO_FG_PROFILE, it) },
            )
            Hint(stringResource(R.string.zerofg_text), stringResource(R.string.zerofg_title))
            HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.5f))
            val curInterp = get(EngineSettings.INTERP, 0).coerceIn(0, 3)
            Text(stringResource(R.string.fps60), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(stringResource(R.string.off) to 0, "60 FPS" to 1, "120 FPS" to 2, "240 FPS" to 3),
                selected = curInterp,
                exact = true,
                onSelect = {
                    vm.setting(EngineSettings.INTERP, it)
                    if (it > 0) vm.setting(EngineSettings.ZERO_FG, 0)
                },
            )
            Hint(stringResource(R.string.help_interp), stringResource(R.string.fps60))
        }

        SectionCard(stringResource(R.string.camera_visual_title), Icons.Rounded.Videocam, accent = Dbz.SaiyanGold) {
            Text(stringResource(R.string.camera_style_title), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.camera_original) to 0,
                    stringResource(R.string.camera_sz) to 1,
                ),
                selected = get(EngineSettings.CAMERA_STYLE, 0).coerceIn(0, 1),
                exact = true,
                onSelect = { vm.setting(EngineSettings.CAMERA_STYLE, it) },
            )
            Hint(stringResource(R.string.camera_style_hint), stringResource(R.string.camera_style_title))
            HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.5f))
            ToggleRow(
                stringResource(R.string.stage_select_new),
                stringResource(R.string.stage_select_new_text),
                get(EngineSettings.STAGE_SELECT_CLASSIC, 0) == 0,
            ) {
                vm.setting(EngineSettings.STAGE_SELECT_CLASSIC, if (it) 0 else 1)
            }
            HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.5f))
            ToggleRow(
                stringResource(R.string.start_damaged_title),
                stringResource(R.string.start_damaged_desc),
                get(EngineSettings.START_DAMAGED, 0) != 0,
            ) {
                vm.setting(EngineSettings.START_DAMAGED, if (it) 1 else 0)
            }
            HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.5f))
            ToggleRow(
                stringResource(R.string.online_lobby_mute_title),
                stringResource(R.string.online_lobby_mute_desc),
                get(EngineSettings.ONLINE_LOBBY_MUTE, 0) != 0,
            ) {
                vm.setting(EngineSettings.ONLINE_LOBBY_MUTE, if (it) 1 else 0)
            }
        }

        SectionCard(stringResource(R.string.video), Icons.Rounded.Tv) {
            val steps = EngineSettings.SCALE_STEPS
            val q = get(EngineSettings.SCALE4, 0).takeIf { it > 0 } ?: (get(EngineSettings.SCALE, EngineSettings.SCALE_DEFAULT) * 4)
            val at = steps.indices.minByOrNull { kotlin.math.abs(steps[it] - q) } ?: 4
            StepSlider(
                label = stringResource(R.string.resolution),
                format = { i -> steps[i].let { "${if (it % 4 == 0) (it / 4).toString() else (it / 4.0).toString()}x · ${128 * it}×${112 * it}" } },
                value = at, range = 0..steps.lastIndex,
                onChange = { i ->
                    vm.settingsBatch(
                        mapOf(
                            EngineSettings.SCALE4 to steps[i],
                            EngineSettings.SCALE to (steps[i] + 2) / 4,
                            EngineSettings.DYNAMIC_START to 0,
                        ),
                    )
                },
            )
            Hint(stringResource(R.string.help_resolution), stringResource(R.string.resolution))
            ToggleRow(
                stringResource(R.string.ui_native_res_title),
                stringResource(R.string.ui_native_res_desc),
                get(EngineSettings.UI_NATIVE_RES, 1) != 0,
            ) {
                vm.setting(EngineSettings.UI_NATIVE_RES, if (it) 1 else 0)
            }
            Text(stringResource(R.string.screen_filter), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.filter_bilinear) to 0, stringResource(R.string.filter_sharp) to 1, "FXAA" to 2,
                    "AMD FSR 1" to 3, "Snapdragon GSR" to 4,
                ),
                selected = get(EngineSettings.FILTER, 0),
                onSelect = { vm.setting(EngineSettings.FILTER, it) },
            )
            Hint(stringResource(R.string.help_screen_filter), stringResource(R.string.screen_filter))
            Text(stringResource(R.string.aspect), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.aspect_screen) to 0, "1:1" to 1000, "16:10" to 1600, "16:9" to 1778, "20:9" to 2222,
                    "21:9" to 2389, "32:9" to 3556,
                ),
                selected = get(EngineSettings.ASPECT, EngineSettings.ASPECT_DEFAULT),
                onSelect = { vm.setting(EngineSettings.ASPECT, it) },
            )
            Hint(stringResource(R.string.help_aspect), stringResource(R.string.aspect))
            Text(stringResource(R.string.orientation), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.orientation_landscape) to 0, stringResource(R.string.orientation_portrait) to 1,
                    stringResource(R.string.orientation_sensor) to 2,
                ),
                selected = get(EngineSettings.ORIENTATION, 0),
                onSelect = { vm.setting(EngineSettings.ORIENTATION, it) },
            )
            Hint(stringResource(R.string.help_orientation), stringResource(R.string.orientation))
        }

        com.dfdx047.dragonrage.ui.components.LauncherPerfMeterCard { on ->
            vm.setting(EngineSettings.METER, if (on) 1 else 0)
        }

        SectionCard(stringResource(R.string.performance), Icons.Rounded.Speed, accent = MaterialTheme.colorScheme.secondary) {
            val chosenDriver by vm.gpuDriver.collectAsStateWithLifecycle()
            val choice = get(EngineSettings.RENDERER, Renderer.AUTO).coerceIn(0, 2)
            Text(stringResource(R.string.renderer), style = MaterialTheme.typography.titleSmall)
            ChipRow(
                options = listOf(
                    stringResource(R.string.renderer_auto) to Renderer.AUTO, "Vulkan" to Renderer.VULKAN, "OpenGL ES" to Renderer.OPENGL,
                ),
                selected = choice,
                onSelect = { vm.setRenderer(it) },
            )
            val picks = if (Renderer.gpuApi(choice, gpu, hasCustomDriver = chosenDriver != null) == 1) "OpenGL ES" else "Vulkan"
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    stringResource(R.string.renderer_now, gpu.ifEmpty { "?" }, picks),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                    modifier = Modifier.weight(1f),
                )
                HelpButton(stringResource(R.string.renderer), stringResource(R.string.help_renderer))
            }
            if (choice == Renderer.OPENGL && Renderer.isMali(gpu)) {
                Text(
                    stringResource(R.string.renderer_mali_gl),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.error,
                )
            }
            ToggleRow(stringResource(R.string.lite), stringResource(R.string.help_lite), get(EngineSettings.LITE, 0) != 0) {
                vm.setLite(it)
            }
            ToggleRow(stringResource(R.string.frame_skip), stringResource(R.string.frame_skip_text), get(EngineSettings.FRAME_SKIP, 1) != 0) {
                vm.setting(EngineSettings.FRAME_SKIP, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.frag_depth), stringResource(R.string.help_frag_depth), get(EngineSettings.FRAG_DEPTH, 0) != 0) {
                vm.setting(EngineSettings.FRAG_DEPTH, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.fast_postfx), stringResource(R.string.help_fast_postfx), get(EngineSettings.FAST_POSTFX, 0) != 0) {
                vm.setting(EngineSettings.FAST_POSTFX, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.drs_title), stringResource(R.string.help_drs), get(EngineSettings.DRS, 0) != 0) {
                vm.setting(EngineSettings.DRS, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.astc), stringResource(R.string.help_astc), get(EngineSettings.ASTC, 0) != 0) {
                vm.setting(EngineSettings.ASTC, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.adpf), stringResource(R.string.help_adpf), get(EngineSettings.ADPF, 1) != 0) {
                vm.setting(EngineSettings.ADPF, if (it) 1 else 0)
            }
            ToggleRow(stringResource(R.string.sustained), stringResource(R.string.help_sustained), get(EngineSettings.SUSTAINED, 0) != 0) {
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
            Hint(stringResource(R.string.help_present), stringResource(R.string.present_mode))
        }

        SectionCard(stringResource(R.string.ps2_effects), Icons.Rounded.AutoAwesome, accent = Dbz.SaiyanGold) {
            Hint(stringResource(R.string.help_ps2_fx), stringResource(R.string.ps2_effects))
            val fxOff = get(EngineSettings.FX_OFF, 0)
            listOf(
                Triple(1, R.string.fx_outline, R.string.fx_outline_text),
                Triple(2, R.string.fx_see, R.string.fx_see_text),
                Triple(4, R.string.fx_depth, R.string.fx_depth_text),
                Triple(8, R.string.fx_glow, R.string.fx_glow_text),
                Triple(16, R.string.fx_blur, R.string.fx_blur_text),
                Triple(32, R.string.fx_motion, R.string.fx_motion_text),
            ).forEach { (bit, title, sub) ->
                ToggleRow(stringResource(title), stringResource(sub), fxOff and bit == 0) { on ->
                    vm.setting(EngineSettings.FX_OFF, if (on) fxOff and bit.inv() else fxOff or bit)
                }
            }
            val glow = get(EngineSettings.GLOW, EngineSettings.GLOW_DEFAULT)
            StepSlider(stringResource(R.string.glow_strength), { "${it * 10}%" }, glow / 10, 0..20) { vm.setting(EngineSettings.GLOW, it * 10) }
        }
    }
}

/** Settings ("Ajustes", under More): sound, online, the launcher's look and language, and About. */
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

        SectionCard(stringResource(R.string.audio), Icons.AutoMirrored.Rounded.VolumeUp, accent = Dbz.ShenronGreen) {
            val music = get(EngineSettings.MUSIC, 100)
            StepSlider(stringResource(R.string.music), { "${it * 10}%" }, music / 10, 0..20) { vm.setting(EngineSettings.MUSIC, it * 10) }
            val fx = get(EngineSettings.EFFECTS, 100)
            StepSlider(stringResource(R.string.sfx), { "${it * 10}%" }, fx / 10, 0..20) { vm.setting(EngineSettings.EFFECTS, it * 10) }
            if (vm.game != Game.BT2) {
                HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.5f))
                ToggleRow(
                    stringResource(R.string.spu_fast_title),
                    stringResource(R.string.spu_fast_desc),
                    get(EngineSettings.SPU_FAST, 0) != 0,
                ) { vm.setting(EngineSettings.SPU_FAST, if (it) 1 else 0) }
            }
        }

        if (vm.game != Game.BT2) { // Netplay options for BT3, BT4, and BTBR
            SectionCard(stringResource(R.string.online_server_title), Icons.Rounded.Public, accent = MaterialTheme.colorScheme.secondary) {
                Text(stringResource(R.string.netplay_delay), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(stringResource(R.string.netplay_auto) to NetplayOptions.AUTO, stringResource(R.string.off) to NetplayOptions.OFF) +
                        (0..8).map { "$it" to it },
                    selected = netplay.delay,
                    onSelect = { vm.setNetplayOptions(netplay.copy(delay = it)) },
                )
                Hint(stringResource(R.string.netplay_delay_hint), stringResource(R.string.netplay_delay))
                Text(stringResource(R.string.netplay_rollback), style = MaterialTheme.typography.titleSmall)
                ChipRow(
                    options = listOf(stringResource(R.string.off) to 0) + listOf(2, 4, 6, 8).map { "$it" to it },
                    selected = netplay.rollback,
                    onSelect = { vm.setNetplayOptions(netplay.copy(rollback = it)) },
                )
                Hint(stringResource(R.string.netplay_rollback_hint), stringResource(R.string.netplay_rollback))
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

        LauncherExperienceSection()

        AboutCard(vm)
    }
}

@Composable
private fun AboutCard(vm: AppViewModel) {
    SectionCard(stringResource(R.string.about), Icons.Rounded.Info, accent = MaterialTheme.colorScheme.outline) {
        Text("Dragon Rage ${BuildConfig.VERSION_NAME}", style = MaterialTheme.typography.titleSmall)
        Text(stringResource(R.string.about_author), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        Hint(stringResource(R.string.about_text) + "\n\n" + stringResource(R.string.about_team), stringResource(R.string.about))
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
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            OutlinedButton(onClick = vm::reopenOnboarding) {
                Text(stringResource(R.string.onboarding_reopen_btn))
            }
            OutlinedButton(onClick = vm::testUpdateNotification) {
                Text(stringResource(R.string.notif_update_test_btn))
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
        if (vm.game == Game.BTBR) {
            SectionCard(stringResource(R.string.btbr_credits_title), Icons.Rounded.AutoAwesome, accent = MaterialTheme.colorScheme.primary) {
                Text(
                    stringResource(R.string.btbr_credits_settings),
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
        }
        Text(stringResource(R.string.game_folder), style = MaterialTheme.typography.titleSmall)
        Text(vm.paths.root.path, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

/** A switch with its name and a short caption; the whole explanation, when longer, is behind the "?". */
@Composable
internal fun ToggleRow(title: String, subtitle: String, checked: Boolean, enabled: Boolean = true, onChange: (Boolean) -> Unit) {
    val short = shortCaption(subtitle)
    val ctx = LocalContext.current
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f).padding(end = 4.dp)) {
            Text(title, style = MaterialTheme.typography.bodyLarge)
            if (short.isNotEmpty()) Text(short, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        if (short != subtitle.trim()) HelpButton(title, subtitle)
        Switch(
            checked = checked,
            onCheckedChange = {
                LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TOGGLE)
                onChange(it)
            },
            enabled = enabled,
            modifier = Modifier.padding(start = 4.dp).gamepadFocusRing(androidx.compose.foundation.shape.RoundedCornerShape(16.dp)),
        )
    }
}

/** Anti-trap step slider (touch + physical controller: Left/Right steps value, Up/Down ALWAYS releases focus). */
@Composable
internal fun StepSlider(label: String, format: (Int) -> String, value: Int, range: IntRange, onChange: (Int) -> Unit) {
    com.dfdx047.dragonrage.ui.components.AntiTrapSlider(
        label = label,
        format = format,
        value = value,
        range = range,
        onChange = onChange,
    )
}

@Composable
internal fun ChipRow(
    options: List<Pair<String, Int>>,
    selected: Int,
    exact: Boolean = false,
    showCheck: Boolean = false,
    onSelect: (Int) -> Unit,
) {
    // Unless exact=true, the nearest option counts as selected (an aspect written by the engine may be in between).
    val best = if (exact) selected else options.minByOrNull { kotlin.math.abs(it.second - selected) }?.second
    val ctx = LocalContext.current
    val scheme = MaterialTheme.colorScheme
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth().horizontalScroll(rememberScrollState())) {
        options.forEach { (label, v) ->
            val isSelected = v == best
            FilterChip(
                selected = isSelected,
                onClick = {
                    LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TOGGLE)
                    onSelect(v)
                },
                label = { Text(label) },
                leadingIcon = if (showCheck && isSelected) {
                    { Icon(Icons.Rounded.Check, null, Modifier.size(16.dp)) }
                } else null,
                colors = FilterChipDefaults.filterChipColors(
                    selectedContainerColor = scheme.primary,
                    selectedLabelColor = scheme.onPrimary,
                    selectedLeadingIconColor = scheme.onPrimary,
                ),
                modifier = Modifier.gamepadFocusRing(androidx.compose.foundation.shape.RoundedCornerShape(10.dp)),
            )
        }
    }
}

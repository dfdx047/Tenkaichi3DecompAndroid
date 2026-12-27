package com.dfdx047.dragonrage.ui.screens

import androidx.compose.ui.text.font.FontWeight
import androidx.compose.material3.Button
import androidx.compose.foundation.layout.PaddingValues
import com.dfdx047.dragonrage.data.Game
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AddToHomeScreen
import androidx.compose.material.icons.rounded.Album
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Favorite
import androidx.compose.material.icons.rounded.Groups
import androidx.compose.material.icons.rounded.Memory
import androidx.compose.material.icons.rounded.Public
import androidx.compose.material.icons.rounded.Warning
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.Surface
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import com.dfdx047.dragonrage.R
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.CompositingStrategy
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.data.EngineSettings
import com.dfdx047.dragonrage.data.InstallState
import com.dfdx047.dragonrage.data.formatBytes
import com.dfdx047.dragonrage.ui.components.DragonBall
import com.dfdx047.dragonrage.ui.components.GamePlayButton
import com.dfdx047.dragonrage.ui.components.Hint
import com.dfdx047.dragonrage.ui.components.RageStage
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.components.StatPill
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.theme.Dbz
import com.dfdx047.dragonrage.ui.theme.TitleStyle
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.rounded.Code
import androidx.compose.material.icons.rounded.Forum
import androidx.compose.material.icons.rounded.LocalCafe
import androidx.compose.material.icons.rounded.SmartDisplay
import androidx.compose.material.icons.automirrored.rounded.HelpOutline
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.text.style.TextOverflow
import com.dfdx047.dragonrage.data.REPO_URL
import com.dfdx047.dragonrage.data.OnlineState
import com.dfdx047.dragonrage.data.OnlineStatus
import androidx.compose.material3.IconButton
import androidx.compose.material.icons.rounded.Refresh

@Composable
fun HomeScreen(vm: AppViewModel) {
    val install by vm.install.collectAsStateWithLifecycle()
    val packs by vm.texturePacks.collectAsStateWithLifecycle()
    val mods by vm.fileMods.collectAsStateWithLifecycle()
    val stages by vm.stages.collectAsStateWithLifecycle()
    val songs by vm.songs.collectAsStateWithLifecycle()
    val pickIso = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) vm.checkAndInstallIso(uri)
    }
    val verifyIso = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) vm.verifyIsoOnly(uri)
    }
    val isoWarning by vm.isoWarning.collectAsStateWithLifecycle()
    var confirmRemove by remember { mutableStateOf(false) }

    Column(
        Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 16.dp).padding(bottom = 24.dp),
        verticalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        val bt4 = vm.game == Game.BT4
        val btbr = vm.game == Game.BTBR
        Hero(vm.game)
        OnlineChip(vm)
        if (!bt4 && !btbr) {
            OnlineModePicker(vm)
        }
        if (btbr) {
            BtbrCreditsCard(onVerifyIso = { verifyIso.launch(arrayOf("*/*")) })
        }

        val installed = install is InstallState.Installed
        // the stage: storm while the disc is chosen, the two waves growing while it is read, their clash once it is
        // in; the main action of the moment over it (choose the ISO, the progress, Play)
        RageStage(
            charge = (install as? InstallState.Working)?.progress?.coerceIn(0f, 1f) ?: 0f,
            reading = install is InstallState.Working,
            ready = installed,
            modifier = Modifier.fillMaxWidth().height(270.dp).clip(MaterialTheme.shapes.large),
        ) {
            Box(Modifier.align(Alignment.BottomCenter).fillMaxWidth().padding(horizontal = 18.dp, vertical = 14.dp), contentAlignment = Alignment.Center) {
                when (val s = install) {
                    is InstallState.Installed -> Column(
                        horizontalAlignment = Alignment.CenterHorizontally,
                        verticalArrangement = Arrangement.spacedBy(10.dp),
                        modifier = Modifier.fillMaxWidth(),
                    ) {
                        GamePlayButton(enabled = true, label = stringResource(R.string.play), onClick = vm::play, modifier = Modifier.fillMaxWidth(0.66f))
                        val onlineAccent = when {
                            bt4 -> Dbz.KiBlue
                            btbr -> Dbz.ShenronGreen
                            else -> Dbz.SaiyanGold
                        }
                        val onlineHubLabel = stringResource(if (bt4) R.string.online_play_tbo else R.string.online_play_dragon_net)
                        androidx.compose.material3.Surface(
                            onClick = vm::playOnline,
                            modifier = Modifier
                                .fillMaxWidth(0.66f)
                                .height(42.dp)
                                .gamepadFocusRing(MaterialTheme.shapes.medium),
                            shape = MaterialTheme.shapes.medium,
                            color = Color(0xD80A1428),
                            border = androidx.compose.foundation.BorderStroke(1.4.dp, onlineAccent),
                            shadowElevation = 6.dp,
                        ) {
                            Row(
                                modifier = Modifier.fillMaxWidth().padding(horizontal = 12.dp),
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.Center,
                            ) {
                                Icon(Icons.Rounded.Public, contentDescription = null, tint = onlineAccent, modifier = Modifier.size(18.dp))
                                Spacer(Modifier.size(8.dp))
                                Text(
                                    text = onlineHubLabel,
                                    color = Color.White,
                                    style = MaterialTheme.typography.labelLarge,
                                    fontWeight = FontWeight.ExtraBold,
                                    maxLines = 1,
                                    overflow = androidx.compose.ui.text.style.TextOverflow.Ellipsis,
                                )
                            }
                        }
                    }
                    is InstallState.Working -> Column(horizontalAlignment = Alignment.CenterHorizontally) {
                        Text(
                            "${(s.progress.coerceIn(0f, 1f) * 100).toInt()}%",
                            style = MaterialTheme.typography.headlineMedium, fontWeight = FontWeight.Black, color = Color.White,
                        )
                        Text(s.step, style = MaterialTheme.typography.bodyMedium, color = Color.White.copy(alpha = 0.85f), maxLines = 1)
                    }
                    is InstallState.Failed -> Button(onClick = { pickIso.launch(arrayOf("*/*")) }) { Text(stringResource(R.string.pick_other_iso)) }
                    InstallState.NotInstalled -> Button(onClick = { pickIso.launch(arrayOf("*/*")) }, contentPadding = PaddingValues(horizontal = 28.dp, vertical = 14.dp)) {
                        Text(stringResource(R.string.pick_iso), style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold)
                    }
                }
            }
        }

        if (bt4) TagTeamHint(stringResource(R.string.tag_team_where_bt4))
        else if (!btbr) TagTeamCard(vm)

        // Phase 3: Health Bar Style (Original / Sparking! ZERO / BT3 Rebuild) & Character Select Style (incl. BT3 Rebuild) directly on Home!
        HomeStyleCards(vm, bt4, btbr)

        SectionCard(stringResource(R.string.game_data), Icons.Rounded.Album) {
            when (val s = install) {
                InstallState.NotInstalled -> {
                    Hint(
                        stringResource(
                            when {
                                bt4 -> R.string.bt4_game_data_intro
                                btbr -> R.string.btbr_game_data_intro
                                else -> R.string.game_data_intro
                            },
                        ),
                        stringResource(R.string.game_data),
                    )
                    if (btbr) {
                        OutlinedButton(onClick = { verifyIso.launch(arrayOf("*/*")) }) {
                            Text(stringResource(R.string.verify_iso_btn))
                        }
                    }
                }
                is InstallState.Working -> {
                    Text(s.step, style = MaterialTheme.typography.bodyLarge)
                    LinearProgressIndicator(
                        progress = { s.progress.coerceIn(0f, 1f) },
                        modifier = Modifier.fillMaxWidth(),
                        color = MaterialTheme.colorScheme.tertiary,
                    )
                    Text(s.detail, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    OutlinedButton(onClick = vm::cancelInstall) {
                        Icon(Icons.Rounded.Close, null, Modifier.size(18.dp)); Spacer(Modifier.size(6.dp)); Text(stringResource(R.string.cancel))
                    }
                }
                is InstallState.Installed -> {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Icon(Icons.Rounded.CheckCircle, null, tint = Dbz.ShenronGreen)
                        Spacer(Modifier.size(8.dp))
                        Text(
                            stringResource(
                                when {
                                    bt4 -> R.string.bt4dec_data_ok
                                    btbr -> R.string.btbr_data_ok
                                    s.modified -> R.string.game_data_ok_mod
                                    else -> R.string.game_data_ok
                                },
                                s.files,
                                formatBytes(s.bytes),
                            ),
                            style = MaterialTheme.typography.bodyMedium,
                        )
                    }
                    if (s.damaged.isNotEmpty()) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Icon(Icons.Rounded.Warning, null, tint = MaterialTheme.colorScheme.error, modifier = Modifier.size(18.dp))
                            Spacer(Modifier.size(8.dp))
                            Hint(stringResource(R.string.game_data_damaged, s.damaged.joinToString(", ")), stringResource(R.string.game_data))
                        }
                    }
                    if (s.modified && !btbr) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Icon(Icons.Rounded.Warning, null, tint = Dbz.SaiyanGold, modifier = Modifier.size(18.dp))
                            Spacer(Modifier.size(8.dp))
                            Hint(stringResource(R.string.game_data_modified), stringResource(R.string.game_data))
                        }
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        TextButton(onClick = { verifyIso.launch(arrayOf("*/*")) }) { Text(stringResource(R.string.verify_iso_btn)) }
                        TextButton(onClick = { confirmRemove = true }) { Text(stringResource(R.string.remove_game_data)) }
                    }
                }
                is InstallState.Failed -> {
                    Row(verticalAlignment = Alignment.Top) {
                        Icon(Icons.Rounded.Warning, null, tint = MaterialTheme.colorScheme.error)
                        Spacer(Modifier.size(8.dp))
                        Text(s.message, style = MaterialTheme.typography.bodyMedium)
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        FilledTonalButton(onClick = { pickIso.launch(arrayOf("*/*")) }) { Text(stringResource(R.string.pick_other_iso)) }
                        TextButton(onClick = vm::dismissInstallError) { Text(stringResource(R.string.close)) }
                    }
                }
            }
            // the engine, in one line (it was a card of its own)
            Row(verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Rounded.Memory, null, tint = MaterialTheme.colorScheme.secondary, modifier = Modifier.size(18.dp))
                Spacer(Modifier.size(8.dp))
                if (vm.engineAvailable) {
                    Text(
                        stringResource(R.string.engine) + ": " + stringResource(
                            when {
                                bt4 -> R.string.bt4_engine_included
                                btbr -> R.string.btbr_engine_included
                                else -> R.string.engine_included
                            },
                        ),
                        style = MaterialTheme.typography.bodySmall,
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                } else {
                    Hint(
                        stringResource(
                            when {
                                bt4 -> R.string.bt4_engine_missing
                                btbr -> R.string.btbr_engine_missing
                                else -> R.string.engine_missing
                            },
                        ),
                        stringResource(R.string.engine),
                    )
                }
            }
        }

        if (installed && !bt4 && !btbr) {
            OutlinedButton(onClick = vm::createPlayShortcut, modifier = Modifier.fillMaxWidth()) {
                Icon(Icons.Rounded.AddToHomeScreen, null, Modifier.size(20.dp))
                Spacer(Modifier.size(8.dp))
                Text(stringResource(R.string.shortcut_add))
            }
            Hint(stringResource(R.string.shortcut_add_text), stringResource(R.string.shortcut_add))
        }

        Row(horizontalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxWidth()) {
            StatPill(stringResource(R.string.stat_textures), "${packs.count { it.enabled }}", Dbz.SaiyanGold, Modifier.weight(1f))
            if (!bt4) {
                StatPill(stringResource(R.string.stat_mods), "${mods.count { it.enabled }}", MaterialTheme.colorScheme.primary, Modifier.weight(1f))
                StatPill(stringResource(R.string.stat_stages), "${stages.size}", Dbz.KiBlue, Modifier.weight(1f))
                StatPill(stringResource(R.string.stat_songs), "${songs.size}", Dbz.ShenronGreen, Modifier.weight(1f))
            }
        }

        Links()
    }

    if (confirmRemove) {
        AlertDialog(
            onDismissRequest = { confirmRemove = false },
            title = { Text(stringResource(R.string.remove_game_data_q)) },
            text = { Text(stringResource(R.string.remove_game_data_text)) },
            confirmButton = { TextButton(onClick = { confirmRemove = false; vm.removeGameData() }) { Text(stringResource(R.string.remove)) } },
            dismissButton = { TextButton(onClick = { confirmRemove = false }) { Text(stringResource(R.string.cancel)) } },
        )
    }

    isoWarning?.let { w ->
        AlertDialog(
            onDismissRequest = vm::dismissIsoWarning,
            icon = { Icon(Icons.Rounded.Warning, null, tint = Dbz.SaiyanGold) },
            title = { Text(w.title) },
            text = { Text(w.detail) },
            confirmButton = {
                if (w.canContinue) {
                    Button(onClick = vm::confirmIsoWarning) { Text(stringResource(R.string.iso_continue_anyway)) }
                } else {
                    TextButton(onClick = vm::dismissIsoWarning) { Text(stringResource(R.string.close)) }
                }
            },
            dismissButton = if (w.canContinue) {
                { TextButton(onClick = vm::dismissIsoWarning) { Text(stringResource(R.string.cancel)) } }
            } else null,
        )
    }
}

@Composable
private fun BtbrCreditsCard(onVerifyIso: () -> Unit) {
    SectionCard(stringResource(R.string.btbr_credits_title), Icons.Rounded.AutoAwesome, accent = MaterialTheme.colorScheme.primary) {
        Box(
            Modifier
                .clip(RoundedCornerShape(8.dp))
                .background(MaterialTheme.colorScheme.secondary.copy(alpha = 0.22f))
                .border(1.dp, MaterialTheme.colorScheme.secondary.copy(alpha = 0.55f), RoundedCornerShape(8.dp))
                .padding(horizontal = 10.dp, vertical = 4.dp),
        ) {
            Text(
                stringResource(R.string.btbr_credits_badge),
                style = MaterialTheme.typography.labelSmall,
                fontWeight = FontWeight.Black,
                color = MaterialTheme.colorScheme.secondary,
            )
        }
        Text(
            stringResource(R.string.btbr_credits_body),
            style = MaterialTheme.typography.bodySmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        OutlinedButton(onClick = onVerifyIso) {
            Text(stringResource(R.string.verify_iso_btn))
        }
    }
}

@Composable
private fun HomeStyleCards(vm: AppViewModel, bt4: Boolean, btbr: Boolean = false) {
    val s by vm.engineSettings.collectAsStateWithLifecycle()
    val hudStyle = (s[EngineSettings.HUD_STYLE] ?: 1).coerceIn(0, 2)
    val selectStyle = (s[EngineSettings.SELECT_CLASSIC] ?: 0).coerceIn(0, 2)

    SectionCard(stringResource(R.string.hud_style_title), Icons.Rounded.Favorite, accent = Dbz.SaiyanGold) {
        HudStylePicker(hudStyle, { vm.setting(EngineSettings.HUD_STYLE, it) })
        Hint(stringResource(R.string.hud_style_hint), stringResource(R.string.hud_style_title))
    }

    SectionCard(stringResource(R.string.select_style), Icons.Rounded.AutoAwesome, accent = MaterialTheme.colorScheme.primary) {
        SelectStylePicker(selectStyle, { vm.setting(EngineSettings.SELECT_CLASSIC, it) }, bt4 = bt4)
        Hint(
            stringResource(
                when {
                    bt4 -> R.string.select_style_text_bt4
                    btbr -> R.string.btbr_select_style_text
                    else -> R.string.select_style_text
                },
            ),
            stringResource(R.string.select_style),
        )
    }
}

/**
 * The Tag Team mod on Home (BT3): switching it on or off, and its light graphics, at hand. (It used to be at the
 * bottom of Settings' speed options, among things unrelated to it.)
 */
@Composable
private fun TagTeamCard(vm: AppViewModel) {
    val s by vm.engineSettings.collectAsStateWithLifecycle()
    SectionCard(stringResource(R.string.tag_team_card), Icons.Rounded.Groups, accent = MaterialTheme.colorScheme.secondary) {
        TagTeamHint(stringResource(R.string.tag_team_where_bt3), framed = false)
        ToggleRow(stringResource(R.string.tag_lite), stringResource(R.string.tag_lite_text), (s[EngineSettings.TAG_LITE] ?: 0) != 0) {
            vm.setting(EngineSettings.TAG_LITE, if (it) 1 else 0)
        }
    }
}

/** Where the Tag Team modes are (1.1.0 moved BT3's from SELECT's capsule at the foot of the menu to a row of the main
 *  menu's list, and BT4's live inside its online hub: players asked where they had gone). Small, but always there. */
@Composable
private fun TagTeamHint(text: String, framed: Boolean = true) {
    val row = @Composable {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.Rounded.Groups, null, tint = MaterialTheme.colorScheme.secondary, modifier = Modifier.size(18.dp))
            Spacer(Modifier.size(8.dp))
            Text(text, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
    if (framed) {
        Surface(
            shape = MaterialTheme.shapes.medium,
            color = MaterialTheme.colorScheme.secondary.copy(alpha = 0.10f),
            border = androidx.compose.foundation.BorderStroke(1.dp, MaterialTheme.colorScheme.secondary.copy(alpha = 0.35f)),
            modifier = Modifier.fillMaxWidth(),
        ) { Box(Modifier.padding(horizontal = 12.dp, vertical = 10.dp)) { row() } }
    } else {
        row()
    }
}

@Composable
private fun Hero(game: Game = Game.BT3) {
    val bt4 = game == Game.BT4
    val btbr = game == Game.BTBR
    val runAnim = com.dfdx047.dragonrage.ui.components.rememberUiAnimate()
    val shine by if (runAnim) {
        rememberInfiniteTransition(label = "hero").animateFloat(0f, 1f, infiniteRepeatable(tween(2600), RepeatMode.Reverse), label = "shine")
    } else {
        remember { androidx.compose.runtime.mutableFloatStateOf(0.5f) }
    }
    Box(Modifier.fillMaxWidth().padding(top = 12.dp), contentAlignment = Alignment.CenterStart) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            DragonBall(stars = when (game) { Game.BT4 -> 7; Game.BTBR -> 5; else -> 4 }, size = 112.dp)
            Column(Modifier.padding(start = 4.dp)) {
                val gold = when {
                    bt4 -> Brush.verticalGradient(listOf(Color(0xFFC4ECFF), Color(0xFF5CD6FF), Color(0xFFB27CF0)))
                    btbr -> Brush.verticalGradient(listOf(Color(0xFFB7FFD8), Color(0xFF2CE68E), Color(0xFFFFD84D), Color(0xFF4CA8FF)))
                    else -> Brush.verticalGradient(listOf(Dbz.BallLight, Dbz.SaiyanGold, Dbz.GiOrange, Dbz.StarRed))
                }
                Text(
                    "DRAGON\nRAGE",
                    style = TitleStyle.copy(lineHeight = TitleStyle.fontSize * 0.95f, brush = if (runAnim) null else gold),
                    modifier = if (runAnim) {
                        Modifier
                            .graphicsLayer(compositingStrategy = CompositingStrategy.Offscreen)
                            .drawWithContent {
                                drawContent()
                                drawRect(gold, blendMode = BlendMode.SrcIn)
                                // a gleam travelling down the letters
                                val y = size.height * (shine * 1.4f - 0.2f)
                                drawRect(
                                    Brush.verticalGradient(
                                        listOf(Color.Transparent, Color.White.copy(alpha = 0.55f), Color.Transparent),
                                        startY = y - size.height * 0.12f, endY = y + size.height * 0.12f,
                                    ),
                                    blendMode = BlendMode.SrcAtop,
                                )
                            }
                    } else Modifier,
                )
                Text(
                    stringResource(
                        when {
                            bt4 -> R.string.bt4_tagline
                            btbr -> R.string.btbr_tagline
                            else -> R.string.tagline
                        },
                    ),
                    style = MaterialTheme.typography.labelLarge,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
        }
    }
}

/** Online server mode right on Home: Dragon Net (Android & Switch) vs PC. */
@Composable
private fun OnlineModePicker(vm: AppViewModel) {
    val s by vm.engineSettings.collectAsStateWithLifecycle()
    val netMode = (s[OnlineStatus.MODE] ?: 0).coerceIn(0, 1)
    val shape = MaterialTheme.shapes.medium
    Column(
        Modifier.fillMaxWidth().clip(shape)
            .background(MaterialTheme.colorScheme.surfaceContainer.copy(alpha = 0.72f))
            .border(1.dp, MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.4f), shape)
            .padding(horizontal = 12.dp, vertical = 8.dp),
        verticalArrangement = Arrangement.spacedBy(6.dp),
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(
                stringResource(R.string.online_mode_title),
                style = MaterialTheme.typography.labelLarge,
                modifier = Modifier.weight(1f),
            )
            com.dfdx047.dragonrage.ui.components.HelpButton(
                stringResource(R.string.online_mode_title),
                stringResource(R.string.online_mode_text),
            )
        }
        ChipRow(
            options = listOf(stringResource(R.string.online_mode_dragon) to 0, stringResource(R.string.online_mode_pc) to 1),
            selected = netMode,
            onSelect = { vm.setNetMode(it) },
        )
    }
}

/**
 * Online at a glance (1.1: a small card, it was a large one): a light, the state in a few words, check again, and
 * a "?" with everything else (what the state means, how online works, the guide, sending the log).
 */
@Composable
private fun OnlineChip(vm: AppViewModel) {
    val state by vm.online.collectAsStateWithLifecycle()
    var open by remember { mutableStateOf(false) }
    val (color, title, text) = when (val st = state) {
        OnlineState.Checking -> Triple(MaterialTheme.colorScheme.outline, stringResource(R.string.online_checking), "")
        OnlineState.Unreachable -> Triple(MaterialTheme.colorScheme.error, stringResource(R.string.online_unreachable_title), stringResource(R.string.online_unreachable))
        OnlineState.Limited -> Triple(Dbz.GiOrange, stringResource(R.string.online_limited_title), stringResource(R.string.online_limited))
        is OnlineState.Outdated -> Triple(MaterialTheme.colorScheme.error, stringResource(R.string.online_outdated_title),
            stringResource(R.string.online_outdated, OnlineStatus.release(st.min), OnlineStatus.release(st.mine)))
        is OnlineState.OfficialOnly -> Triple(
            Dbz.GiOrange,
            stringResource(R.string.online_official_title),
            stringResource(R.string.online_official) + " " + stringResource(R.string.online_official_crossplay_extra),
        )
        is OnlineState.DragonVersion -> Triple(Dbz.GiOrange, stringResource(R.string.online_dragon_version_title), stringResource(R.string.online_dragon_version))
        is OnlineState.Working -> Triple(Dbz.ShenronGreen, stringResource(if (st.dragon) R.string.online_dragon_ok_title else R.string.online_ok_title),
            (if (st.dragon) stringResource(R.string.online_dragon_ok) else stringResource(R.string.online_ok, OnlineStatus.release(st.mine))) +
                (if (st.searching > 0) " " + stringResource(R.string.online_searching, st.searching) else ""))
    }
    val searching = (state as? OnlineState.Working)?.searching ?: 0
    val shouldBlink = com.dfdx047.dragonrage.ui.components.rememberUiAnimate() && (state is OnlineState.Checking || searching > 0)
    val blink by if (shouldBlink) {
        rememberInfiniteTransition(label = "online").animateFloat(0.45f, 1f, infiniteRepeatable(tween(900), RepeatMode.Reverse), label = "blink")
    } else {
        remember { androidx.compose.runtime.mutableFloatStateOf(1f) }
    }
    val shape = MaterialTheme.shapes.medium
    Row(
        Modifier.fillMaxWidth().clip(shape).background(color.copy(alpha = 0.12f)).border(1.dp, color.copy(alpha = 0.5f), shape)
            .clickable { open = true }.padding(start = 14.dp, end = 4.dp, top = 6.dp, bottom = 6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(10.dp).alpha(blink).clip(CircleShape).background(color))
        Spacer(Modifier.width(10.dp))
        Column(Modifier.weight(1f)) {
            val statusTag = when (state) {
                is OnlineState.Working -> stringResource(R.string.online_server_online)
                OnlineState.Unreachable -> stringResource(R.string.online_server_offline)
                OnlineState.Checking -> stringResource(R.string.online_banner_title).uppercase()
                else -> stringResource(R.string.online_banner_title).uppercase()
            }
            Text(statusTag, style = MaterialTheme.typography.labelSmall, color = color, fontWeight = FontWeight.Bold)
            Text(
                when (state) {
                    is OnlineState.Working -> stringResource(R.string.online_players_count, title, searching)
                    else -> title
                },
                style = MaterialTheme.typography.titleSmall, maxLines = 1, overflow = TextOverflow.Ellipsis,
            )
        }
        IconButton(onClick = { vm.checkOnline() }) { Icon(Icons.Rounded.Refresh, stringResource(R.string.drivers_refresh), modifier = Modifier.size(20.dp)) }
        IconButton(onClick = { open = true }) {
            Icon(Icons.AutoMirrored.Rounded.HelpOutline, stringResource(R.string.online_help_button), tint = MaterialTheme.colorScheme.primary, modifier = Modifier.size(22.dp))
        }
    }
        if (open) {
            AlertDialog(
                onDismissRequest = { open = false },
            title = { Text(stringResource(R.string.online_title)) },
            text = {
                Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    // what the state means now, then the guide: the two kinds of online, how to play, Ranked, the chat,
                    // what each message means, the log
                    Text(title, style = MaterialTheme.typography.titleSmall, color = color)
                    if (text.isNotEmpty()) Text(text, style = MaterialTheme.typography.bodyMedium)
                    Text(stringResource(R.string.online_explain), style = MaterialTheme.typography.bodySmall)
                    Text(stringResource(R.string.online_iso_notice), style = MaterialTheme.typography.bodySmall, color = Dbz.GiOrange)
                    for ((tt, b) in listOf(
                        R.string.online_modes_title to R.string.online_modes,
                        R.string.online_how_title to R.string.online_how,
                        R.string.online_ranked_title to R.string.online_ranked,
                        R.string.online_chat_title to R.string.online_chat,
                        R.string.online_fail_title to R.string.online_fail,
                        R.string.online_log_title to R.string.online_log,
                    )) {
                        Text(stringResource(tt), style = MaterialTheme.typography.titleSmall, color = MaterialTheme.colorScheme.primary)
                        Text(stringResource(b), style = MaterialTheme.typography.bodyMedium)
                    }
                    FilledTonalButton(onClick = { open = false; vm.exportLogAndShare() }) { Text(stringResource(R.string.log_send)) }
                }
            },
            confirmButton = { TextButton(onClick = { open = false }) { Text(stringResource(R.string.close)) } },
        )
    }
}

private data class LinkItem(val label: String, val url: String, val icon: ImageVector, val color: Color)

/** Small round links: the channel, the community, support, and the code. */
@Composable
private fun Links() {
    val uri = LocalUriHandler.current
    val links = listOf(
        LinkItem("YouTube", "https://www.youtube.com/@DFDX47", Icons.Rounded.SmartDisplay, Color(0xFFFF3B30)),
        LinkItem("Discord", "https://discord.gg/6XXxT547Qx", Icons.Rounded.Forum, Color(0xFF7289FF)),
        LinkItem("Ko-fi", "https://ko-fi.com/dfdx047", Icons.Rounded.LocalCafe, Color(0xFF29ABE0)),
        LinkItem("GitHub", REPO_URL, Icons.Rounded.Code, Color(0xFFE6E8F0)),
    )
    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceEvenly) {
        links.forEach { l ->
            Column(
                Modifier.clip(RoundedCornerShape(14.dp)).clickable { runCatching { uri.openUri(l.url) } }.padding(horizontal = 10.dp, vertical = 6.dp),
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                Box(
                    Modifier.size(44.dp).clip(CircleShape).background(l.color.copy(alpha = 0.14f)).border(1.dp, l.color.copy(alpha = 0.45f), CircleShape),
                    contentAlignment = Alignment.Center,
                ) { Icon(l.icon, l.label, tint = l.color, modifier = Modifier.size(22.dp)) }
                Spacer(Modifier.height(4.dp))
                Text(l.label, style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
    }
}

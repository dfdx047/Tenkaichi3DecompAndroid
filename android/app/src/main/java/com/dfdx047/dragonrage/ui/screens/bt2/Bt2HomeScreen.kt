package com.dfdx047.dragonrage.ui.screens.bt2

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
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
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Album
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.Favorite
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Warning
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.CompositingStrategy
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.Bt2ViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.InstallState
import com.dfdx047.dragonrage.data.formatBytes
import com.dfdx047.dragonrage.ui.components.DragonBall
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.theme.Dbz
import com.dfdx047.dragonrage.ui.theme.TitleStyle

/** The BT2 tab's home: the game's title, its disc image, playing it and its engine (BT3's HomeScreen, for BT2). */
@Composable
fun Bt2HomeScreen(vm: Bt2ViewModel) {
    val install by vm.install.collectAsStateWithLifecycle()
    val bt2Settings by vm.settings.collectAsStateWithLifecycle()
    val pickIso = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> if (uri != null) vm.checkAndInstallIso(uri) }
    val isoWarning by vm.isoWarning.collectAsStateWithLifecycle()
    val engineReplaced by vm.engineReplaced.collectAsStateWithLifecycle()
    var confirmRemove by remember { mutableStateOf(false) }
    val installed = install is InstallState.Installed

    Column(
        Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 16.dp).padding(bottom = 24.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Bt2Hero()
        Bt2OnlineCard(installed = installed, onPlay = vm::play)

        // the same stage as BT3's: storm, the two waves while the disc is read, their clash and Play once it is in
        com.dfdx047.dragonrage.ui.components.RageStage(
            charge = (install as? InstallState.Working)?.progress?.coerceIn(0f, 1f) ?: 0f,
            reading = install is InstallState.Working,
            ready = installed,
            modifier = Modifier.fillMaxWidth().height(270.dp).clip(MaterialTheme.shapes.large),
        ) {
            Box(Modifier.align(Alignment.BottomCenter).fillMaxWidth().padding(horizontal = 18.dp, vertical = 14.dp), contentAlignment = Alignment.Center) {
                when (val s = install) {
                    is InstallState.Installed -> com.dfdx047.dragonrage.ui.components.GamePlayButton(
                        enabled = vm.engineAvailable, label = stringResource(R.string.bt2_play), onClick = vm::play,
                        modifier = Modifier.fillMaxWidth(0.66f),
                    )
                    is InstallState.Working -> Column(horizontalAlignment = Alignment.CenterHorizontally) {
                        Text(
                            "${(s.progress.coerceIn(0f, 1f) * 100).toInt()}%",
                            style = MaterialTheme.typography.headlineMedium, fontWeight = androidx.compose.ui.text.font.FontWeight.Black,
                            color = androidx.compose.ui.graphics.Color.White,
                        )
                        Text(s.step, style = MaterialTheme.typography.bodyMedium, color = androidx.compose.ui.graphics.Color.White.copy(alpha = 0.85f), maxLines = 1)
                    }
                    is InstallState.Failed -> androidx.compose.material3.Button(onClick = { pickIso.launch(arrayOf("*/*")) }) { Text(stringResource(R.string.pick_other_iso)) }
                    InstallState.NotInstalled -> androidx.compose.material3.Button(
                        onClick = { pickIso.launch(arrayOf("*/*")) },
                        contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 28.dp, vertical = 14.dp),
                    ) {
                        Text(stringResource(R.string.pick_iso), style = MaterialTheme.typography.titleMedium, fontWeight = androidx.compose.ui.text.font.FontWeight.Bold)
                    }
                }
            }
        }
        if (installed) {
            com.dfdx047.dragonrage.ui.components.Hint(stringResource(R.string.bt2_back_hint), stringResource(R.string.bt2_play))
        }

        SectionCard(stringResource(R.string.hud_style_title), Icons.Rounded.Favorite, accent = Dbz.SaiyanGold) {
            com.dfdx047.dragonrage.ui.screens.HudStylePicker(bt2Settings.hudStyle, { style -> vm.update { it.copy(hudStyle = style) } })
            com.dfdx047.dragonrage.ui.components.Hint(stringResource(R.string.hud_style_hint), stringResource(R.string.hud_style_title))
        }

        SectionCard(stringResource(R.string.game_data), Icons.Rounded.Album) {
            when (val s = install) {
                InstallState.NotInstalled -> {
                    com.dfdx047.dragonrage.ui.components.Hint(stringResource(R.string.bt2_intro), stringResource(R.string.game_data))
                }
                is InstallState.Working -> {
                    Text(s.step, style = MaterialTheme.typography.bodyLarge)
                    LinearProgressIndicator(progress = { s.progress.coerceIn(0f, 1f) }, modifier = Modifier.fillMaxWidth(), color = MaterialTheme.colorScheme.tertiary)
                    Text(s.detail, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    OutlinedButton(onClick = vm::cancelInstall) {
                        Icon(Icons.Rounded.Close, null, Modifier.size(18.dp)); Spacer(Modifier.size(6.dp)); Text(stringResource(R.string.cancel))
                    }
                }
                is InstallState.Installed -> {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Icon(Icons.Rounded.CheckCircle, null, tint = Dbz.ShenronGreen)
                        Spacer(Modifier.size(8.dp))
                        Text(stringResource(R.string.bt2_ready, formatBytes(s.bytes)), style = MaterialTheme.typography.bodyMedium)
                    }
                    TextButton(onClick = { confirmRemove = true }) { Text(stringResource(R.string.remove_game_data)) }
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
        }

        com.dfdx047.dragonrage.ui.components.Hint(stringResource(R.string.bt2_gpu_note), stringResource(R.string.nav_graphics))
    }

    if (engineReplaced) {
        AlertDialog(
            onDismissRequest = vm::dismissEngineReplaced,
            title = { Text(stringResource(R.string.bt2_engine_title)) },
            text = { Text(stringResource(R.string.bt2_engine_replaced)) },
            confirmButton = { TextButton(onClick = vm::dismissEngineReplaced) { Text(stringResource(R.string.close)) } },
        )
    }

    if (confirmRemove) {
        AlertDialog(
            onDismissRequest = { confirmRemove = false },
            title = { Text(stringResource(R.string.bt2_remove_q)) },
            text = { Text(stringResource(R.string.bt2_remove_text)) },
            confirmButton = { TextButton(onClick = { confirmRemove = false; vm.removeImage() }) { Text(stringResource(R.string.remove)) } },
            dismissButton = { TextButton(onClick = { confirmRemove = false }) { Text(stringResource(R.string.cancel)) } },
        )
    }

    isoWarning?.let { w ->
        AlertDialog(
            onDismissRequest = vm::dismissIsoWarning,
            icon = { androidx.compose.material3.Icon(Icons.Rounded.Warning, null, tint = Dbz.SaiyanGold) },
            title = { Text(w.title) },
            text = { Text(w.detail) },
            confirmButton = {
                if (w.canContinue) {
                    androidx.compose.material3.Button(onClick = vm::confirmIsoWarning) { Text(stringResource(R.string.iso_continue_anyway)) }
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

/**
 * Online play, as BT3's Home shows it (HomeScreen's OnlineBanner), for BT2: it is inside the game, on its main
 * menu, so the card says where.
 */
@Composable
private fun Bt2OnlineCard(installed: Boolean, onPlay: () -> Unit) {
    var status by remember { mutableStateOf<Pair<Boolean, Int>?>(null) }
    androidx.compose.runtime.LaunchedEffect(Unit) {
        status = runCatching {
            com.dfdx047.dragonrage.data.OnlineStatus.checkGlobalSummary(com.dfdx047.dragonrage.BuildConfig.PORT_RELEASE)
        }.getOrNull()
    }
    val (color, tag, line) = when (val st = status) {
        null -> Triple(MaterialTheme.colorScheme.outline, stringResource(R.string.bt2_online_checking), stringResource(R.string.bt2_online_name))
        else -> if (st.first) {
            Triple(Dbz.ShenronGreen, stringResource(R.string.bt2_online_active_tag), stringResource(R.string.bt2_online_active_desc, st.second))
        } else {
            Triple(MaterialTheme.colorScheme.error, stringResource(R.string.online_server_offline), stringResource(R.string.bt2_online_no_response, stringResource(R.string.bt2_online_name)))
        }
    }
    val shape = MaterialTheme.shapes.medium
    Row(
        Modifier.fillMaxWidth().clip(shape).background(color.copy(alpha = 0.12f))
            .border(1.dp, color.copy(alpha = 0.5f), shape)
            .let { if (installed) it.clickable(onClick = onPlay) else it }
            .padding(start = 14.dp, end = 6.dp, top = 8.dp, bottom = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(Modifier.size(10.dp).clip(CircleShape).background(color))
        Spacer(Modifier.size(10.dp))
        Column(Modifier.weight(1f)) {
            Text(tag, style = MaterialTheme.typography.labelSmall, color = color, fontWeight = FontWeight.Bold)
            Text(line, style = MaterialTheme.typography.titleSmall, maxLines = 1, overflow = androidx.compose.ui.text.style.TextOverflow.Ellipsis)
        }
        if (installed) {
            FilledTonalButton(
                onClick = onPlay,
                contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 10.dp, vertical = 0.dp),
                modifier = Modifier.height(32.dp),
            ) {
                Text(stringResource(R.string.bt2_online_play_btn), style = MaterialTheme.typography.labelMedium, fontWeight = FontWeight.Bold)
            }
            Spacer(Modifier.size(4.dp))
        }
        com.dfdx047.dragonrage.ui.components.HelpButton(stringResource(R.string.bt2_online_name), stringResource(R.string.bt2_online_text))
    }
}

@Composable
private fun Bt2Hero() {
    Box(Modifier.fillMaxWidth().padding(top = 12.dp), contentAlignment = Alignment.CenterStart) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            DragonBall(stars = 2, size = 120.dp)
            Column(Modifier.padding(start = 4.dp)) {
                val gold = Brush.verticalGradient(listOf(Dbz.BallLight, Dbz.SaiyanGold, Dbz.GiOrange))
                Text(
                    "DRAGON\nRAGE",
                    style = TitleStyle.copy(lineHeight = TitleStyle.fontSize * 0.95f),
                    modifier = Modifier
                        .graphicsLayer(compositingStrategy = CompositingStrategy.Offscreen)
                        .drawWithContent { drawContent(); drawRect(gold, blendMode = BlendMode.SrcIn) },
                )
                Text(stringResource(R.string.bt2_tagline), style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
    }
}

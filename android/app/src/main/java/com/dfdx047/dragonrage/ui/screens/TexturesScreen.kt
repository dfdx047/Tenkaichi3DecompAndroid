// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.screens

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.HelpOutline
import androidx.compose.material.icons.automirrored.rounded.OpenInNew
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.BugReport
import androidx.compose.material.icons.rounded.Delete
import androidx.compose.material.icons.rounded.Download
import androidx.compose.material.icons.rounded.FolderZip
import androidx.compose.material.icons.rounded.SdStorage
import androidx.compose.material.icons.rounded.Texture
import androidx.compose.material.icons.rounded.Warning
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.ExtendedFloatingActionButton
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.EngineSettings
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.TexturePack
import com.dfdx047.dragonrage.data.formatBytes
import com.dfdx047.dragonrage.ui.components.EmptyState
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.theme.Dbz

private const val BT3_HD_PACK_URL = "https://www.mediafire.com/file/2jm75b9v163tieg/Dragon_Ball_Z_-Budokai_Tenkaichi_3.rar/file?action=check"
private const val BT4_REPO_URL = "https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp"
private const val BT4_HD_PART1_URL = "https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp/releases/download/bt4-hd-textures-v1.0-light/BT4-HD-Light-v1.0.zip.001"
private const val BT4_HD_PART2_URL = "https://github.com/NauTaro/DBZ-BT4-Tag-Team-Decomp/releases/download/bt4-hd-textures-v1.0-light/BT4-HD-Light-v1.0.zip.002"

private const val BT3_NEED_BYTES = 14L * 1024L * 1024L * 1024L // ~14 GB unpacked safety margin
private const val BT4_UNPACKED_BYTES = 20L * 1024L * 1024L * 1024L // ~19.8 GB unpacked (48,739 .dds)
private const val BT4_AUTO_NEED_BYTES = 23L * 1024L * 1024L * 1024L // ~2.54 GB download + ~19.8 GB unpacked

private data class SpaceWarnPrompt(
    val title: String,
    val neededBytes: Long,
    val freeBytes: Long,
    val note: String,
    val onConfirm: () -> Unit,
)

@Composable
fun TexturesScreen(vm: AppViewModel) {
    val packs by vm.texturePacks.collectAsStateWithLifecycle()
    val settings by vm.engineSettings.collectAsStateWithLifecycle()
    val busy by vm.busy.collectAsStateWithLifecycle()
    val uriHandler = LocalUriHandler.current
    val bt4 = vm.game == Game.BT4
    var freeBytes by remember { mutableStateOf(vm.freeSpaceBytes()) }
    var usedTexBytes by remember { mutableStateOf(0L) }
    var hasAnyTex by remember { mutableStateOf(packs.isNotEmpty()) }
    androidx.compose.runtime.LaunchedEffect(packs, busy) {
        if (busy == null) {
            val stats = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.IO) {
                Triple(vm.freeSpaceBytes(), vm.texturesUsedBytes(), vm.hasAnyTextureData())
            }
            freeBytes = stats.first
            usedTexBytes = stats.second
            hasAnyTex = stats.third
        }
    }
    val recommendedNeed = if (bt4) BT4_UNPACKED_BYTES else BT3_NEED_BYTES
    val lowSpace = freeBytes < recommendedNeed

    // Multi-document picker supports BOTH single .zip AND split .zip.001 + .zip.002!
    val pick = rememberLauncherForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { uris ->
        if (uris.isNotEmpty()) vm.importTexturePacks(uris)
    }
    var toDelete by remember { mutableStateOf<TexturePack?>(null) }
    var askDeleteAll by remember { mutableStateOf(false) }
    var spacePrompt by remember { mutableStateOf<SpaceWarnPrompt?>(null) }

    Box(Modifier.fillMaxSize()) {
        LazyColumn(
            contentPadding = PaddingValues(start = 16.dp, end = 16.dp, bottom = 96.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            item { ScreenTitle(stringResource(R.string.textures_title), stringResource(R.string.textures_sub)) }

            // Storage check banner
            item {
                val accent = if (lowSpace) MaterialTheme.colorScheme.error else Dbz.ShenronGreen
                SectionCard(stringResource(R.string.tex_storage_title), Icons.Rounded.SdStorage, accent = accent) {
                    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        if (lowSpace) Icon(Icons.Rounded.Warning, null, tint = MaterialTheme.colorScheme.error, modifier = Modifier.size(18.dp))
                        Text(
                            stringResource(R.string.tex_storage_summary, formatBytes(freeBytes), formatBytes(recommendedNeed)),
                            style = MaterialTheme.typography.bodyMedium,
                            fontWeight = if (lowSpace) FontWeight.SemiBold else FontWeight.Normal,
                            color = if (lowSpace) MaterialTheme.colorScheme.error else MaterialTheme.colorScheme.onSurfaceVariant,
                        )
                    }
                    if (lowSpace) {
                        Text(
                            stringResource(R.string.tex_storage_low_warn, formatBytes(recommendedNeed), formatBytes(freeBytes)),
                            style = MaterialTheme.typography.bodySmall,
                            color = MaterialTheme.colorScheme.error,
                        )
                    }
                    if (hasAnyTex) {
                        OutlinedButton(
                            onClick = { askDeleteAll = true },
                            colors = androidx.compose.material3.ButtonDefaults.outlinedButtonColors(
                                contentColor = MaterialTheme.colorScheme.error,
                            ),
                            modifier = Modifier.fillMaxWidth(),
                        ) {
                            Icon(Icons.Rounded.Delete, null, Modifier.size(18.dp))
                            Spacer(Modifier.size(8.dp))
                            Text(
                                if (usedTexBytes > 0L) {
                                    "Apagar todas as texturas (${formatBytes(usedTexBytes)})"
                                } else {
                                    "Apagar todas as texturas"
                                }
                            )
                        }
                    }
                }
            }

            // Use texture packs ON/OFF toggle right below storage (easy access for BT3 & BT4!)
            item {
                SectionCard(stringResource(R.string.textures_use), Icons.Rounded.Texture, accent = Dbz.KiBlue) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(
                            stringResource(R.string.textures_use_text),
                            style = MaterialTheme.typography.bodyMedium,
                            color = MaterialTheme.colorScheme.onSurfaceVariant,
                            modifier = Modifier.weight(1f),
                        )
                        Switch(
                            checked = (settings[EngineSettings.TEXTURE_PACK] ?: 1) != 0,
                            onCheckedChange = { vm.setting(EngineSettings.TEXTURE_PACK, if (it) 1 else 0) },
                        )
                    }
                }
            }

            // Direct Official Texture Pack Download Card (BT3 MediaFire / BT4 2-part GitHub NauTaro)
            item {
                SectionCard(
                    stringResource(if (bt4) R.string.tex_direct_bt4_title else R.string.tex_direct_bt3_title),
                    Icons.Rounded.Download,
                    accent = Dbz.SaiyanGold,
                ) {
                    if (bt4) {
                        Text(
                            stringResource(R.string.tex_direct_bt4_desc),
                            style = MaterialTheme.typography.bodyMedium,
                            color = MaterialTheme.colorScheme.onSurfaceVariant,
                        )
                        Button(
                            onClick = {
                                spacePrompt = SpaceWarnPrompt(
                                    title = "Baixar e Extrair BT4 HD Light v1.0",
                                    neededBytes = BT4_AUTO_NEED_BYTES,
                                    freeBytes = vm.freeSpaceBytes(),
                                    note = "Serão baixadas a Parte 1 (1,27 GB) e a Parte 2 (1,27 GB) do repositório oficial NauTaro e extraídas automaticamente para textures/ (~19,8 GB final · 48.739 texturas). Os arquivos temporários são apagados ao concluir.",
                                    onConfirm = {
                                        vm.downloadSplitTexturePack(
                                            urls = listOf(BT4_HD_PART1_URL, BT4_HD_PART2_URL),
                                            name = "BT4-HD-Light-v1.0",
                                            requiredBytes = BT4_AUTO_NEED_BYTES,
                                        )
                                    },
                                )
                            },
                            modifier = Modifier.fillMaxWidth(),
                        ) {
                            Icon(Icons.Rounded.Download, null, Modifier.size(18.dp))
                            Spacer(Modifier.size(8.dp))
                            Text(stringResource(R.string.tex_direct_bt4_auto))
                        }
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                            FilledTonalButton(
                                onClick = {
                                    spacePrompt = SpaceWarnPrompt(
                                        title = "Baixar Parte 1 (BT4 HD Light)",
                                        neededBytes = BT4_UNPACKED_BYTES,
                                        freeBytes = vm.freeSpaceBytes(),
                                        note = "Após baixar a Parte 1 (.zip.001) e a Parte 2 (.zip.002), toque em \"Extrair .zip\" e selecione OS DOIS arquivos juntos (segure em cima do primeiro para marcar ambos): o DragonRage extrai automaticamente!",
                                        onConfirm = { runCatching { uriHandler.openUri(BT4_HD_PART1_URL) } },
                                    )
                                },
                                modifier = Modifier.weight(1f),
                            ) { Text("Parte 1 (.001)") }
                            FilledTonalButton(
                                onClick = { runCatching { uriHandler.openUri(BT4_HD_PART2_URL) } },
                                modifier = Modifier.weight(1f),
                            ) { Text("Parte 2 (.002)") }
                        }
                        Card(
                            colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHighest),
                            shape = MaterialTheme.shapes.medium,
                        ) {
                            Row(
                                Modifier.fillMaxWidth().padding(10.dp),
                                horizontalArrangement = Arrangement.spacedBy(8.dp),
                                verticalAlignment = Alignment.Top,
                            ) {
                                Icon(Icons.Rounded.Warning, null, tint = Dbz.SaiyanGold, modifier = Modifier.size(18.dp))
                                Text(
                                    stringResource(R.string.tex_bt4_split_guide),
                                    style = MaterialTheme.typography.bodySmall,
                                    color = MaterialTheme.colorScheme.onSurface,
                                )
                            }
                        }
                        OutlinedButton(
                            onClick = { runCatching { uriHandler.openUri(BT4_REPO_URL) } },
                            modifier = Modifier.fillMaxWidth(),
                        ) {
                            Icon(Icons.AutoMirrored.Rounded.OpenInNew, null, Modifier.size(16.dp))
                            Spacer(Modifier.size(6.dp))
                            Text("GitHub oficial (NauTaro / BT4 Decomp)")
                        }
                    } else {
                        Text(
                            stringResource(R.string.tex_direct_bt3_desc),
                            style = MaterialTheme.typography.bodyMedium,
                            color = MaterialTheme.colorScheme.onSurfaceVariant,
                        )
                        Button(
                            onClick = {
                                spacePrompt = SpaceWarnPrompt(
                                    title = "Baixar Pack de Texturas HD (BT3)",
                                    neededBytes = BT3_NEED_BYTES,
                                    freeBytes = vm.freeSpaceBytes(),
                                    note = "O link abrirá o MediaFire oficial do pack de texturas HD do BT3 (.rar ou .zip). Após baixar, importe diretamente pelo botão abaixo — o DragonRage extrai .rar e .zip nativamente com aceleração ARM NEON, retomada automática e validação final (~13–14 GB extraídos).",
                                    onConfirm = { runCatching { uriHandler.openUri(BT3_HD_PACK_URL) } },
                                )
                            },
                            modifier = Modifier.fillMaxWidth(),
                        ) {
                            Icon(Icons.Rounded.Download, null, Modifier.size(18.dp))
                            Spacer(Modifier.size(8.dp))
                            Text(stringResource(R.string.tex_direct_bt3_btn))
                        }
                    }
                    FilledTonalButton(
                        onClick = { pick.launch(arrayOf("*/*")) },
                        modifier = Modifier.fillMaxWidth(),
                    ) {
                        Icon(Icons.Rounded.FolderZip, null, Modifier.size(18.dp))
                        Spacer(Modifier.size(8.dp))
                        Text(stringResource(R.string.tex_extract_zip_btn))
                    }
                }
            }

            item {
                SectionCard(stringResource(R.string.textures_help_title), Icons.AutoMirrored.Rounded.HelpOutline, accent = Dbz.KiBlue) {
                    Text(stringResource(R.string.textures_help, vm.game.serial), style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    Text(stringResource(R.string.textures_help_log), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    FilledTonalButton(onClick = { vm.exportLogAndShare() }) {
                        Icon(Icons.Rounded.BugReport, null, Modifier.size(18.dp))
                        Spacer(Modifier.size(6.dp))
                        Text(stringResource(R.string.log_export))
                    }
                }
            }
            if (packs.isEmpty()) {
                item {
                    EmptyState(
                        Icons.Rounded.Texture,
                        stringResource(R.string.textures_empty),
                        stringResource(R.string.textures_empty_text),
                    )
                }
            }
            items(packs, key = { it.dir.path }) { p ->
                PackCard(p, onToggle = { vm.setPackEnabled(p, it) }, onDelete = { toDelete = p })
            }
        }
        ExtendedFloatingActionButton(
            onClick = { pick.launch(arrayOf("*/*")) },
            icon = { Icon(Icons.Rounded.Add, null) },
            text = { Text(stringResource(R.string.add_pack)) },
            modifier = Modifier.align(Alignment.BottomEnd).padding(16.dp),
        )
    }

    spacePrompt?.let { sp ->
        val enough = sp.freeBytes >= sp.neededBytes
        AlertDialog(
            onDismissRequest = { spacePrompt = null },
            icon = { Icon(if (enough) Icons.Rounded.SdStorage else Icons.Rounded.Warning, null, tint = if (enough) Dbz.SaiyanGold else MaterialTheme.colorScheme.error) },
            title = { Text(sp.title) },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        "Espaço necessário: ${formatBytes(sp.neededBytes)}\nEspaço livre no aparelho: ${formatBytes(sp.freeBytes)}",
                        fontWeight = FontWeight.SemiBold,
                        color = if (enough) MaterialTheme.colorScheme.onSurface else MaterialTheme.colorScheme.error,
                    )
                    if (!enough) {
                        Text(
                            "Atenção: você pode ficar sem espaço durante a extração! Libere espaço antes de extrair para evitar erro.",
                            color = MaterialTheme.colorScheme.error,
                            style = MaterialTheme.typography.bodySmall,
                        )
                    }
                    Text(sp.note, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                }
            },
            confirmButton = {
                Button(onClick = { val go = sp.onConfirm; spacePrompt = null; go() }) {
                    Text(if (enough) "Continuar" else "Continuar mesmo assim")
                }
            },
            dismissButton = {
                TextButton(onClick = { spacePrompt = null }) { Text(stringResource(R.string.cancel)) }
            },
        )
    }

    toDelete?.let { p ->
        AlertDialog(
            onDismissRequest = { toDelete = null },
            title = { Text(stringResource(R.string.delete_q, p.name)) },
            text = { Text(stringResource(R.string.delete_pack_text, formatBytes(p.bytes))) },
            confirmButton = { TextButton(onClick = { toDelete = null; vm.deletePack(p) }) { Text(stringResource(R.string.delete)) } },
            dismissButton = { TextButton(onClick = { toDelete = null }) { Text(stringResource(R.string.cancel)) } },
        )
    }

    if (askDeleteAll) {
        AlertDialog(
            onDismissRequest = { askDeleteAll = false },
            icon = { Icon(Icons.Rounded.Delete, null, tint = MaterialTheme.colorScheme.error) },
            title = { Text("Apagar todas as texturas?") },
            text = {
                Text(
                    "Isso removerá TODOS os packs de textura instalados, extrações incompletas e arquivos temporários deste jogo, liberando cerca de ${formatBytes(usedTexBytes)}. Essa ação não pode ser desfeita.",
                )
            },
            confirmButton = {
                Button(
                    onClick = {
                        askDeleteAll = false
                        vm.deleteAllTexturePacks()
                    },
                    colors = androidx.compose.material3.ButtonDefaults.buttonColors(
                        containerColor = MaterialTheme.colorScheme.error,
                        contentColor = MaterialTheme.colorScheme.onError,
                    ),
                ) { Text("Apagar tudo") }
            },
            dismissButton = {
                TextButton(onClick = { askDeleteAll = false }) { Text(stringResource(R.string.cancel)) }
            },
        )
    }
}

@Composable
private fun PackCard(p: TexturePack, onToggle: (Boolean) -> Unit, onDelete: () -> Unit) {
    Card(
        shape = MaterialTheme.shapes.large,
        colors = CardDefaults.cardColors(
            containerColor = if (p.enabled) MaterialTheme.colorScheme.surfaceContainerHigh else MaterialTheme.colorScheme.surfaceContainerLow,
        ),
    ) {
        Row(Modifier.fillMaxWidth().padding(start = 18.dp, end = 8.dp, top = 12.dp, bottom = 12.dp), verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(p.name, style = MaterialTheme.typography.titleMedium, maxLines = 2, overflow = TextOverflow.Ellipsis)
                Text(
                    stringResource(R.string.pack_info, p.textures, formatBytes(p.bytes)) + if (p.enabled) "" else " · " + stringResource(R.string.pack_off),
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
            Switch(checked = p.enabled, onCheckedChange = onToggle)
            Spacer(Modifier.size(4.dp))
            IconButton(onClick = onDelete) { Icon(Icons.Rounded.Delete, stringResource(R.string.delete)) }
        }
    }
}

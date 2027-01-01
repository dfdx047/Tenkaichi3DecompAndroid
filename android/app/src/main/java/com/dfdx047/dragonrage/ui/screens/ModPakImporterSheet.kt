// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.screens

import android.net.Uri
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.CheckBox
import androidx.compose.material.icons.rounded.CheckBoxOutlineBlank
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.Download
import androidx.compose.material.icons.rounded.FolderOpen
import androidx.compose.material.icons.rounded.Search
import androidx.compose.material.icons.rounded.Storage
import androidx.compose.material.icons.rounded.ViewInAr
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.FilterChip
import androidx.compose.material3.FilterChipDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.ModPakImporter
import com.dfdx047.dragonrage.data.StudioCharacterSpec
import com.dfdx047.dragonrage.data.StudioStorage
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.theme.Dbz
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

/**
 * Native 1-Click Modded Character Importer overlay (ISO / CHD / AFS / PAK / ZIP / 7Z / RAR / DRMOD).
 * Anchored on the right half on 16:9 (RP5) so the user sees the LIVE 3D Cyclorama preview on the left
 * immediately upon tapping any .pak in the list! On 1:1 (RG Cube) docks cleanly at the bottom half.
 */
@Composable
fun ModPakImporterPanel(
    game: Game,
    storage: StudioStorage,
    splitView: Boolean,
    onPreviewPakPath: (String, String) -> Unit, // (tempPakAbsPath, message)
    onImported: (List<StudioCharacterSpec>, String) -> Unit,
    onClose: () -> Unit,
) {
    val ctx = LocalContext.current
    val scope = rememberCoroutineScope()

    var busy by remember { mutableStateOf(false) }
    var statusMsg by remember { mutableStateOf<String?>(null) }
    var session by remember { mutableStateOf<ModPakImporter.ScanSession?>(null) }
    var search by remember { mutableStateOf("") }
    var heroesOnly by remember { mutableStateOf(true) }
    var activeAfs by remember { mutableStateOf<String?>(null) }
    val selectedIds = remember { mutableStateListOf<String>() }

    fun openUri(uri: Uri) {
        scope.launch {
            busy = true
            statusMsg = ctx.getString(R.string.studio_import_scanning)
            selectedIds.clear()
            runCatching {
                withContext(Dispatchers.IO) { ModPakImporter.scanUri(ctx, uri) }
            }.onSuccess { s ->
                session = s
                activeAfs = null
                statusMsg = "${s.displayName} · ${s.candidates.count { it.likelyHero }} / ${s.candidates.size}"
            }.onFailure { e ->
                statusMsg = e.message ?: "Error"
            }
            busy = false
        }
    }

    fun scanInstalled() {
        scope.launch {
            busy = true
            statusMsg = ctx.getString(R.string.studio_import_scanning)
            selectedIds.clear()
            runCatching {
                withContext(Dispatchers.IO) { ModPakImporter.scanInstalledDisc(ctx, storage.paths, game) }
            }.onSuccess { s ->
                session = s
                activeAfs = null
                statusMsg = "${s.displayName} · ${s.candidates.count { it.likelyHero }} / ${s.candidates.size}"
            }.onFailure { e ->
                statusMsg = e.message ?: "Error"
            }
            busy = false
        }
    }

    fun previewCandidate(cand: ModPakImporter.PakCandidate) {
        val s = session ?: return
        scope.launch {
            busy = true
            runCatching {
                withContext(Dispatchers.IO) {
                    val tmp = File(ModPakImporter.previewCacheDir(ctx), "prev_${cand.id.hashCode()}.pak")
                    ModPakImporter.extractCandidateToFile(ctx, s, cand, tmp)
                    if (!ModPakImporter.isValidCharacterPakFile(tmp)) {
                        tmp.delete()
                        throw IllegalArgumentException(ctx.getString(R.string.studio_import_preview_bad, cand.rawName))
                    }
                    tmp.absolutePath
                }
            }.onSuccess { path ->
                val msg = ctx.getString(R.string.studio_import_preview_ok, cand.friendlyName)
                statusMsg = msg
                onPreviewPakPath(path, msg)
            }.onFailure { e ->
                statusMsg = e.message ?: "Invalid .pak"
            }
            busy = false
        }
    }

    fun importCandidates(list: List<ModPakImporter.PakCandidate>) {
        val s = session ?: return
        if (list.isEmpty()) return
        scope.launch {
            busy = true
            runCatching {
                withContext(Dispatchers.IO) {
                    list.map { cand ->
                        ModPakImporter.installCandidateAsAddon(ctx, storage, s, cand)
                    }
                }
            }.onSuccess { imported ->
                val msg = if (imported.size == 1) {
                    ctx.getString(R.string.studio_import_success_one, imported.first().name, game.id.uppercase())
                } else {
                    ctx.getString(R.string.studio_import_success_multi, imported.size, game.id.uppercase())
                }
                selectedIds.clear()
                onImported(imported, msg)
            }.onFailure { e ->
                statusMsg = e.message ?: "Import failed"
            }
            busy = false
        }
    }

    val pickSource = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) openUri(uri)
    }

    val curSession = session
    val allCandidates = curSession?.candidates.orEmpty()
    val heroCount = allCandidates.count { it.likelyHero }
    val filtered = remember(curSession, search, heroesOnly, activeAfs) {
        allCandidates.filter { c ->
            (!heroesOnly || c.likelyHero) &&
                (activeAfs == null || c.afsName == activeAfs) &&
                (search.isBlank() || c.friendlyName.contains(search, true) || c.rawName.contains(search, true))
        }
    }

    // Translucent panel anchored so 3D Showroom stays visible live on the left (RP5) or top (RG Cube)!
    Box(Modifier.fillMaxSize()) {
        Surface(
            color = Color(0xEC0C1324),
            shape = RoundedCornerShape(18.dp),
            border = BorderStroke(1.5.dp, Dbz.SaiyanGold.copy(alpha = 0.65f)),
            modifier = if (splitView) {
                Modifier
                    .align(Alignment.CenterEnd)
                    .fillMaxWidth(0.46f)
                    .fillMaxHeight()
                    .padding(top = 64.dp, bottom = 10.dp, end = 12.dp)
            } else {
                Modifier
                    .align(Alignment.BottomCenter)
                    .fillMaxWidth()
                    .fillMaxHeight(0.64f)
                    .padding(horizontal = 8.dp, vertical = 8.dp)
            },
        ) {
            Column(
                Modifier.fillMaxSize().padding(12.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                // Header
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Icon(Icons.Rounded.Download, null, tint = Dbz.SaiyanGold, modifier = Modifier.size(20.dp))
                    Spacer(Modifier.width(6.dp))
                    Text(
                        text = stringResource(R.string.studio_import_title),
                        style = MaterialTheme.typography.titleSmall,
                        fontWeight = FontWeight.Black,
                        color = Dbz.SaiyanGold,
                        modifier = Modifier.weight(1f),
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis,
                    )
                    IconButton(onClick = onClose, modifier = Modifier.size(30.dp)) {
                        Icon(Icons.Rounded.Close, stringResource(R.string.studio_close), tint = Color.White, modifier = Modifier.size(18.dp))
                    }
                }

                // Source Buttons (Pick ISO/CHD/AFS/PAK/ZIP/7Z/RAR OR Browse Installed Game AFS)
                Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    Button(
                        onClick = { pickSource.launch(arrayOf("*/*")) },
                        colors = ButtonDefaults.buttonColors(containerColor = Dbz.SaiyanGold, contentColor = Color.Black),
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 6.dp),
                        modifier = Modifier.weight(1f).gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Icon(Icons.Rounded.FolderOpen, null, Modifier.size(16.dp))
                        Spacer(Modifier.width(4.dp))
                        Text(
                            stringResource(R.string.studio_import_pick_file),
                            style = MaterialTheme.typography.labelSmall,
                            fontWeight = FontWeight.Black,
                            maxLines = 2,
                        )
                    }
                    OutlinedButton(
                        onClick = ::scanInstalled,
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 6.dp),
                        modifier = Modifier.weight(1f).gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Icon(Icons.Rounded.Storage, null, Modifier.size(16.dp))
                        Spacer(Modifier.width(4.dp))
                        Text(
                            stringResource(R.string.studio_import_scan_installed, game.id.uppercase()),
                            style = MaterialTheme.typography.labelSmall,
                            fontWeight = FontWeight.Bold,
                            maxLines = 2,
                        )
                    }
                }

                if (busy) {
                    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        CircularProgressIndicator(modifier = Modifier.size(18.dp), strokeWidth = 2.dp, color = Dbz.SaiyanGold)
                        Text(statusMsg ?: stringResource(R.string.studio_import_scanning), style = MaterialTheme.typography.labelSmall, color = Dbz.KiBlue)
                    }
                } else if (statusMsg != null) {
                    Text(statusMsg!!, style = MaterialTheme.typography.labelSmall, color = Dbz.KiBlue, maxLines = 2)
                }

                if (curSession != null) {
                    // Search + Hero Filter Toggle
                    OutlinedTextField(
                        value = search,
                        onValueChange = { search = it },
                        singleLine = true,
                        leadingIcon = { Icon(Icons.Rounded.Search, null, Modifier.size(18.dp)) },
                        placeholder = { Text(stringResource(R.string.studio_import_search_hint), style = MaterialTheme.typography.bodySmall) },
                        modifier = Modifier.fillMaxWidth(),
                    )

                    LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        item {
                            FilterChip(
                                selected = heroesOnly,
                                onClick = { heroesOnly = true },
                                label = { Text(stringResource(R.string.studio_import_filter_heroes, heroCount), maxLines = 1) },
                                colors = FilterChipDefaults.filterChipColors(selectedContainerColor = Dbz.ShenronGreen, selectedLabelColor = Color.Black),
                            )
                        }
                        item {
                            FilterChip(
                                selected = !heroesOnly,
                                onClick = { heroesOnly = false },
                                label = { Text(stringResource(R.string.studio_import_filter_all, allCandidates.size), maxLines = 1) },
                                colors = FilterChipDefaults.filterChipColors(selectedContainerColor = Dbz.KiBlue, selectedLabelColor = Color.Black),
                            )
                        }
                        if (curSession.afsNames.size > 1) {
                            item {
                                FilterChip(
                                    selected = activeAfs == null,
                                    onClick = { activeAfs = null },
                                    label = { Text(stringResource(R.string.studio_import_all_afs), maxLines = 1) },
                                )
                            }
                            items(curSession.afsNames) { afs ->
                                FilterChip(
                                    selected = activeAfs == afs,
                                    onClick = { activeAfs = afs },
                                    label = { Text(afs, maxLines = 1) },
                                )
                            }
                        }
                    }

                    // Candidate List
                    if (filtered.isEmpty()) {
                        Box(Modifier.weight(1f).fillMaxWidth(), contentAlignment = Alignment.Center) {
                            Text(
                                stringResource(R.string.studio_import_no_matches),
                                style = MaterialTheme.typography.bodySmall,
                                color = Color(0xFFB8C4DA),
                            )
                        }
                    } else {
                        LazyColumn(
                            modifier = Modifier.weight(1f).fillMaxWidth(),
                            verticalArrangement = Arrangement.spacedBy(6.dp),
                        ) {
                            items(filtered.take(250), key = { it.id }) { cand ->
                                val checked = cand.id in selectedIds
                                val kb = (cand.sizeBytes / 1024L).coerceAtLeast(1L)
                                val sizeLabel = if (kb >= 1024L) String.format("%.1f MB", kb / 1024f) else "$kb KB"
                                Surface(
                                    color = if (checked) Dbz.SaiyanGold.copy(alpha = 0.16f) else Color(0xFF141D35),
                                    shape = RoundedCornerShape(10.dp),
                                    border = BorderStroke(1.dp, if (checked) Dbz.SaiyanGold else Color.White.copy(alpha = 0.12f)),
                                    modifier = Modifier.fillMaxWidth(),
                                ) {
                                    Row(
                                        Modifier
                                            .fillMaxWidth()
                                            .clickable { previewCandidate(cand) }
                                            .padding(horizontal = 8.dp, vertical = 6.dp),
                                        verticalAlignment = Alignment.CenterVertically,
                                        horizontalArrangement = Arrangement.spacedBy(6.dp),
                                    ) {
                                        IconButton(
                                            onClick = {
                                                if (checked) selectedIds.remove(cand.id) else selectedIds.add(cand.id)
                                            },
                                            modifier = Modifier.size(28.dp),
                                        ) {
                                            Icon(
                                                if (checked) Icons.Rounded.CheckBox else Icons.Rounded.CheckBoxOutlineBlank,
                                                null,
                                                tint = if (checked) Dbz.SaiyanGold else Color.White.copy(alpha = 0.65f),
                                                modifier = Modifier.size(18.dp),
                                            )
                                        }
                                        Column(Modifier.weight(1f)) {
                                            Text(
                                                cand.friendlyName,
                                                style = MaterialTheme.typography.labelMedium,
                                                fontWeight = FontWeight.Bold,
                                                color = Color.White,
                                                maxLines = 1,
                                                overflow = TextOverflow.Ellipsis,
                                            )
                                            Text(
                                                "${cand.rawName} · $sizeLabel · ${cand.afsName}",
                                                style = MaterialTheme.typography.labelSmall,
                                                color = Color(0xFFA7B5D0),
                                                maxLines = 1,
                                                overflow = TextOverflow.Ellipsis,
                                            )
                                        }
                                        OutlinedButton(
                                            onClick = { previewCandidate(cand) },
                                            contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                                            modifier = Modifier.height(30.dp),
                                        ) {
                                            Icon(Icons.Rounded.ViewInAr, null, Modifier.size(14.dp))
                                            Spacer(Modifier.width(3.dp))
                                            Text(stringResource(R.string.studio_import_preview_3d), style = MaterialTheme.typography.labelSmall)
                                        }
                                        Button(
                                            onClick = { importCandidates(listOf(cand)) },
                                            colors = ButtonDefaults.buttonColors(containerColor = Dbz.ShenronGreen, contentColor = Color.Black),
                                            contentPadding = PaddingValues(horizontal = 9.dp, vertical = 2.dp),
                                            modifier = Modifier.height(30.dp),
                                        ) {
                                            Text(stringResource(R.string.studio_import_one), style = MaterialTheme.typography.labelSmall, fontWeight = FontWeight.Black)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Multi-Select Batch Import Bar
                    if (selectedIds.isNotEmpty()) {
                        Button(
                            onClick = {
                                val picks = allCandidates.filter { it.id in selectedIds }
                                importCandidates(picks)
                            },
                            colors = ButtonDefaults.buttonColors(containerColor = Dbz.ShenronGreen, contentColor = Color.Black),
                            modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(10.dp)),
                        ) {
                            Icon(Icons.Rounded.Download, null, Modifier.size(18.dp))
                            Spacer(Modifier.width(6.dp))
                            Text(
                                stringResource(R.string.studio_import_selected, selectedIds.size),
                                fontWeight = FontWeight.Black,
                            )
                        }
                    }
                } else {
                    Box(Modifier.weight(1f).fillMaxWidth().padding(8.dp), contentAlignment = Alignment.Center) {
                        Text(
                            stringResource(R.string.studio_import_empty, game.id.uppercase()),
                            style = MaterialTheme.typography.bodySmall,
                            color = Color(0xFFB8C4DA),
                        )
                    }
                }
            }
        }
    }
}

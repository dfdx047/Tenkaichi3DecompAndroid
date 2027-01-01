// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.screens

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Delete
import androidx.compose.material.icons.rounded.Download
import androidx.compose.material.icons.rounded.History
import androidx.compose.material.icons.rounded.Restore
import androidx.compose.material.icons.rounded.Save
import androidx.compose.material.icons.rounded.Upload
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.Bt2ViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.SaveManager
import com.dfdx047.dragonrage.data.formatBytes
import com.dfdx047.dragonrage.ui.components.HelpButton
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.theme.Dbz
import java.text.DateFormat
import java.util.Date

@Composable
fun SavesScreen(vm: AppViewModel) = SavesPage(vm.saveManager)

@Composable
fun Bt2SavesScreen(vm: Bt2ViewModel) = SavesPage(vm.saveManager)

/** The Saves page: the memory card's files, Export and Import (.zip), and the copies kept before each import. */
@Composable
private fun SavesPage(m: SaveManager) {
    val files by m.files.collectAsStateWithLifecycle()
    val backups by m.backups.collectAsStateWithLifecycle()
    val busy by m.busy.collectAsStateWithLifecycle()
    val export = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/zip")) { uri -> uri?.let { m.export(it) } }
    var importUri by remember { mutableStateOf<android.net.Uri?>(null) }
    val import = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> importUri = uri }
    var restore by remember { mutableStateOf<SaveManager.Backup?>(null) }
    LaunchedEffect(Unit) { m.refresh() }
    val date = remember { DateFormat.getDateTimeInstance(DateFormat.SHORT, DateFormat.SHORT) }

    Column(
        Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 16.dp).padding(bottom = 24.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        ScreenTitle(stringResource(R.string.nav_saves), stringResource(R.string.saves_sub))

        SectionCard(stringResource(R.string.saves_card), Icons.Rounded.Save, accent = Dbz.SaiyanGold) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    stringResource(R.string.saves_short), style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant, modifier = Modifier.weight(1f),
                )
                HelpButton(stringResource(R.string.nav_saves), stringResource(R.string.saves_help))
            }
            if (busy) LinearProgressIndicator(Modifier.fillMaxWidth())
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                FilledTonalButton(onClick = { export.launch(m.exportName()) }, enabled = !busy && files.isNotEmpty()) {
                    Icon(Icons.Rounded.Download, null, Modifier.size(18.dp)); Spacer(Modifier.size(6.dp)); Text(stringResource(R.string.saves_export))
                }
                OutlinedButton(onClick = { import.launch(arrayOf("application/zip", "application/x-zip-compressed", "application/octet-stream")) }, enabled = !busy) {
                    Icon(Icons.Rounded.Upload, null, Modifier.size(18.dp)); Spacer(Modifier.size(6.dp)); Text(stringResource(R.string.saves_import))
                }
            }
            HorizontalDivider()
            if (files.isEmpty()) {
                Text(stringResource(R.string.saves_empty), style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            } else {
                Text(stringResource(R.string.saves_count, files.size, formatBytes(files.sumOf { it.size })), style = MaterialTheme.typography.titleSmall)
                files.take(30).forEach { f ->
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(f.name, style = MaterialTheme.typography.bodyMedium, maxLines = 1, overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f))
                        Text(formatBytes(f.size) + " · " + date.format(Date(f.modified)), style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                }
                if (files.size > 30) Text("+${files.size - 30}", style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }

        SectionCard(stringResource(R.string.saves_backups), Icons.Rounded.History, accent = MaterialTheme.colorScheme.secondary) {
            Text(stringResource(R.string.saves_backups_short), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            if (backups.isEmpty()) {
                Text(stringResource(R.string.saves_backups_none), style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
            backups.forEach { b ->
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        Text(b.label.replace('_', ' '), style = MaterialTheme.typography.bodyMedium)
                        Text(stringResource(R.string.saves_count, b.files, formatBytes(b.bytes)), style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                    TextButton(onClick = { restore = b }, enabled = !busy) {
                        Icon(Icons.Rounded.Restore, null, Modifier.size(18.dp)); Spacer(Modifier.size(4.dp)); Text(stringResource(R.string.saves_restore))
                    }
                    IconButton(onClick = { m.delete(b) }, enabled = !busy) { Icon(Icons.Rounded.Delete, stringResource(R.string.remove)) }
                }
            }
        }
    }

    importUri?.let { uri ->
        AlertDialog(
            onDismissRequest = { importUri = null },
            title = { Text(stringResource(R.string.saves_import_q)) },
            text = { Text(stringResource(R.string.saves_import_q_text)) },
            confirmButton = { TextButton(onClick = { importUri = null; m.import(uri) }) { Text(stringResource(R.string.saves_import)) } },
            dismissButton = { TextButton(onClick = { importUri = null }) { Text(stringResource(R.string.cancel)) } },
        )
    }
    restore?.let { b ->
        AlertDialog(
            onDismissRequest = { restore = null },
            title = { Text(stringResource(R.string.saves_restore_q)) },
            text = { Text(stringResource(R.string.saves_import_q_text)) },
            confirmButton = { TextButton(onClick = { restore = null; m.restore(b) }) { Text(stringResource(R.string.saves_restore)) } },
            dismissButton = { TextButton(onClick = { restore = null }) { Text(stringResource(R.string.cancel)) } },
        )
    }
}

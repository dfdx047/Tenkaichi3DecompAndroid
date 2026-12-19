package com.dfdx047.dragonrage.ui.screens

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.Code
import androidx.compose.material.icons.rounded.Delete
import androidx.compose.material.icons.rounded.Edit
import androidx.compose.material.icons.rounded.Extension
import androidx.compose.material.icons.rounded.KeyboardArrowDown
import androidx.compose.material.icons.rounded.KeyboardArrowUp
import androidx.compose.material.icons.rounded.Landscape
import androidx.compose.material.icons.rounded.MusicNote
import androidx.compose.material.icons.rounded.Person
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.ExtendedFloatingActionButton
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.ScrollableTabRow
import androidx.compose.material3.Switch
import androidx.compose.material3.Tab
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.CharacterMod
import com.dfdx047.dragonrage.data.ExtraItem
import com.dfdx047.dragonrage.data.ExtraKind
import com.dfdx047.dragonrage.data.FileMod
import com.dfdx047.dragonrage.data.ScriptMod
import com.dfdx047.dragonrage.data.formatBytes
import com.dfdx047.dragonrage.ui.components.EmptyState
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.theme.Dbz

@Composable
fun ModsScreen(vm: AppViewModel) {
    val characters by vm.characterMods.collectAsStateWithLifecycle()
    val mods by vm.fileMods.collectAsStateWithLifecycle()
    val stages by vm.stages.collectAsStateWithLifecycle()
    val songs by vm.songs.collectAsStateWithLifecycle()
    val scripts by vm.scriptMods.collectAsStateWithLifecycle()
    var tab by rememberSaveable { mutableIntStateOf(0) }
    val pick = rememberLauncherForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { uris ->
        if (uris.isNotEmpty()) vm.importMod(uris, preferCharacter = (tab == 0))
    }
    var deleteChar by remember { mutableStateOf<CharacterMod?>(null) }
    var deleteMod by remember { mutableStateOf<FileMod?>(null) }
    var deleteExtra by remember { mutableStateOf<Pair<ExtraKind, ExtraItem>?>(null) }
    var deleteScript by remember { mutableStateOf<ScriptMod?>(null) }
    var rename by remember { mutableStateOf<Pair<ExtraKind, ExtraItem>?>(null) }

    Box(Modifier.fillMaxSize()) {
        Column {
            ScreenTitle(stringResource(R.string.mods_title), stringResource(R.string.mods_sub), Modifier.padding(horizontal = 16.dp))
            ScrollableTabRow(selectedTabIndex = tab, containerColor = Color.Transparent, edgePadding = 12.dp) {
                Tab(tab == 0, { tab = 0 }, text = { Text(stringResource(R.string.tab_characters, characters.size)) })
                Tab(tab == 1, { tab = 1 }, text = { Text(stringResource(R.string.tab_stages, stages.size)) })
                Tab(tab == 2, { tab = 2 }, text = { Text(stringResource(R.string.tab_songs, songs.size)) })
                Tab(tab == 3, { tab = 3 }, text = { Text(stringResource(R.string.tab_scripts, scripts.size)) })
                Tab(tab == 4, { tab = 4 }, text = { Text(stringResource(R.string.tab_files, mods.size)) })
            }
            LazyColumn(
                contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 12.dp, bottom = 96.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                when (tab) {
                    0 -> {
                        if (characters.isEmpty()) item {
                            EmptyState(
                                Icons.Rounded.Person, stringResource(R.string.chars_empty),
                                stringResource(R.string.chars_empty_text),
                            )
                        }
                        itemsIndexed(characters, key = { _, m -> m.id }) { _, m ->
                            CharacterModCard(
                                m,
                                onToggle = { vm.setCharacterEnabled(m, it) },
                                onDelete = { deleteChar = m },
                            )
                        }
                    }
                    1, 2 -> {
                        val kind = if (tab == 1) ExtraKind.STAGE else ExtraKind.SONG
                        val list = if (tab == 1) stages else songs
                        if (list.isEmpty()) item {
                            if (kind == ExtraKind.STAGE) {
                                EmptyState(
                                    Icons.Rounded.Landscape, stringResource(R.string.stages_empty),
                                    stringResource(R.string.stages_empty_text),
                                )
                            } else {
                                EmptyState(
                                    Icons.Rounded.MusicNote, stringResource(R.string.songs_empty),
                                    stringResource(R.string.songs_empty_text),
                                )
                            }
                        }
                        itemsIndexed(list, key = { _, it -> it.file.path }) { _, item ->
                            ExtraCard(
                                item, kind,
                                onRename = { rename = kind to item },
                                onDelete = { deleteExtra = kind to item },
                            )
                        }
                    }
                    3 -> {
                        item {
                            Text(
                                stringResource(R.string.scripts_how), style = MaterialTheme.typography.bodySmall,
                                color = MaterialTheme.colorScheme.onSurfaceVariant,
                            )
                        }
                        if (scripts.isEmpty()) item {
                            EmptyState(Icons.Rounded.Code, stringResource(R.string.scripts_empty), stringResource(R.string.scripts_empty_text))
                        }
                        itemsIndexed(scripts, key = { _, m -> m.folder }) { _, m ->
                            ScriptCard(
                                m,
                                onToggle = { vm.setScriptEnabled(m, it) },
                                onDelete = { deleteScript = m },
                            )
                        }
                    }
                    else -> {
                        if (mods.isEmpty()) item {
                            EmptyState(
                                Icons.Rounded.Extension, stringResource(R.string.mods_empty),
                                stringResource(R.string.mods_empty_text),
                            )
                        }
                        itemsIndexed(mods, key = { _, m -> m.id }) { i, m ->
                            ModCard(
                                m, first = i == 0, last = i == mods.lastIndex,
                                onToggle = { vm.setModEnabled(m, it) },
                                onUp = { vm.moveMod(m, -1) }, onDown = { vm.moveMod(m, 1) },
                                onDelete = { deleteMod = m },
                            )
                        }
                    }
                }
            }
        }
        ExtendedFloatingActionButton(
            onClick = { pick.launch(arrayOf("*/*")) },
            icon = { Icon(Icons.Rounded.Add, null) },
            text = { Text(stringResource(R.string.add)) },
            modifier = Modifier.align(Alignment.BottomEnd).padding(16.dp),
        )
    }

    deleteChar?.let { m ->
        ConfirmDelete(stringResource(R.string.delete_mod_q, m.name), onConfirm = { vm.deleteCharacter(m) }, onDismiss = { deleteChar = null })
    }
    deleteMod?.let { m ->
        ConfirmDelete(stringResource(R.string.delete_mod_q, m.name), onConfirm = { vm.deleteMod(m) }, onDismiss = { deleteMod = null })
    }
    deleteScript?.let { m ->
        ConfirmDelete(stringResource(R.string.delete_q, m.name), onConfirm = { vm.deleteScript(m) }, onDismiss = { deleteScript = null })
    }
    deleteExtra?.let { (kind, item) ->
        ConfirmDelete(stringResource(R.string.delete_q, item.displayName), onConfirm = { vm.deleteExtra(kind, item) }, onDismiss = { deleteExtra = null })
    }
    rename?.let { (kind, item) ->
        var text by remember(item) { mutableStateOf(item.displayName) }
        AlertDialog(
            onDismissRequest = { rename = null },
            title = { Text(stringResource(R.string.name_in_game)) },
            text = {
                OutlinedTextField(
                    value = text, onValueChange = { text = it.take(40) }, singleLine = true,
                    supportingText = { Text(stringResource(R.string.name_in_game_hint)) },
                )
            },
            confirmButton = { TextButton(onClick = { rename = null; vm.renameExtra(kind, item, text) }) { Text(stringResource(R.string.save)) } },
            dismissButton = { TextButton(onClick = { rename = null }) { Text(stringResource(R.string.cancel)) } },
        )
    }
}

@Composable
private fun ConfirmDelete(title: String, onConfirm: () -> Unit, onDismiss: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(title) },
        confirmButton = { TextButton(onClick = { onDismiss(); onConfirm() }) { Text(stringResource(R.string.delete)) } },
        dismissButton = { TextButton(onClick = onDismiss) { Text(stringResource(R.string.cancel)) } },
    )
}

@Composable
private fun CharacterModCard(m: CharacterMod, onToggle: (Boolean) -> Unit, onDelete: () -> Unit) {
    Card(
        shape = MaterialTheme.shapes.large,
        colors = CardDefaults.cardColors(
            containerColor = if (m.enabled) MaterialTheme.colorScheme.surfaceContainerHigh else MaterialTheme.colorScheme.surfaceContainerLow,
        ),
    ) {
        Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 4.dp, top = 10.dp, bottom = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.Rounded.Person, null, tint = if (m.enabled) Dbz.SaiyanGold else MaterialTheme.colorScheme.onSurfaceVariant)
            Column(Modifier.weight(1f).padding(start = 12.dp)) {
                Text(m.name, style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                Text(
                    "${m.slotHint} · ${stringResource(R.string.mod_info, m.files, formatBytes(m.bytes))}",
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                )
            }
            Switch(checked = m.enabled, onCheckedChange = onToggle)
            IconButton(onClick = onDelete) { Icon(Icons.Rounded.Delete, stringResource(R.string.delete)) }
        }
    }
}

@Composable
private fun ModCard(
    m: FileMod, first: Boolean, last: Boolean,
    onToggle: (Boolean) -> Unit, onUp: () -> Unit, onDown: () -> Unit, onDelete: () -> Unit,
) {
    Card(
        shape = MaterialTheme.shapes.large,
        colors = CardDefaults.cardColors(
            containerColor = if (m.enabled) MaterialTheme.colorScheme.surfaceContainerHigh else MaterialTheme.colorScheme.surfaceContainerLow,
        ),
    ) {
        Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 4.dp, top = 10.dp, bottom = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(m.name, style = MaterialTheme.typography.titleMedium, maxLines = 2, overflow = TextOverflow.Ellipsis)
                Text(stringResource(R.string.mod_info, m.files, formatBytes(m.bytes)), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
            Column {
                IconButton(onClick = onUp, enabled = !first) { Icon(Icons.Rounded.KeyboardArrowUp, stringResource(R.string.move_up)) }
                IconButton(onClick = onDown, enabled = !last) { Icon(Icons.Rounded.KeyboardArrowDown, stringResource(R.string.move_down)) }
            }
            Switch(checked = m.enabled, onCheckedChange = onToggle)
            IconButton(onClick = onDelete) { Icon(Icons.Rounded.Delete, stringResource(R.string.delete)) }
        }
    }
}

@Composable
private fun ScriptCard(mod: ScriptMod, onToggle: (Boolean) -> Unit, onDelete: () -> Unit) {
    Card(
        shape = MaterialTheme.shapes.large,
        colors = CardDefaults.cardColors(
            containerColor = if (mod.enabled) MaterialTheme.colorScheme.surfaceContainerHigh else MaterialTheme.colorScheme.surfaceContainerLow,
        ),
    ) {
        Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 4.dp, top = 8.dp, bottom = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.Rounded.Code, null, tint = if (mod.enabled) Dbz.KiBlue else MaterialTheme.colorScheme.onSurfaceVariant)
            Column(Modifier.weight(1f).padding(start = 12.dp)) {
                Text(mod.name, style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                Text("mods/${mod.folder}/mod.lua", style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 1, overflow = TextOverflow.Ellipsis)
            }
            Switch(checked = mod.enabled, onCheckedChange = onToggle)
            IconButton(onClick = onDelete) { Icon(Icons.Rounded.Delete, stringResource(R.string.delete)) }
        }
    }
}

@Composable
private fun ExtraCard(item: ExtraItem, kind: ExtraKind, onRename: () -> Unit, onDelete: () -> Unit) {
    Card(shape = MaterialTheme.shapes.large, colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh)) {
        Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 4.dp, top = 8.dp, bottom = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(
                if (kind == ExtraKind.STAGE) Icons.Rounded.Landscape else Icons.Rounded.MusicNote, null,
                tint = if (kind == ExtraKind.STAGE) Dbz.KiBlue else Dbz.ShenronGreen,
            )
            Column(Modifier.weight(1f).padding(start = 12.dp)) {
                Text(item.displayName, style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                Text("${item.file.name} · ${formatBytes(item.bytes)}", style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 1, overflow = TextOverflow.Ellipsis)
            }
            IconButton(onClick = onRename) { Icon(Icons.Rounded.Edit, stringResource(R.string.rename)) }
            IconButton(onClick = onDelete) { Icon(Icons.Rounded.Delete, stringResource(R.string.delete)) }
        }
    }
}

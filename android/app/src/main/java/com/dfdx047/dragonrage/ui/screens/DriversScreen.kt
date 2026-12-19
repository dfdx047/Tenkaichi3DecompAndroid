package com.dfdx047.dragonrage.ui.screens

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.OpenInNew
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.CloudDownload
import androidx.compose.material.icons.rounded.Delete
import androidx.compose.material.icons.rounded.DeveloperBoard
import androidx.compose.material.icons.rounded.Download
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material.icons.rounded.Upload
import androidx.compose.material.icons.rounded.Warning
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.minimumInteractiveComponentSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.DriverFamily
import com.dfdx047.dragonrage.data.DriverSource
import com.dfdx047.dragonrage.data.formatBytes
import com.dfdx047.dragonrage.data.isMaliSx2Gpu
import com.dfdx047.dragonrage.ui.components.HelpButton
import com.dfdx047.dragonrage.ui.components.Hint
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.theme.Dbz

/**
 * Custom Vulkan drivers (Turnip, Qualcomm, PanVK, RADV) loaded through libadrenotools.
 * Active and downloaded drivers appear right at the top for immediate visibility, with
 * automatic activation on download and live fallback detection from the last game run.
 */
@Composable
fun DriversScreen(vm: com.dfdx047.dragonrage.data.DriverHost, note: String? = null) {
    val list by vm.gpuDrivers.collectAsStateWithLifecycle()
    val chosen by vm.gpuDriver.collectAsStateWithLifecycle()
    val gpu by vm.gpuName.collectAsStateWithLifecycle()
    val lists by vm.driverLists.collectAsStateWithLifecycle()
    val runStatus by vm.driverRunStatus.collectAsStateWithLifecycle()
    val pick = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri -> uri?.let { vm.importDriver(it) } }

    val mine = remember(gpu) { DriverFamily.forGpu(gpu) }
    var familyIndex by rememberSaveable(mine) { mutableIntStateOf(mine?.ordinal ?: 0) }
    val family = DriverFamily.entries[familyIndex.coerceIn(0, DriverFamily.entries.size - 1)]
    val sources = remember(family) { DriverSource.of(family) }
    var sourceIndex by rememberSaveable(family) { mutableIntStateOf(0) }
    val source = sources.getOrNull(sourceIndex.coerceIn(0, (sources.size - 1).coerceAtLeast(0)))
    var confirmDelete by remember { mutableStateOf<com.dfdx047.dragonrage.data.GpuDriver?>(null) }
    val uri = LocalUriHandler.current
    val activeDriver = remember(list, chosen) { list.firstOrNull { it.id == chosen } }

    LaunchedEffect(source) { source?.let { vm.loadDrivers(it) } }

    Column(
        Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 16.dp).padding(bottom = 24.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        ScreenTitle(stringResource(R.string.nav_drivers), note ?: stringResource(R.string.drivers_sub_short))

        // 1. Device GPU summary
        SectionCard(gpu.ifEmpty { "GPU ?" }, Icons.Rounded.DeveloperBoard, accent = Dbz.SaiyanGold) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    if (mine != null) stringResource(R.string.drivers_family_yours, mine.label, mine.gpuMaker)
                    else stringResource(R.string.drivers_family_none),
                    style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                    modifier = Modifier.weight(1f),
                )
                HelpButton(
                    stringResource(R.string.nav_drivers),
                    stringResource(R.string.drivers_sub) + "\n\n" + stringResource(R.string.drivers_families_help) +
                        (if (gpu.isNotEmpty() && isMaliSx2Gpu(gpu)) "\n\n" + stringResource(R.string.drivers_malisx2, gpu) else ""),
                )
            }
        }

        // 2. Active & Downloaded Drivers RIGHT AT THE TOP (with fallback warning & active confirmation)
        SectionCard(stringResource(R.string.drivers_installed), Icons.Rounded.DeveloperBoard, accent = Dbz.KiBlue) {
            // Active driver summary banner
            Surface(
                shape = MaterialTheme.shapes.medium,
                color = MaterialTheme.colorScheme.surfaceContainerHighest,
                modifier = Modifier.fillMaxWidth(),
            ) {
                Column(Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    Text(
                        "Driver ativo agora",
                        style = MaterialTheme.typography.labelMedium,
                        color = Dbz.KiBlue,
                        fontWeight = FontWeight.Bold,
                    )
                    Text(
                        activeDriver?.let { d -> if (d.version.isNotEmpty()) "${d.name} (${d.version})" else d.name }
                            ?: stringResource(R.string.gpu_driver_system),
                        style = MaterialTheme.typography.titleSmall,
                        fontWeight = FontWeight.SemiBold,
                    )
                }
            }

            // Live status from last run: alert loudly if custom driver fell back to stock GPU driver!
            runStatus?.let { st ->
                if (st.fallback) {
                    Card(
                        colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.errorContainer),
                        border = BorderStroke(1.dp, MaterialTheme.colorScheme.error),
                        shape = MaterialTheme.shapes.medium,
                    ) {
                        Column(Modifier.fillMaxWidth().padding(12.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                Icon(Icons.Rounded.Warning, null, tint = MaterialTheme.colorScheme.error, modifier = Modifier.size(20.dp))
                                Text(
                                    "Driver não funcionou (Fallback detectado)",
                                    style = MaterialTheme.typography.titleSmall,
                                    fontWeight = FontWeight.Bold,
                                    color = MaterialTheme.colorScheme.onErrorContainer,
                                )
                            }
                            Text(
                                st.detail,
                                style = MaterialTheme.typography.bodySmall,
                                color = MaterialTheme.colorScheme.onErrorContainer,
                            )
                            FilledTonalButton(onClick = { vm.selectDriver(null) }) {
                                Text("Usar driver padrão do sistema")
                            }
                        }
                    }
                } else if (st.ok) {
                    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        Icon(Icons.Rounded.CheckCircle, null, tint = Dbz.ShenronGreen, modifier = Modifier.size(18.dp))
                        Text(
                            st.detail,
                            style = MaterialTheme.typography.bodySmall,
                            color = Dbz.ShenronGreen,
                        )
                    }
                }
            }

            Row(Modifier.selectable(chosen == null, role = Role.RadioButton) { vm.selectDriver(null) }, verticalAlignment = Alignment.CenterVertically) {
                RadioButton(selected = chosen == null, onClick = null, modifier = Modifier.minimumInteractiveComponentSize())
                Text(stringResource(R.string.gpu_driver_system), style = MaterialTheme.typography.bodyLarge, modifier = Modifier.weight(1f))
            }
            list.forEach { d ->
                Row(Modifier.selectable(chosen == d.id, role = Role.RadioButton) { vm.selectDriver(d.id) }, verticalAlignment = Alignment.CenterVertically) {
                    RadioButton(selected = chosen == d.id, onClick = null, modifier = Modifier.minimumInteractiveComponentSize())
                    Column(Modifier.weight(1f)) {
                        Text(d.name, style = MaterialTheme.typography.bodyLarge, maxLines = 1, overflow = TextOverflow.Ellipsis)
                        if (d.version.isNotEmpty()) {
                            Text(d.version, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                    }
                    IconButton(onClick = { confirmDelete = d }) { Icon(Icons.Rounded.Delete, stringResource(R.string.remove)) }
                }
            }
            Hint(stringResource(R.string.gpu_driver_text), stringResource(R.string.drivers_installed))
            FilledTonalButton(onClick = { pick.launch(arrayOf("application/zip", "application/x-zip-compressed", "application/octet-stream")) }) {
                Icon(Icons.Rounded.Upload, null, Modifier.size(18.dp)); Spacer(Modifier.size(6.dp)); Text(stringResource(R.string.gpu_driver_import))
            }
        }

        // 3. Downloadable Drivers Catalog (auto-installs and activates immediately when downloaded!)
        SectionCard(stringResource(R.string.drivers_download), Icons.Rounded.CloudDownload, accent = Dbz.SaiyanGold) {
            ChipRow(
                options = DriverFamily.entries.map { f -> (if (f == mine) "★ " else "") + "${f.label} · ${f.gpuMaker}" to f.ordinal },
                selected = familyIndex,
                onSelect = { familyIndex = it },
            )
            if (mine != null && family != mine) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Icon(Icons.Rounded.Warning, null, tint = MaterialTheme.colorScheme.error, modifier = Modifier.size(18.dp))
                    Spacer(Modifier.size(6.dp))
                    Text(stringResource(R.string.drivers_family_other, family.gpuMaker, gpu), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.error)
                }
            }
            if (source == null) {
                Text(stringResource(R.string.drivers_family_empty, family.label), style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            } else {
                if (sources.size > 1) {
                    ChipRow(
                        options = sources.mapIndexed { i, it -> it.label to i },
                        selected = sourceIndex,
                        onSelect = { sourceIndex = it },
                    )
                }
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        if (source.experimental) source.repo + " · " + stringResource(R.string.drivers_experimental) else source.repo,
                        style = MaterialTheme.typography.labelMedium,
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                        modifier = Modifier.weight(1f),
                    )
                    IconButton(onClick = { vm.loadDrivers(source, again = true) }) { Icon(Icons.Rounded.Refresh, stringResource(R.string.drivers_refresh)) }
                    IconButton(onClick = { runCatching { uri.openUri(source.page) } }) { Icon(Icons.AutoMirrored.Rounded.OpenInNew, stringResource(R.string.drivers_open_page)) }
                }
                when (val l = lists[source]) {
                    null, AppViewModel.DriverList.Loading -> Row(verticalAlignment = Alignment.CenterVertically) {
                        CircularProgressIndicator(Modifier.size(20.dp), strokeWidth = 2.dp)
                        Spacer(Modifier.size(10.dp))
                        Text(stringResource(R.string.drivers_loading), style = MaterialTheme.typography.bodyMedium)
                    }
                    AppViewModel.DriverList.Failed -> Text(
                        stringResource(R.string.drivers_failed), style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.error,
                    )
                    is AppViewModel.DriverList.Loaded -> {
                        if (l.releases.isEmpty()) Text(stringResource(R.string.drivers_none), style = MaterialTheme.typography.bodyMedium)
                        l.releases.forEachIndexed { i, r ->
                            if (i > 0) HorizontalDivider()
                            Text(r.title, style = MaterialTheme.typography.titleSmall)
                            Text("${r.tag} · ${r.date}", style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                            r.assets.forEach { a ->
                                Row(verticalAlignment = Alignment.CenterVertically) {
                                    Column(Modifier.weight(1f)) {
                                        Text(a.name, style = MaterialTheme.typography.bodyMedium, maxLines = 2, overflow = TextOverflow.Ellipsis)
                                        if (a.size > 0) Text(formatBytes(a.size), style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                                    }
                                    TextButton(onClick = { vm.downloadDriver(a) }) {
                                        Icon(Icons.Rounded.Download, null, Modifier.size(18.dp)); Spacer(Modifier.size(4.dp)); Text(stringResource(R.string.drivers_install))
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    confirmDelete?.let { d ->
        androidx.compose.material3.AlertDialog(
            onDismissRequest = { confirmDelete = null },
            title = { Text(stringResource(R.string.drivers_remove_q)) },
            text = { Text(d.name) },
            confirmButton = { TextButton(onClick = { confirmDelete = null; vm.deleteDriver(d) }) { Text(stringResource(R.string.remove)) } },
            dismissButton = { TextButton(onClick = { confirmDelete = null }) { Text(stringResource(R.string.cancel)) } },
        )
    }
}

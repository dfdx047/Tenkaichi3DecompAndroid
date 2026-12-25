package com.dfdx047.dragonrage.ui.screens

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.OpenInNew
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.AudioFile
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Checkroom
import androidx.compose.material.icons.rounded.Code
import androidx.compose.material.icons.rounded.Delete
import androidx.compose.material.icons.rounded.Download
import androidx.compose.material.icons.rounded.Edit
import androidx.compose.material.icons.rounded.ExpandLess
import androidx.compose.material.icons.rounded.ExpandMore
import androidx.compose.material.icons.rounded.Extension
import androidx.compose.material.icons.rounded.Image
import androidx.compose.material.icons.rounded.KeyboardArrowDown
import androidx.compose.material.icons.rounded.KeyboardArrowUp
import androidx.compose.material.icons.rounded.Landscape
import androidx.compose.material.icons.rounded.MenuBook
import androidx.compose.material.icons.rounded.MusicNote
import androidx.compose.material.icons.rounded.Person
import androidx.compose.material.icons.rounded.PersonAdd
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.ExtendedFloatingActionButton
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.ScrollableTabRow
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Tab
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.AddonCharacter
import com.dfdx047.dragonrage.data.AddonManager
import com.dfdx047.dragonrage.data.CharacterMod
import com.dfdx047.dragonrage.data.ExtraCostumeAddon
import com.dfdx047.dragonrage.data.ExtraItem
import com.dfdx047.dragonrage.data.ExtraKind
import com.dfdx047.dragonrage.data.FileMod
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.GamePaths
import com.dfdx047.dragonrage.data.ScriptMod
import com.dfdx047.dragonrage.data.formatBytes
import kotlinx.coroutines.launch
import com.dfdx047.dragonrage.ui.components.EmptyState
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.theme.Dbz

private const val GITHUB_SCRIPTS_URL = "https://github.com/dfdx047/Tenkaichi3DecompAndroid/tree/main/lua_scripts"

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun ModsScreen(vm: AppViewModel, onOpenStudio: () -> Unit = {}) {
    val characters by vm.characterMods.collectAsStateWithLifecycle()
    val mods by vm.fileMods.collectAsStateWithLifecycle()
    val stages by vm.stages.collectAsStateWithLifecycle()
    val songs by vm.songs.collectAsStateWithLifecycle()
    val scripts by vm.scriptMods.collectAsStateWithLifecycle()
    val ctx = LocalContext.current
    val scope = rememberCoroutineScope()
    val addonMgr = remember(vm.game) { AddonManager(ctx, GamePaths(ctx, vm.game)) }
    var addonRefresh by remember { mutableIntStateOf(0) }
    val addonChars = remember(vm.game, addonRefresh) { addonMgr.listAddonCharacters() }
    val extraCostumes = remember(vm.game, addonRefresh) { addonMgr.listExtraCostumes() }
    var portraitTarget by remember { mutableStateOf<AddonCharacter?>(null) }
    var addonNotice by remember { mutableStateOf<String?>(null) }
    var showNewAddonDialog by remember { mutableStateOf(false) }
    var showNewCostumeDialog by remember { mutableStateOf(false) }
    val pickPortrait = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        val target = portraitTarget
        if (uri != null && target != null) {
            scope.launch {
                runCatching {
                    addonMgr.importPortraitImage(target.dir, uri)
                }.onSuccess {
                    addonRefresh++
                    addonNotice = "Retrato PNG/JPG importado para ${target.name} (Seleção + HUD de Batalha atualizados com alpha preservado!)."
                }.onFailure { e ->
                    addonNotice = "Erro ao importar retrato: ${e.message}"
                }
            }
        }
        portraitTarget = null
    }
    val uriHandler = LocalUriHandler.current
    var tab by rememberSaveable(vm.game) { mutableIntStateOf(if (vm.game == Game.BT4) 3 else 0) }
    val pick = rememberLauncherForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { uris ->
        if (uris.isNotEmpty()) vm.importMod(uris, preferCharacter = (tab == 0))
    }
    val pickConvertAudio = rememberLauncherForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { uris ->
        if (uris.isNotEmpty()) vm.importMod(uris, preferCharacter = false, convertAudioToAdx = true)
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
                item(key = "guide_$tab") {
                    ModGuideCard(tab = tab)
                }
                when (tab) {
                    0 -> {
                        item(key = "addon_actions") {
                            Card(
                                colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh),
                                border = BorderStroke(1.dp, Dbz.SaiyanGold.copy(alpha = 0.4f)),
                                shape = RoundedCornerShape(16.dp),
                            ) {
                                Column(Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                                    Text(
                                        "Personagens Addon & Trajes Extras (sem sobrescrever)",
                                        style = MaterialTheme.typography.titleSmall,
                                        fontWeight = FontWeight.Bold,
                                        color = Dbz.SaiyanGold,
                                    )
                                    Text(
                                        "Formatos suportados: .zip · .7z · .rar · .pak · .unk · .drmod · .dds · .png · .jpg (com transparência PNG para Seleção e HUD).",
                                        style = MaterialTheme.typography.bodySmall,
                                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                                    )
                                    FlowRow(
                                        horizontalArrangement = Arrangement.spacedBy(8.dp),
                                        verticalArrangement = Arrangement.spacedBy(8.dp),
                                        modifier = Modifier.fillMaxWidth(),
                                    ) {
                                        Button(
                                            onClick = onOpenStudio,
                                            colors = ButtonDefaults.buttonColors(containerColor = Dbz.SaiyanGold, contentColor = Color.Black),
                                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                                        ) {
                                            Icon(Icons.Rounded.AutoAwesome, null, modifier = Modifier.size(16.dp))
                                            Spacer(Modifier.size(6.dp))
                                            Text("Abrir Estúdio de Criação")
                                        }
                                        OutlinedButton(
                                            onClick = { showNewAddonDialog = true },
                                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                                        ) {
                                            Icon(Icons.Rounded.PersonAdd, null, modifier = Modifier.size(16.dp))
                                            Spacer(Modifier.size(6.dp))
                                            Text("Novo Addon Rápido")
                                        }
                                        OutlinedButton(
                                            onClick = { showNewCostumeDialog = true },
                                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                                        ) {
                                            Icon(Icons.Rounded.Checkroom, null, modifier = Modifier.size(16.dp))
                                            Spacer(Modifier.size(6.dp))
                                            Text("Traje Extra (Slot 5+)")
                                        }
                                    }
                                    addonNotice?.let { msg ->
                                        Text(msg, style = MaterialTheme.typography.bodySmall, color = Dbz.SaiyanGold)
                                    }
                                }
                            }
                        }
                        if (addonChars.isNotEmpty()) {
                            itemsIndexed(addonChars, key = { _, a -> "addon_${a.id}" }) { _, a ->
                                Card(
                                    colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainer),
                                    shape = RoundedCornerShape(14.dp),
                                ) {
                                    Row(
                                        Modifier.fillMaxWidth().padding(12.dp),
                                        verticalAlignment = Alignment.CenterVertically,
                                        horizontalArrangement = Arrangement.spacedBy(8.dp),
                                    ) {
                                        Column(Modifier.weight(1f)) {
                                            Text(a.name, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Bold)
                                            Text(
                                                "Addon · Base: ${a.baseFighter}" +
                                                    (if (a.hasCustomPortrait) " · Retrato HD ✓" else "") +
                                                    (if (a.extraCostumes > 0) " · +${a.extraCostumes} traje(s)" else ""),
                                                style = MaterialTheme.typography.bodySmall,
                                                color = MaterialTheme.colorScheme.onSurfaceVariant,
                                            )
                                        }
                                        IconButton(onClick = {
                                            portraitTarget = a
                                            pickPortrait.launch(arrayOf("image/png", "image/jpeg", "image/*"))
                                        }) {
                                            Icon(Icons.Rounded.Image, contentDescription = "Importar retrato PNG/JPG", tint = Dbz.SaiyanGold)
                                        }
                                        Switch(
                                            checked = a.enabled,
                                            onCheckedChange = {
                                                addonMgr.setAddonEnabled(a, it)
                                                addonRefresh++
                                            },
                                        )
                                        IconButton(onClick = {
                                            addonMgr.deleteAddonCharacter(a)
                                            addonRefresh++
                                        }) {
                                            Icon(Icons.Rounded.Delete, contentDescription = "Remover addon")
                                        }
                                    }
                                }
                            }
                        }
                        if (extraCostumes.isNotEmpty()) {
                            itemsIndexed(extraCostumes, key = { _, c -> "cos_${c.id}" }) { _, c ->
                                Card(
                                    colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerLow),
                                    shape = RoundedCornerShape(14.dp),
                                ) {
                                    Row(
                                        Modifier.fillMaxWidth().padding(12.dp),
                                        verticalAlignment = Alignment.CenterVertically,
                                    ) {
                                        Column(Modifier.weight(1f)) {
                                            Text("${c.baseFighter} · ${c.name}", style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.SemiBold)
                                            Text(
                                                "Traje Extra (Slot ${c.slotNumber}) — preserva Trajes 1–4 originais",
                                                style = MaterialTheme.typography.bodySmall,
                                                color = MaterialTheme.colorScheme.onSurfaceVariant,
                                            )
                                        }
                                        IconButton(onClick = {
                                            addonMgr.deleteExtraCostume(c)
                                            addonRefresh++
                                        }) {
                                            Icon(Icons.Rounded.Delete, contentDescription = "Remover traje extra")
                                        }
                                    }
                                }
                            }
                        }
                        if (characters.isEmpty() && addonChars.isEmpty() && extraCostumes.isEmpty()) item {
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
                        if (tab == 2) {
                            item(key = "audio_converter_card") {
                                AudioConverterCard(
                                    onConvertClick = { pickConvertAudio.launch(arrayOf("audio/*", "video/mp4", "*/*")) },
                                )
                            }
                        }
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
                        item(key = "scripts_download_card") {
                            ScriptsDownloadCard(
                                onDownloadClick = { runCatching { uriHandler.openUri(GITHUB_SCRIPTS_URL) } },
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
        if (showNewAddonDialog) {
            var newName by remember { mutableStateOf("") }
            var baseChar by remember { mutableStateOf("Goku (Mid)") }
            AlertDialog(
                onDismissRequest = { showNewAddonDialog = false },
                title = { Text("Novo Personagem Addon") },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Text(
                            "Cria um novo slot dinâmico em Z Warriors sem sobrescrever nenhum lutador original.",
                            style = MaterialTheme.typography.bodySmall,
                        )
                        OutlinedTextField(value = newName, onValueChange = { newName = it }, label = { Text("Nome do personagem") }, singleLine = true)
                        OutlinedTextField(value = baseChar, onValueChange = { baseChar = it }, label = { Text("Lutador base (moveset/corpo)") }, singleLine = true)
                    }
                },
                confirmButton = {
                    Button(
                        enabled = newName.isNotBlank(),
                        onClick = {
                            addonMgr.createAddonCharacter(name = newName.trim(), baseFighter = baseChar.trim().ifEmpty { "Goku (Mid)" })
                            addonRefresh++
                            addonNotice = "Personagem Addon \"${newName.trim()}\" criado em slot dinâmico! Toque no ícone de imagem para importar retrato PNG/JPG."
                            showNewAddonDialog = false
                        },
                    ) { Text("Criar Addon") }
                },
                dismissButton = { TextButton(onClick = { showNewAddonDialog = false }) { Text("Cancelar") } },
            )
        }
        if (showNewCostumeDialog) {
            var baseChar by remember { mutableStateOf("Goku (Mid)") }
            var cosName by remember { mutableStateOf("Traje Extra") }
            AlertDialog(
                onDismissRequest = { showNewCostumeDialog = false },
                title = { Text("Adicionar Traje Extra (Slot 5+)") },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Text(
                            "Adiciona um traje extra (5, 6, 7...) preservando todos os trajes originais 1–4.",
                            style = MaterialTheme.typography.bodySmall,
                        )
                        OutlinedTextField(value = baseChar, onValueChange = { baseChar = it }, label = { Text("Personagem base") }, singleLine = true)
                        OutlinedTextField(value = cosName, onValueChange = { cosName = it }, label = { Text("Nome do traje extra") }, singleLine = true)
                    }
                },
                confirmButton = {
                    Button(
                        enabled = baseChar.isNotBlank() && cosName.isNotBlank(),
                        onClick = {
                            val c = addonMgr.installExtraCostume(baseChar.trim(), cosName.trim(), normalPak = null)
                            addonRefresh++
                            addonNotice = "Traje Extra (Slot ${c.slotNumber}) criado para ${c.baseFighter} sem sobrescrever os Trajes 1–4!"
                            showNewCostumeDialog = false
                        },
                    ) { Text("Adicionar") }
                },
                dismissButton = { TextButton(onClick = { showNewCostumeDialog = false }) { Text("Cancelar") } },
            )
        }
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

private data class ModGuideContent(
    val title: String,
    val subtitle: String,
    val formats: List<String>,
    val structureTitle: String,
    val structureCode: String,
    val howItWorks: List<String>,
    val tips: List<String>,
    val accent: Color,
)

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun ModGuideCard(tab: Int) {
    var expanded by rememberSaveable(tab) { mutableStateOf(false) }
    val wide = LocalConfiguration.current.screenWidthDp >= 600
    val secondaryColor = MaterialTheme.colorScheme.secondary
    val g = remember(tab, secondaryColor) {
        when (tab) {
            0 -> ModGuideContent(
                title = "Guia: Mods de Personagens",
                subtitle = "Formatos, estrutura do .zip e como ativar ou desativar com segurança",
                formats = listOf(".zip", ".unk (PS2)", "character.txt", "textures/", "mod.lua"),
                structureTitle = "Estrutura recomendada do pacote (.zip)",
                structureCode = "meu_personagem.zip\n" +
                    "├─ character.txt      (name=Goku Rage\\nslot=000_00)\n" +
                    "├─ pzs3us1/00001.bin  (modelo/animação PS2)\n" +
                    "├─ textures/          (texturas HD PNG/DDS)\n" +
                    "└─ mod.lua            (aura/efeito opcional)",
                howItWorks = listOf(
                    "Toque em '+ Adicionar' e selecione o .zip ou .unk do personagem.",
                    "A launcher reconhece automaticamente character.txt, pastas pzs3us0/1/2, texturas e script vinculado.",
                    "Use a chave ao lado do personagem para ligar ou desligar sem precisar apagar o arquivo.",
                ),
                tips = listOf(
                    "Arquivos .unk precisam ser de PS2 (BT3/BT4) — pacotes do Wii são incompatíveis.",
                    "Se o mod incluir mod.lua, desligar o personagem também desativa o script visual na HUD.",
                ),
                accent = Dbz.SaiyanGold,
            )
            1 -> ModGuideContent(
                title = "Guia: Mods de Fases (Mapas)",
                subtitle = "Como adicionar arenas extras na Seleção de Mapa 3D",
                formats = listOf(".unk (PS2)", ".zip com .unk", "maps.txt"),
                structureTitle = "Estrutura de arquivo ou pacote (.zip)",
                structureCode = "minha_arena.unk  (ou pacote .zip)\n" +
                    "├─ planet_vampa.unk\n" +
                    "└─ maps.txt  ->  planet_vampa.unk|Planeta Vampa",
                howItWorks = listOf(
                    "Importe um arquivo .unk de fase de PS2 ou um .zip com várias arenas.",
                    "Toque no ícone de lápis na lista para renomear como a fase aparece no jogo.",
                    "No menu de batalha (Duel), a fase extra entra automaticamente na lista de mapas.",
                ),
                tips = listOf(
                    "Apenas fases de PS2 são aceitas — a launcher valida e rejeita .unk de Wii automaticamente.",
                    "Use nomes curtos (até 30 caracteres) para ficarem nítidos na tela de Seleção de Mapa.",
                ),
                accent = Dbz.KiBlue,
            )
            2 -> ModGuideContent(
                title = "Guia: Músicas Customizadas + Conversor ADX",
                subtitle = "Qualquer música (.opus, .m4a, .ogg, .flac, .mp3) convertida para rodar leve",
                formats = listOf(".adx (Ideal)", ".mp3", ".wav", ".opus → ADX", ".m4a → ADX", ".ogg → ADX", ".flac → ADX"),
                structureTitle = "Formato nativo + conversão automática",
                structureCode = "Formatos nativos: .adx (4-bit ADPCM, ~3-4 MB, loop nativo), .mp3, .wav\n" +
                    "Convertidos p/ .adx: .opus, .m4a, .aac, .ogg, .flac, .mp4, .webm\n" +
                    "Opcional no .zip: songs.txt -> faixa.adx|Chala Head Chala",
                howItWorks = listOf(
                    "Baixe qualquer música no celular (.mp3, .m4a, .opus, .ogg, .flac ou até áudio de .mp4).",
                    "Toque em 'Converter e importar música' abaixo ou em '+ Adicionar'.",
                    "A launcher converte automaticamente para CRI ADX v4 leve com loop contínuo e coloca na lista do jogo!",
                    "No jogo, abra a tela de Seleção de Mapa e pressione o botão de Música (BGM) para escolher sua faixa.",
                ),
                tips = listOf(
                    "FLAC original é pesado (30-60 MB); nosso conversor transforma automaticamente em .adx (~4 MB) sem travar.",
                    "Toda música convertida para .adx já sai com loop infinito contínuo configurado para lutas longas!",
                ),
                accent = Dbz.KiBlue,
            )
            3 -> ModGuideContent(
                title = "Guia: Scripts Lua (HUD, Câmera e Extras)",
                subtitle = "Como criar, baixar e instalar scripts mod.lua independentes no BT3 e BT4",
                formats = listOf("mod.lua", ".zip com mod.lua + .png"),
                structureTitle = "Estrutura de um script mod.lua (+ imagens opcionais)",
                structureCode = "meu_script.zip\n" +
                    "└─ meu_script/\n" +
                    "   ├─ mod.lua          (obrigatório)\n" +
                    "   └─ icone.png        (opcional: bt3.image(\"icone.png\"))\n\n" +
                    "return {\n" +
                    "  name = \"Meu Mod\", version = \"1.0\", author = \"Voce\",\n" +
                    "  on_frame  = function(game) end,\n" +
                    "  on_hud    = function(hud, game) end,\n" +
                    "  on_camera = function(cam, game) end,\n" +
                    "}",
                howItWorks = listOf(
                    "Toque em 'Baixar Scripts no GitHub' abaixo para pegar pacotes .zip prontos ou crie seu próprio mod.lua.",
                    "Toque em '+ Adicionar' e selecione o .zip (ou .lua): a launcher instala na pasta mods/ do jogo atual.",
                    "BT3 e BT4 têm pastas e listas independentes: o que você ativa no BT4 não interfere no BT3 (e vice-versa).",
                    "Use a chave ao lado de cada script para ligar ou desligar na hora, sem alterar sua ISO.",
                ),
                tips = listOf(
                    "Scripts não alteram memória da luta e não têm io/os/math.random: 100% seguros no Online e Rollback.",
                    "A API expõe game.fighters (hp, ki, action, anim, sx/sy, moves), bt3.look, bt3.image e hud.image/band/text/portrait.",
                ),
                accent = Dbz.SaiyanGold,
            )
            else -> ModGuideContent(
                title = "Guia: Pacotes de Arquivos e Texturas HD",
                subtitle = "Overrides de disco (pzs3us0/1/2) e pacotes de texturas em ordem de prioridade",
                formats = listOf(".zip (pzs3us0/1/2)", "textures/ (PNG/DDS/ASTC)"),
                structureTitle = "Estrutura de override de arquivos",
                structureCode = "pacote_hd.zip\n" +
                    "├─ pzs3us0/00123.bin  (substitui arquivo do AFS 0)\n" +
                    "├─ pzs3us1/00456.bin  (substitui arquivo do AFS 1)\n" +
                    "└─ textures/          (substituição de texturas HD)",
                howItWorks = listOf(
                    "Importe o .zip do mod usando '+ Adicionar'.",
                    "Use as setas ▲ e ▼ para definir a prioridade: mods mais embaixo sobrescrevem os de cima.",
                    "Você pode ativar ou desativar pacotes a qualquer momento sem alterar sua ISO original.",
                ),
                tips = listOf(
                    "Mantenha a opção 'Texturas ASTC' ligada em Gráficos se usar pacotes de texturas HD grandes em celulares.",
                    "Se dois pacotes alterarem o mesmo personagem ou textura, deixe o favorito por último na lista.",
                ),
                accent = secondaryColor,
            )
        }
    }

    Card(
        shape = MaterialTheme.shapes.large,
        colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh),
        border = BorderStroke(1.dp, g.accent.copy(alpha = 0.42f)),
    ) {
        Column(Modifier.fillMaxWidth().padding(14.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Row(
                Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                Icon(Icons.Rounded.MenuBook, null, tint = g.accent, modifier = Modifier.size(22.dp))
                Column(Modifier.weight(1f)) {
                    Text(g.title, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Bold)
                    Text(g.subtitle, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                }
                TextButton(onClick = { expanded = !expanded }) {
                    Text(if (expanded) "Ocultar guia" else "Ver guia")
                    Icon(if (expanded) Icons.Rounded.ExpandLess else Icons.Rounded.ExpandMore, null)
                }
            }

            FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                g.formats.forEach { fmt ->
                    Surface(
                        shape = RoundedCornerShape(8.dp),
                        color = g.accent.copy(alpha = 0.14f),
                        border = BorderStroke(1.dp, g.accent.copy(alpha = 0.35f)),
                    ) {
                        Text(
                            fmt,
                            style = MaterialTheme.typography.labelSmall,
                            color = MaterialTheme.colorScheme.onSurface,
                            modifier = Modifier.padding(horizontal = 8.dp, vertical = 4.dp),
                        )
                    }
                }
            }

            AnimatedVisibility(visible = expanded) {
                Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.45f))
                    if (wide) {
                        // Landscape / tablet: balanced 2-column guide layout
                        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                            Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                                Text(g.structureTitle, style = MaterialTheme.typography.labelLarge, color = g.accent)
                                Surface(
                                    shape = RoundedCornerShape(10.dp),
                                    color = MaterialTheme.colorScheme.surfaceContainerLowest,
                                    modifier = Modifier.fillMaxWidth(),
                                ) {
                                    Text(
                                        g.structureCode,
                                        style = MaterialTheme.typography.bodySmall.copy(fontFamily = FontFamily.Monospace),
                                        modifier = Modifier.padding(10.dp),
                                    )
                                }
                                Text("Dicas importantes", style = MaterialTheme.typography.labelLarge, color = g.accent)
                                g.tips.forEach { tip ->
                                    Text("• $tip", style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                                }
                            }
                            Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                                Text("Como instalar e usar", style = MaterialTheme.typography.labelLarge, color = g.accent)
                                g.howItWorks.forEachIndexed { idx, step ->
                                    Text("${idx + 1}. $step", style = MaterialTheme.typography.bodySmall)
                                }
                            }
                        }
                    } else {
                        // Portrait / phone: clean 1-column guide layout
                        Text(g.structureTitle, style = MaterialTheme.typography.labelLarge, color = g.accent)
                        Surface(
                            shape = RoundedCornerShape(10.dp),
                            color = MaterialTheme.colorScheme.surfaceContainerLowest,
                            modifier = Modifier.fillMaxWidth(),
                        ) {
                            Text(
                                g.structureCode,
                                style = MaterialTheme.typography.bodySmall.copy(fontFamily = FontFamily.Monospace),
                                modifier = Modifier.padding(10.dp),
                            )
                        }
                        Text("Como instalar e usar", style = MaterialTheme.typography.labelLarge, color = g.accent)
                        g.howItWorks.forEachIndexed { idx, step ->
                            Text("${idx + 1}. $step", style = MaterialTheme.typography.bodySmall)
                        }
                        Text("Dicas importantes", style = MaterialTheme.typography.labelLarge, color = g.accent)
                        g.tips.forEach { tip ->
                            Text("• $tip", style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun AudioConverterCard(onConvertClick: () -> Unit) {
    val wide = LocalConfiguration.current.screenWidthDp >= 600
    Card(
        shape = MaterialTheme.shapes.large,
        colors = CardDefaults.cardColors(containerColor = Dbz.KiBlue.copy(alpha = 0.12f)),
        border = BorderStroke(1.dp, Dbz.KiBlue.copy(alpha = 0.45f)),
    ) {
        if (wide) {
            Row(
                Modifier.fillMaxWidth().padding(14.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                Icon(Icons.Rounded.AudioFile, null, tint = Dbz.KiBlue, modifier = Modifier.size(28.dp))
                Column(Modifier.weight(1f)) {
                    Text("Conversor Automático para CRI ADX (Leve + Loop)", style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Bold)
                    Text(
                        "Escolha qualquer música (.opus, .m4a, .aac, .ogg, .flac, .mp3, .wav ou .mp4) — converte direto para .adx nativo do PS2 pronto para tocar nas lutas.",
                        style = MaterialTheme.typography.bodySmall,
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                }
                Button(
                    onClick = onConvertClick,
                    colors = ButtonDefaults.buttonColors(containerColor = Dbz.KiBlue, contentColor = Color(0xFF06101C)),
                ) {
                    Icon(Icons.Rounded.MusicNote, null, modifier = Modifier.size(18.dp))
                    Text(" Converter música", fontWeight = FontWeight.Bold)
                }
            }
        } else {
            Column(Modifier.fillMaxWidth().padding(14.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    Icon(Icons.Rounded.AudioFile, null, tint = Dbz.KiBlue, modifier = Modifier.size(24.dp))
                    Text("Conversor Automático → CRI ADX", style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Bold)
                }
                Text(
                    "Aceita .opus, .m4a, .aac, .ogg, .flac, .mp3, .wav ou áudio de .mp4 e converte para .adx leve com loop contínuo pronto para o BT3 e BT4.",
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
                Button(
                    onClick = onConvertClick,
                    modifier = Modifier.fillMaxWidth(),
                    colors = ButtonDefaults.buttonColors(containerColor = Dbz.KiBlue, contentColor = Color(0xFF06101C)),
                ) {
                    Icon(Icons.Rounded.MusicNote, null, modifier = Modifier.size(18.dp))
                    Text(" Converter e importar música", fontWeight = FontWeight.Bold)
                }
            }
        }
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
            IconButton(onClick = onUp, enabled = !first) { Icon(Icons.Rounded.KeyboardArrowUp, stringResource(R.string.move_up)) }
            IconButton(onClick = onDown, enabled = !last) { Icon(Icons.Rounded.KeyboardArrowDown, stringResource(R.string.move_down)) }
            Switch(checked = m.enabled, onCheckedChange = onToggle)
            IconButton(onClick = onDelete) { Icon(Icons.Rounded.Delete, stringResource(R.string.delete)) }
        }
    }
}

@Composable
private fun ExtraCard(item: ExtraItem, kind: ExtraKind, onRename: () -> Unit, onDelete: () -> Unit) {
    Card(shape = MaterialTheme.shapes.large, colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh)) {
        Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 4.dp, top = 10.dp, bottom = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(
                if (kind == ExtraKind.STAGE) Icons.Rounded.Landscape else Icons.Rounded.MusicNote,
                null, tint = if (kind == ExtraKind.STAGE) Dbz.SaiyanGold else Dbz.KiBlue,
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

@Composable
private fun ScriptCard(m: ScriptMod, onToggle: (Boolean) -> Unit, onDelete: () -> Unit) {
    Card(
        shape = MaterialTheme.shapes.large,
        colors = CardDefaults.cardColors(
            containerColor = if (m.enabled) MaterialTheme.colorScheme.surfaceContainerHigh else MaterialTheme.colorScheme.surfaceContainerLow,
        ),
    ) {
        Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 4.dp, top = 10.dp, bottom = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.Rounded.Code, null, tint = if (m.enabled) Dbz.KiBlue else MaterialTheme.colorScheme.onSurfaceVariant)
            Column(Modifier.weight(1f).padding(start = 12.dp)) {
                Text(m.name, style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                Text(m.folder, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 1, overflow = TextOverflow.Ellipsis)
            }
            Switch(checked = m.enabled, onCheckedChange = onToggle)
            IconButton(onClick = onDelete) { Icon(Icons.Rounded.Delete, stringResource(R.string.delete)) }
        }
    }
}

@Composable
private fun ScriptsDownloadCard(onDownloadClick: () -> Unit) {
    Card(
        shape = MaterialTheme.shapes.large,
        colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh),
        border = BorderStroke(1.dp, Dbz.SaiyanGold.copy(alpha = 0.45f)),
    ) {
        Column(Modifier.fillMaxWidth().padding(14.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Icon(Icons.Rounded.Download, null, tint = Dbz.SaiyanGold, modifier = Modifier.size(20.dp))
                Text(
                    "Baixar Scripts Oficiais (GitHub)",
                    style = MaterialTheme.typography.titleSmall,
                    fontWeight = FontWeight.Bold,
                )
            }
            Text(
                "Acesse diretamente a pasta de scripts do repositório no GitHub para baixar arquivos .zip prontos e importar aqui com o botão + Adicionar.",
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            Button(
                onClick = onDownloadClick,
                modifier = Modifier.fillMaxWidth(),
                colors = ButtonDefaults.buttonColors(containerColor = Dbz.SaiyanGold, contentColor = Color.Black),
            ) {
                Icon(Icons.AutoMirrored.Rounded.OpenInNew, null, Modifier.size(18.dp))
                Spacer(Modifier.size(8.dp))
                Text("Abrir pasta de Scripts no GitHub", fontWeight = FontWeight.Bold)
            }
        }
    }
}

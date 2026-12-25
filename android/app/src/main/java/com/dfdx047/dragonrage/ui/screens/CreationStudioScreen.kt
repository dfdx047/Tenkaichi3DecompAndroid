package com.dfdx047.dragonrage.ui.screens

import android.graphics.BitmapFactory
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Animation
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Bolt
import androidx.compose.material.icons.rounded.Check
import androidx.compose.material.icons.rounded.Delete
import androidx.compose.material.icons.rounded.Download
import androidx.compose.material.icons.rounded.Image
import androidx.compose.material.icons.rounded.Inventory2
import androidx.compose.material.icons.rounded.Landscape
import androidx.compose.material.icons.rounded.Person
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.RecordVoiceOver
import androidx.compose.material.icons.rounded.Save
import androidx.compose.material.icons.rounded.Security
import androidx.compose.material.icons.rounded.SportsMartialArts
import androidx.compose.material.icons.rounded.Upload
import androidx.compose.material.icons.rounded.Warning
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.FilterChip
import androidx.compose.material3.FilterChipDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.audio.LauncherAudio
import com.dfdx047.dragonrage.data.PowerSlotType
import com.dfdx047.dragonrage.data.StudioCatalog
import com.dfdx047.dragonrage.data.StudioCharacterSpec
import com.dfdx047.dragonrage.data.StudioColorOption
import com.dfdx047.dragonrage.data.StudioStageSpec
import com.dfdx047.dragonrage.data.StudioStorage
import com.dfdx047.dragonrage.ui.components.AntiTrapSlider
import com.dfdx047.dragonrage.ui.components.LocalLauncherController
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.theme.Dbz
import kotlinx.coroutines.launch
import java.io.File

private data class StudioTabDef(val title: String, val icon: ImageVector)

private val STUDIO_TABS = listOf(
    StudioTabDef("Personagens", Icons.Rounded.Person),
    StudioTabDef("Combos", Icons.Rounded.SportsMartialArts),
    StudioTabDef("Poderes", Icons.Rounded.Bolt),
    StudioTabDef("Vozes", Icons.Rounded.RecordVoiceOver),
    StudioTabDef("Animações", Icons.Rounded.Animation),
    StudioTabDef("Mapas", Icons.Rounded.Landscape),
    StudioTabDef("Pacotes", Icons.Rounded.Inventory2),
)

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun CreationStudioScreen(vm: AppViewModel) {
    val ctx = LocalContext.current
    val scope = rememberCoroutineScope()
    val ctl = LocalLauncherController.current
    val cfg = LocalConfiguration.current
    val splitView = cfg.screenWidthDp >= 720 // RP5 1920x1080 Split View vs RG Cube 720x720 vertical layout

    val storage = remember(vm.game) { StudioStorage(ctx, vm.game) }
    var refreshTick by remember { mutableIntStateOf(0) }
    val savedChars = remember(vm.game, refreshTick) { storage.listCharacters() }
    val savedStages = remember(vm.game, refreshTick) { storage.listStages() }

    var activeTab by rememberSaveable(vm.game) { mutableIntStateOf(0) }
    var charSpec by remember(vm.game) { mutableStateOf(savedChars.firstOrNull() ?: StudioCharacterSpec()) }
    var stageSpec by remember(vm.game) { mutableStateOf(savedStages.firstOrNull() ?: StudioStageSpec()) }
    var notice by remember { mutableStateOf<String?>(null) }

    // Interactive Preview state
    var previewAngle by rememberSaveable { mutableIntStateOf(25) }
    var previewTimelineFrame by rememberSaveable { mutableIntStateOf(14) }
    var testDummyMode by rememberSaveable { mutableIntStateOf(0) } // 0 parado, 1 defendendo, 2 atacando
    var testInfiniteKi by rememberSaveable { mutableStateOf(true) }

    // Intercept L1 / R1 inside Creation Studio so physical controller cycles Studio's 7 tabs deterministically
    DisposableEffect(ctl) {
        ctl.subTabHandler = { delta ->
            LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TAB)
            activeTab = (activeTab + delta + STUDIO_TABS.size) % STUDIO_TABS.size
            true
        }
        onDispose {
            ctl.subTabHandler = null
        }
    }

    // File pickers
    var voicePickSlot by remember { mutableStateOf("blast2") }
    val pickPortrait = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) {
            scope.launch {
                runCatching {
                    val saved = storage.saveCharacter(charSpec)
                    val dir = File(storage.paths.mods, saved.id)
                    storage.addonManager.importPortraitImage(dir, uri)
                    val png = File(dir, "portrait_src.png")
                    charSpec = saved.copy(portraitPath = png.absolutePath)
                    refreshTick++
                    "Retrato PNG/JPG importado com transparência preservada (CharSel + HUD)."
                }.onSuccess { notice = it }.onFailure { notice = "Erro ao importar retrato: ${it.message}" }
            }
        }
    }
    val pickVoiceAudio = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) {
            scope.launch {
                runCatching {
                    val saved = storage.saveCharacter(charSpec)
                    val dir = File(storage.paths.mods, saved.id).apply { mkdirs() }
                    val ext = ctx.contentResolver.getType(uri)?.let { if (it.contains("ogg")) "ogg" else "wav" } ?: "wav"
                    val out = File(dir, "voice_${voicePickSlot}.$ext")
                    ctx.contentResolver.openInputStream(uri)?.use { inp -> out.outputStream().use { inp.copyTo(it) } }
                    charSpec = when (voicePickSlot) {
                        "blast1" -> saved.copy(customVoiceBlast1 = out.name)
                        "blast2" -> saved.copy(customVoiceBlast2 = out.name)
                        "ultimate" -> saved.copy(customVoiceUltimate = out.name)
                        "intro" -> saved.copy(customVoiceIntro = out.name)
                        else -> saved.copy(customVoiceVictory = out.name)
                    }
                    storage.saveCharacter(charSpec)
                    refreshTick++
                    "Áudio customizado vinculado ao gatilho ($voicePickSlot): ${out.name}"
                }.onSuccess { notice = it }.onFailure { notice = "Erro ao importar áudio: ${it.message}" }
            }
        }
    }
    val pickStagePak = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) {
            scope.launch {
                runCatching {
                    val tmp = File(storage.stagesDir, "import_${System.currentTimeMillis()}.pak")
                    ctx.contentResolver.openInputStream(uri)?.use { inp -> tmp.outputStream().use { inp.copyTo(it) } }
                    stageSpec = stageSpec.copy(importedPakPath = tmp.absolutePath)
                    val saved = storage.saveStage(stageSpec)
                    stageSpec = saved
                    refreshTick++
                    "Arquivo de mapa (.pak) importado para ${saved.name}"
                }.onSuccess { notice = it }.onFailure { notice = "Erro ao importar .pak do mapa: ${it.message}" }
            }
        }
    }
    val pickDrModImport = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) {
            scope.launch {
                runCatching { storage.importPackageFromUri(uri) }
                    .onSuccess { msg ->
                        refreshTick++
                        notice = msg
                    }
                    .onFailure { notice = "Erro ao importar pacote: ${it.message}" }
            }
        }
    }

    fun doSaveActive() {
        runCatching {
            if (activeTab == 5) {
                stageSpec = storage.saveStage(stageSpec)
                refreshTick++
                "Mapa Addon salvo sem substituir mapas originais: ${stageSpec.name}"
            } else {
                charSpec = storage.saveCharacter(charSpec)
                refreshTick++
                "Personagem Addon salvo (${vm.game.id.uppercase()}): ${charSpec.name}"
            }
        }.onSuccess { notice = it }.onFailure { notice = "Erro ao salvar: ${it.message}" }
    }

    fun doTestInGame() {
        runCatching {
            val cSaved = storage.saveCharacter(charSpec)
            charSpec = cSaved
            val sSaved = if (activeTab == 5) storage.saveStage(stageSpec).also { stageSpec = it } else null
            refreshTick++
            storage.writeQuickTestRequest(
                characterId = cSaved.id,
                stageId = sSaved?.id,
                dummyMode = testDummyMode,
                infiniteKi = testInfiniteKi,
            )
            vm.play()
        }.onFailure { notice = "Não foi possível abrir o teste no jogo: ${it.message}" }
    }

    val isStageMode = activeTab == 5

    Column(
        modifier = Modifier
            .fillMaxSize()
            .padding(horizontal = if (splitView) 16.dp else 10.dp),
    ) {
        // Header + Anti-cheat badge + zero-ellipsis subtitle
        Row(
            modifier = Modifier.fillMaxWidth().padding(top = 6.dp, bottom = 4.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(10.dp),
        ) {
            Column(Modifier.weight(1f)) {
                ScreenTitle(
                    title = "Estúdio de Criação",
                    subtitle = "Modo Addon (${vm.game.id.uppercase()}) · Nunca substitui personagens nem mapas originais",
                    modifier = Modifier.padding(0.dp),
                )
            }
            Surface(
                color = Dbz.SaiyanGold.copy(alpha = 0.16f),
                shape = RoundedCornerShape(10.dp),
                border = BorderStroke(1.dp, Dbz.SaiyanGold.copy(alpha = 0.45f)),
            ) {
                Row(
                    Modifier.padding(horizontal = 10.dp, vertical = 6.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(6.dp),
                ) {
                    Icon(Icons.Rounded.AutoAwesome, null, tint = Dbz.SaiyanGold, modifier = Modifier.size(16.dp))
                    Text(
                        "${savedChars.size} Pers. · ${savedStages.size} Mapas",
                        style = MaterialTheme.typography.labelMedium,
                        fontWeight = FontWeight.Bold,
                        color = Dbz.SaiyanGold,
                    )
                }
            }
        }

    // Scrollable full-label tab strip (L1/R1 cycles cleanly & auto-scrolls into view, ZERO text cut)
        val tabListState = rememberLazyListState()
        LaunchedEffect(activeTab) {
            tabListState.animateScrollToItem(activeTab)
        }
        LazyRow(
            state = tabListState,
            modifier = Modifier.fillMaxWidth().padding(vertical = 4.dp),
            horizontalArrangement = Arrangement.spacedBy(8.dp),
            contentPadding = PaddingValues(horizontal = 2.dp),
        ) {
            itemsIndexed(STUDIO_TABS) { idx, t ->
                val selected = activeTab == idx
                FilterChip(
                    selected = selected,
                    onClick = {
                        LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TAB)
                        activeTab = idx
                    },
                    label = {
                        Text(
                            text = t.title,
                            fontWeight = if (selected) FontWeight.Bold else FontWeight.Medium,
                        )
                    },
                    leadingIcon = {
                        Icon(t.icon, contentDescription = null, modifier = Modifier.size(16.dp))
                    },
                    colors = FilterChipDefaults.filterChipColors(
                        selectedContainerColor = MaterialTheme.colorScheme.primary,
                        selectedLabelColor = MaterialTheme.colorScheme.onPrimary,
                        selectedLeadingIconColor = MaterialTheme.colorScheme.onPrimary,
                    ),
                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(12.dp)),
                )
            }
        }

        notice?.let { msg ->
            Surface(
                color = MaterialTheme.colorScheme.secondaryContainer.copy(alpha = 0.92f),
                shape = RoundedCornerShape(12.dp),
                border = BorderStroke(1.dp, Dbz.KiBlue.copy(alpha = 0.5f)),
                modifier = Modifier.fillMaxWidth().padding(vertical = 4.dp),
            ) {
                Text(
                    text = msg,
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSecondaryContainer,
                    modifier = Modifier.padding(horizontal = 12.dp, vertical = 8.dp),
                )
            }
        }

        if (splitView) {
            // === LANDSCAPE SPLIT VIEW (Retroid Pocket 5 1920x1080) ===
            Row(
                modifier = Modifier.weight(1f).fillMaxWidth().padding(top = 6.dp, bottom = 12.dp),
                horizontalArrangement = Arrangement.spacedBy(14.dp),
            ) {
                Column(
                    modifier = Modifier
                        .weight(0.38f)
                        .fillMaxHeight()
                        .verticalScroll(rememberScrollState()),
                    verticalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    StudioPreviewCard(
                        isStageMode = isStageMode,
                        charSpec = charSpec,
                        stageSpec = stageSpec,
                        previewAngle = previewAngle,
                        previewFrame = previewTimelineFrame,
                        onAngleChange = { previewAngle = it },
                        onToggleDamaged = {
                            charSpec = charSpec.copy(
                                battleDamaged = !charSpec.battleDamaged,
                                damageLevel = if (!charSpec.battleDamaged && charSpec.damageLevel == 0) 2 else charSpec.damageLevel,
                            )
                        },
                    )
                    StudioQuickActionsCard(
                        isStageMode = isStageMode,
                        dummyMode = testDummyMode,
                        infiniteKi = testInfiniteKi,
                        onDummyChange = { testDummyMode = it },
                        onInfiniteKiChange = { testInfiniteKi = it },
                        onSave = ::doSaveActive,
                        onTestInGame = ::doTestInGame,
                    )
                }
                Box(modifier = Modifier.weight(0.62f).fillMaxHeight()) {
                    StudioTabContent(
                        activeTab = activeTab,
                        gameName = vm.game.id.uppercase(),
                        charSpec = charSpec,
                        stageSpec = stageSpec,
                        savedChars = savedChars,
                        savedStages = savedStages,
                        previewFrame = previewTimelineFrame,
                        onPreviewFrameChange = { previewTimelineFrame = it },
                        onCharChange = { charSpec = it },
                        onStageChange = { stageSpec = it },
                        onNewChar = { charSpec = StudioCharacterSpec() },
                        onDeleteChar = { id ->
                            storage.deleteCharacter(id)
                            refreshTick++
                            if (charSpec.id == id) charSpec = StudioCharacterSpec()
                            notice = "Personagem Addon removido."
                        },
                        onNewStage = { stageSpec = StudioStageSpec() },
                        onDeleteStage = { id ->
                            storage.deleteStage(id)
                            refreshTick++
                            if (stageSpec.id == id) stageSpec = StudioStageSpec()
                            notice = "Mapa Addon removido."
                        },
                        onPickPortrait = { pickPortrait.launch(arrayOf("image/png", "image/jpeg", "image/*")) },
                        onPickVoice = { slot ->
                            voicePickSlot = slot
                            pickVoiceAudio.launch(arrayOf("audio/wav", "audio/ogg", "audio/*"))
                        },
                        onPickStagePak = { pickStagePak.launch(arrayOf("*/*")) },
                        onExportChar = {
                            runCatching { storage.exportCharacterPackage(charSpec) }
                                .onSuccess { f -> notice = "Personagem exportado: ${f.name} (${f.length() / 1024} KB)" }
                                .onFailure { notice = "Erro ao exportar: ${it.message}" }
                        },
                        onExportStage = {
                            runCatching { storage.exportStagePackage(stageSpec) }
                                .onSuccess { f -> notice = "Mapa exportado: ${f.name} (${f.length() / 1024} KB)" }
                                .onFailure { notice = "Erro ao exportar mapa: ${it.message}" }
                        },
                        onImportPackage = { pickDrModImport.launch(arrayOf("*/*")) },
                        antiCheatSummary = remember(vm.game, refreshTick) { storage.antiCheatSummary() },
                        onDisableForRanked = {
                            val n = storage.disableAllCharsForRanked()
                            refreshTick++
                            notice = if (n > 0) "$n personagem(ns) Addon desativado(s) para jogar Online Ranked limpo." else "Nenhum personagem Addon ativo."
                        },
                    )
                }
            }
        } else {
            // === COMPACT VERTICAL LAYOUT (RG Cube 720x720 1:1 & narrow phones) ===
            LazyColumn(
                modifier = Modifier.weight(1f).fillMaxWidth(),
                contentPadding = PaddingValues(top = 6.dp, bottom = 76.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                item(key = "preview_compact") {
                    StudioPreviewCard(
                        isStageMode = isStageMode,
                        charSpec = charSpec,
                        stageSpec = stageSpec,
                        previewAngle = previewAngle,
                        previewFrame = previewTimelineFrame,
                        onAngleChange = { previewAngle = it },
                        onToggleDamaged = {
                            charSpec = charSpec.copy(
                                battleDamaged = !charSpec.battleDamaged,
                                damageLevel = if (!charSpec.battleDamaged && charSpec.damageLevel == 0) 2 else charSpec.damageLevel,
                            )
                        },
                    )
                }
                item(key = "actions_compact") {
                    StudioQuickActionsCard(
                        isStageMode = isStageMode,
                        dummyMode = testDummyMode,
                        infiniteKi = testInfiniteKi,
                        onDummyChange = { testDummyMode = it },
                        onInfiniteKiChange = { testInfiniteKi = it },
                        onSave = ::doSaveActive,
                        onTestInGame = ::doTestInGame,
                    )
                }
                item(key = "editor_compact_$activeTab") {
                    StudioTabContentInline(
                        activeTab = activeTab,
                        gameName = vm.game.id.uppercase(),
                        charSpec = charSpec,
                        stageSpec = stageSpec,
                        savedChars = savedChars,
                        savedStages = savedStages,
                        previewFrame = previewTimelineFrame,
                        onPreviewFrameChange = { previewTimelineFrame = it },
                        onCharChange = { charSpec = it },
                        onStageChange = { stageSpec = it },
                        onNewChar = { charSpec = StudioCharacterSpec() },
                        onDeleteChar = { id ->
                            storage.deleteCharacter(id)
                            refreshTick++
                            if (charSpec.id == id) charSpec = StudioCharacterSpec()
                            notice = "Personagem Addon removido."
                        },
                        onNewStage = { stageSpec = StudioStageSpec() },
                        onDeleteStage = { id ->
                            storage.deleteStage(id)
                            refreshTick++
                            if (stageSpec.id == id) stageSpec = StudioStageSpec()
                            notice = "Mapa Addon removido."
                        },
                        onPickPortrait = { pickPortrait.launch(arrayOf("image/png", "image/jpeg", "image/*")) },
                        onPickVoice = { slot ->
                            voicePickSlot = slot
                            pickVoiceAudio.launch(arrayOf("audio/wav", "audio/ogg", "audio/*"))
                        },
                        onPickStagePak = { pickStagePak.launch(arrayOf("*/*")) },
                        onExportChar = {
                            runCatching { storage.exportCharacterPackage(charSpec) }
                                .onSuccess { f -> notice = "Personagem exportado: ${f.name} (${f.length() / 1024} KB)" }
                                .onFailure { notice = "Erro ao exportar: ${it.message}" }
                        },
                        onExportStage = {
                            runCatching { storage.exportStagePackage(stageSpec) }
                                .onSuccess { f -> notice = "Mapa exportado: ${f.name} (${f.length() / 1024} KB)" }
                                .onFailure { notice = "Erro ao exportar mapa: ${it.message}" }
                        },
                        onImportPackage = { pickDrModImport.launch(arrayOf("*/*")) },
                        antiCheatSummary = remember(vm.game, refreshTick) { storage.antiCheatSummary() },
                        onDisableForRanked = {
                            val n = storage.disableAllCharsForRanked()
                            refreshTick++
                            notice = if (n > 0) "$n personagem(ns) Addon desativado(s) para jogar Online Ranked limpo." else "Nenhum personagem Addon ativo."
                        },
                    )
                }
            }
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun StudioPreviewCard(
    isStageMode: Boolean,
    charSpec: StudioCharacterSpec,
    stageSpec: StudioStageSpec,
    previewAngle: Int,
    previewFrame: Int,
    onAngleChange: (Int) -> Unit,
    onToggleDamaged: () -> Unit,
) {
    val pulse = rememberInfiniteTransition(label = "aura").animateFloat(
        initialValue = 0.78f,
        targetValue = 1.05f,
        animationSpec = infiniteRepeatable(tween(950, easing = LinearEasing), RepeatMode.Reverse),
        label = "auraPulse",
    )
    val auraColor = StudioCatalog.parseColor(charSpec.auraColorHex, Dbz.SaiyanGold)
    val beamAColor = StudioCatalog.parseColor(charSpec.blast2AColorHex, Dbz.KiBlue)
    val ultColor = StudioCatalog.parseColor(charSpec.ultimateColorHex, Color(0xFFA855F7))
    val stageLight = StudioCatalog.parseColor(stageSpec.lightingHex, Color(0xFFFFF3D6))

    Card(
        colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh),
        border = BorderStroke(1.dp, (if (isStageMode) Dbz.KiBlue else auraColor).copy(alpha = 0.55f)),
        shape = RoundedCornerShape(18.dp),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Column(Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text(
                text = if (isStageMode) "Prévia ao Vivo do Mapa" else "Prévia ao Vivo do Guerreiro",
                style = MaterialTheme.typography.titleMedium,
                fontWeight = FontWeight.Bold,
                color = if (isStageMode) Dbz.KiBlue else Dbz.SaiyanGold,
            )

            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .defaultMinSize(minHeight = 168.dp)
                    .clip(RoundedCornerShape(14.dp))
                    .background(
                        Brush.verticalGradient(
                            if (isStageMode) {
                                listOf(stageLight.copy(alpha = 0.32f), Color(0xFF0E1525), Color(0xFF090D16))
                            } else {
                                listOf(auraColor.copy(alpha = 0.22f), Color(0xFF101726), Color(0xFF080C14))
                            },
                        ),
                    )
                    .border(1.dp, Color.White.copy(alpha = 0.12f), RoundedCornerShape(14.dp)),
                contentAlignment = Alignment.Center,
            ) {
                if (isStageMode) {
                    Canvas(Modifier.fillMaxSize()) {
                        val w = size.width
                        val h = size.height
                        val boundsFrac = (stageSpec.arenaBoundsPct / 180f).coerceIn(0.35f, 0.92f)
                        drawCircle(
                            color = stageLight.copy(alpha = 0.25f * pulse.value),
                            radius = h * 0.32f,
                            center = Offset(w * 0.78f, h * 0.26f),
                        )
                        drawLine(
                            color = stageLight.copy(alpha = 0.55f),
                            start = Offset(w * (0.5f - boundsFrac / 2f), h * 0.74f),
                            end = Offset(w * (0.5f + boundsFrac / 2f), h * 0.74f),
                            strokeWidth = 4f,
                        )
                        drawCircle(
                            color = Dbz.KiBlue.copy(alpha = 0.4f),
                            radius = (w * boundsFrac) * 0.34f,
                            center = Offset(w * 0.5f, h * 0.74f),
                            style = Stroke(width = 3f),
                        )
                    }
                    Column(horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(4.dp)) {
                        Text(stageSpec.name, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold, color = Color.White)
                        Text(
                            "Base: ${StudioCatalog.stageBaseById(stageSpec.baseStageId).displayName}",
                            style = MaterialTheme.typography.bodySmall,
                            color = Color.White.copy(alpha = 0.85f),
                        )
                        Text(
                            "${stageSpec.skyPreset} · ${stageSpec.weatherPreset} · Limites ${stageSpec.arenaBoundsPct}%",
                            style = MaterialTheme.typography.labelSmall,
                            color = stageLight,
                        )
                    }
                } else {
                    // Animated Aura Glow + Optional Imported Portrait
                    val portraitBmp = remember(charSpec.portraitPath) {
                        charSpec.portraitPath.takeIf { it.isNotBlank() && File(it).isFile }?.let {
                            runCatching { BitmapFactory.decodeFile(it)?.asImageBitmap() }.getOrNull()
                        }
                    }
                    Canvas(Modifier.fillMaxSize()) {
                        val intensity = (charSpec.auraIntensityPct / 100f).coerceIn(0.2f, 2f)
                        drawCircle(
                            brush = Brush.radialGradient(
                                listOf(
                                    auraColor.copy(alpha = (0.42f * intensity).coerceAtMost(0.85f)),
                                    Color.Transparent,
                                ),
                            ),
                            radius = (size.minDimension * 0.44f) * pulse.value,
                        )
                    }
                    Row(
                        Modifier.fillMaxWidth().padding(12.dp),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(10.dp),
                    ) {
                        Box(
                            Modifier
                                .size(88.dp)
                                .clip(RoundedCornerShape(12.dp))
                                .background(Color.Black.copy(alpha = 0.35f))
                                .border(2.dp, auraColor.copy(alpha = 0.8f), RoundedCornerShape(12.dp)),
                            contentAlignment = Alignment.Center,
                        ) {
                            if (portraitBmp != null) {
                                Image(
                                    bitmap = portraitBmp,
                                    contentDescription = charSpec.name,
                                    contentScale = ContentScale.Fit,
                                    modifier = Modifier.fillMaxSize().padding(4.dp),
                                )
                            } else {
                                Column(horizontalAlignment = Alignment.CenterHorizontally) {
                                    Icon(Icons.Rounded.Person, null, tint = auraColor, modifier = Modifier.size(44.dp))
                                    Text("${previewAngle}°", style = MaterialTheme.typography.labelSmall, color = Color.White)
                                }
                            }
                        }
                        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                            Text(charSpec.name, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold, color = Color.White)
                            Text(
                                "Base: ${StudioCatalog.fighterById(charSpec.baseFighterId).displayName}",
                                style = MaterialTheme.typography.bodySmall,
                                color = Color.White.copy(alpha = 0.85f),
                            )
                            Text(
                                "Aura: ${charSpec.auraStyle} (${charSpec.auraIntensityPct}%) · Escala ${charSpec.bodyScale}%",
                                style = MaterialTheme.typography.labelSmall,
                                color = auraColor,
                            )
                            Text(
                                "Traje: ${if (charSpec.battleDamaged) "Danificado Nv.${charSpec.damageLevel.coerceAtLeast(1)}" else "Normal"} · Frame #$previewFrame",
                                style = MaterialTheme.typography.labelSmall,
                                color = Color.White.copy(alpha = 0.75f),
                            )
                            FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                                ColorDotBadge("L2+△", beamAColor)
                                ColorDotBadge("Ult", ultColor)
                                ColorDotBadge("Dano ${charSpec.damageMultiplierPct}%", Dbz.SaiyanGold)
                            }
                        }
                    }
                }
            }

            if (!isStageMode) {
                AntiTrapSlider(
                    label = "Girar Prévia 3D",
                    format = { "${it}°" },
                    value = previewAngle,
                    range = 0..360,
                    step = 15,
                    accent = auraColor,
                    onChange = onAngleChange,
                )
                OutlinedButton(
                    onClick = onToggleDamaged,
                    modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(12.dp)),
                ) {
                    Text(if (charSpec.battleDamaged) "Alternar para Traje Normal" else "Alternar para Traje Danificado")
                }
            }
        }
    }
}

@Composable
private fun ColorDotBadge(label: String, color: Color) {
    Row(
        Modifier
            .clip(RoundedCornerShape(6.dp))
            .background(color.copy(alpha = 0.2f))
            .padding(horizontal = 6.dp, vertical = 2.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(4.dp),
    ) {
        Box(Modifier.size(8.dp).clip(CircleShape).background(color))
        Text(label, style = MaterialTheme.typography.labelSmall, color = Color.White)
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun StudioQuickActionsCard(
    isStageMode: Boolean,
    dummyMode: Int,
    infiniteKi: Boolean,
    onDummyChange: (Int) -> Unit,
    onInfiniteKiChange: (Boolean) -> Unit,
    onSave: () -> Unit,
    onTestInGame: () -> Unit,
) {
    Card(
        colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainer),
        shape = RoundedCornerShape(16.dp),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Column(Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text("Ações Rápidas & Arena de Teste", style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Bold)
            FlowRow(
                horizontalArrangement = Arrangement.spacedBy(8.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp),
                modifier = Modifier.fillMaxWidth(),
            ) {
                Button(
                    onClick = onSave,
                    colors = ButtonDefaults.buttonColors(containerColor = MaterialTheme.colorScheme.primary),
                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(12.dp)),
                ) {
                    Icon(Icons.Rounded.Save, null, Modifier.size(16.dp))
                    Spacer(Modifier.width(6.dp))
                    Text(if (isStageMode) "Salvar Mapa Addon" else "Salvar Personagem")
                }
                Button(
                    onClick = onTestInGame,
                    colors = ButtonDefaults.buttonColors(containerColor = Dbz.ShenronGreen, contentColor = Color.Black),
                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(12.dp)),
                ) {
                    Icon(Icons.Rounded.PlayArrow, null, Modifier.size(18.dp))
                    Spacer(Modifier.width(6.dp))
                    Text("Testar no Jogo")
                }
            }
            Text("Boneco de Treino", style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                listOf("Parado" to 0, "Defendendo" to 1, "Atacando" to 2).forEach { (lbl, mode) ->
                    FilterChip(
                        selected = dummyMode == mode,
                        onClick = { onDummyChange(mode) },
                        label = { Text(lbl) },
                        modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                    )
                }
            }
            Row(
                Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                Text("Ki Infinito no Teste", style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(1f))
                Switch(
                    checked = infiniteKi,
                    onCheckedChange = onInfiniteKiChange,
                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(16.dp)),
                )
            }
        }
    }
}

@Composable
private fun StudioTabContent(
    activeTab: Int,
    gameName: String,
    charSpec: StudioCharacterSpec,
    stageSpec: StudioStageSpec,
    savedChars: List<StudioCharacterSpec>,
    savedStages: List<StudioStageSpec>,
    previewFrame: Int,
    onPreviewFrameChange: (Int) -> Unit,
    onCharChange: (StudioCharacterSpec) -> Unit,
    onStageChange: (StudioStageSpec) -> Unit,
    onNewChar: () -> Unit,
    onDeleteChar: (String) -> Unit,
    onNewStage: () -> Unit,
    onDeleteStage: (String) -> Unit,
    onPickPortrait: () -> Unit,
    onPickVoice: (String) -> Unit,
    onPickStagePak: () -> Unit,
    onExportChar: () -> Unit,
    onExportStage: () -> Unit,
    onImportPackage: () -> Unit,
    antiCheatSummary: Triple<Boolean, String, String>,
    onDisableForRanked: () -> Unit,
) {
    LazyColumn(
        modifier = Modifier.fillMaxSize(),
        contentPadding = PaddingValues(bottom = 72.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        item(key = "tab_body_$activeTab") {
            StudioTabContentInline(
                activeTab = activeTab,
                gameName = gameName,
                charSpec = charSpec,
                stageSpec = stageSpec,
                savedChars = savedChars,
                savedStages = savedStages,
                previewFrame = previewFrame,
                onPreviewFrameChange = onPreviewFrameChange,
                onCharChange = onCharChange,
                onStageChange = onStageChange,
                onNewChar = onNewChar,
                onDeleteChar = onDeleteChar,
                onNewStage = onNewStage,
                onDeleteStage = onDeleteStage,
                onPickPortrait = onPickPortrait,
                onPickVoice = onPickVoice,
                onPickStagePak = onPickStagePak,
                onExportChar = onExportChar,
                onExportStage = onExportStage,
                onImportPackage = onImportPackage,
                antiCheatSummary = antiCheatSummary,
                onDisableForRanked = onDisableForRanked,
            )
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun StudioTabContentInline(
    activeTab: Int,
    gameName: String,
    charSpec: StudioCharacterSpec,
    stageSpec: StudioStageSpec,
    savedChars: List<StudioCharacterSpec>,
    savedStages: List<StudioStageSpec>,
    previewFrame: Int,
    onPreviewFrameChange: (Int) -> Unit,
    onCharChange: (StudioCharacterSpec) -> Unit,
    onStageChange: (StudioStageSpec) -> Unit,
    onNewChar: () -> Unit,
    onDeleteChar: (String) -> Unit,
    onNewStage: () -> Unit,
    onDeleteStage: (String) -> Unit,
    onPickPortrait: () -> Unit,
    onPickVoice: (String) -> Unit,
    onPickStagePak: () -> Unit,
    onExportChar: () -> Unit,
    onExportStage: () -> Unit,
    onImportPackage: () -> Unit,
    antiCheatSummary: Triple<Boolean, String, String>,
    onDisableForRanked: () -> Unit,
) {
    val baseFighter = StudioCatalog.fighterById(charSpec.baseFighterId)
    Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
        when (activeTab) {
            0 -> {
                // === TAB 0: PERSONAGENS (ADDON + IDENTIDADE + VISUAL) ===
                SectionCard("Seus Personagens Addon ($gameName)", Icons.Rounded.Person, accent = Dbz.SaiyanGold) {
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedButton(onClick = onNewChar, modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp))) {
                            Text("+ Novo Personagem Addon")
                        }
                        savedChars.forEach { c ->
                            val active = c.id == charSpec.id
                            FilterChip(
                                selected = active,
                                onClick = { onCharChange(c) },
                                label = { Text(c.name) },
                                trailingIcon = {
                                    Icon(
                                        Icons.Rounded.Delete,
                                        contentDescription = "Excluir ${c.name}",
                                        modifier = Modifier.size(16.dp).clickable { onDeleteChar(c.id) },
                                    )
                                },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                }
                SectionCard("Identidade, Retrato PNG/JPG e Trajes", Icons.Rounded.Image, accent = MaterialTheme.colorScheme.primary) {
                    OutlinedTextField(
                        value = charSpec.name,
                        onValueChange = { onCharChange(charSpec.copy(name = it)) },
                        label = { Text("Nome do Personagem Addon") },
                        singleLine = true,
                        modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(12.dp)),
                    )
                    Text("Base Estrutural Válida (Física, Colisão e Esqueleto)", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.fighters.forEach { f ->
                            FilterChip(
                                selected = charSpec.baseFighterId == f.canonicalId,
                                onClick = {
                                    onCharChange(
                                        charSpec.copy(
                                            baseFighterId = f.canonicalId,
                                            bodyFighterId = f.canonicalId,
                                        ),
                                    )
                                },
                                label = { Text(f.displayName) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    OutlinedButton(
                        onClick = onPickPortrait,
                        modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(12.dp)),
                    ) {
                        Icon(Icons.Rounded.Image, null, Modifier.size(18.dp))
                        Spacer(Modifier.width(8.dp))
                        Text(
                            if (charSpec.portraitPath.isNotBlank()) "Trocar Retrato PNG/JPG (Alpha Preservado ✓)"
                            else "Importar Retrato PNG/JPG (Seleção + HUD)",
                        )
                    }
                    AntiTrapSlider(
                        label = "Escala Corporal do Modelo",
                        format = { "${it}%" },
                        value = charSpec.bodyScale,
                        range = 60..160,
                        step = 5,
                        onChange = { onCharChange(charSpec.copy(bodyScale = it)) },
                    )
                    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f)) {
                            Text("Iniciar com Traje Danificado", style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Medium)
                            Text("Aplica desgaste de batalha no modelo do Addon.", style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                        Switch(
                            checked = charSpec.battleDamaged,
                            onCheckedChange = { onCharChange(charSpec.copy(battleDamaged = it, damageLevel = if (it && charSpec.damageLevel == 0) 2 else charSpec.damageLevel)) },
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(16.dp)),
                        )
                    }
                    if (charSpec.battleDamaged) {
                        AntiTrapSlider(
                            label = "Nível de Dano no Traje",
                            format = { "Nível $it" },
                            value = charSpec.damageLevel.coerceIn(1, 3),
                            range = 1..3,
                            onChange = { onCharChange(charSpec.copy(damageLevel = it)) },
                        )
                    }
                    Text("Cadeia de Transformações (até 4 formas)", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.fighters.filter { !it.isGiant }.take(8).forEach { f ->
                            val picked = f.canonicalId in charSpec.transformForms
                            FilterChip(
                                selected = picked,
                                onClick = {
                                    val next = if (picked) charSpec.transformForms - f.canonicalId
                                    else (charSpec.transformForms + f.canonicalId).take(4)
                                    onCharChange(charSpec.copy(transformForms = next))
                                },
                                label = { Text(f.displayName) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                }
            }
            1 -> {
                // === TAB 1: COMBOS, ATAQUES NORMAIS E DEFESA ===
                SectionCard("Postura, Estilo e Sequências de Combo", Icons.Rounded.SportsMartialArts, accent = Dbz.SaiyanGold) {
                    Text("Postura Base (Stance)", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.fighters.filter { !it.isGiant }.take(10).forEach { f ->
                            FilterChip(
                                selected = charSpec.stanceId == f.canonicalId,
                                onClick = { onCharChange(charSpec.copy(stanceId = f.canonicalId)) },
                                label = { Text(f.displayName) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.4f))
                    Text("Sequência de Ataques Normais (□ ×1..×5)", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.rushSequences.forEach { seq ->
                            FilterChip(
                                selected = charSpec.rushSequence == seq,
                                onClick = { onCharChange(charSpec.copy(rushSequence = seq)) },
                                label = { Text(seq) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    Text("Finalizadores de Combo (△ em cada elo)", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.fighters.filter { !it.isGiant }.take(8).forEach { f ->
                            FilterChip(
                                selected = charSpec.finishersId == f.canonicalId,
                                onClick = { onCharChange(charSpec.copy(finishersId = f.canonicalId)) },
                                label = { Text(f.displayName) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    Text("Ataque Carregado", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.chargedAttacks.forEach { opt ->
                            FilterChip(
                                selected = charSpec.chargedAttack == opt,
                                onClick = { onCharChange(charSpec.copy(chargedAttack = opt)) },
                                label = { Text(opt) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    Text("Combo Aéreo, Agarrão e Defesa", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.airCombos.forEach { opt ->
                            FilterChip(
                                selected = charSpec.airCombo == opt,
                                onClick = { onCharChange(charSpec.copy(airCombo = opt)) },
                                label = { Text(opt) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.grabStyles.forEach { opt ->
                            FilterChip(
                                selected = charSpec.grabStyle == opt,
                                onClick = { onCharChange(charSpec.copy(grabStyle = opt)) },
                                label = { Text(opt) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.defenseStyles.forEach { opt ->
                            FilterChip(
                                selected = charSpec.defenseStyle == opt,
                                onClick = { onCharChange(charSpec.copy(defenseStyle = opt)) },
                                label = { Text(opt) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                }
            }
            2 -> {
                // === TAB 2: PODERES ESPECIAIS + COR/EFEITO + KI + DANO + AURA ===
                SectionCard("Catálogo Nativo de Poderes (Trava Anti-Incompatibilidade)", Icons.Rounded.Bolt, accent = Dbz.KiBlue) {
                    PowerPickerGroup(
                        title = "Blast 1 — L2 + ○",
                        slotType = PowerSlotType.BLAST1,
                        selectedId = charSpec.blast1AId,
                        baseFighter = baseFighter,
                        onSelect = { onCharChange(charSpec.copy(blast1AId = it)) },
                    )
                    PowerPickerGroup(
                        title = "Blast 1 — L2 + ↑/↓ + ○",
                        slotType = PowerSlotType.BLAST1,
                        selectedId = charSpec.blast1BId,
                        baseFighter = baseFighter,
                        onSelect = { onCharChange(charSpec.copy(blast1BId = it)) },
                    )
                    PowerPickerGroup(
                        title = "Blast 2 — L2 + △",
                        slotType = PowerSlotType.BLAST2,
                        selectedId = charSpec.blast2AId,
                        baseFighter = baseFighter,
                        onSelect = { onCharChange(charSpec.copy(blast2AId = it)) },
                    )
                    PowerPickerGroup(
                        title = "Blast 2 — L2 + ↑ + △",
                        slotType = PowerSlotType.BLAST2,
                        selectedId = charSpec.blast2BId,
                        baseFighter = baseFighter,
                        onSelect = { onCharChange(charSpec.copy(blast2BId = it)) },
                    )
                    PowerPickerGroup(
                        title = "Ultimate — L2 + ↓ + △",
                        slotType = PowerSlotType.ULTIMATE,
                        selectedId = charSpec.ultimateId,
                        baseFighter = baseFighter,
                        onSelect = { onCharChange(charSpec.copy(ultimateId = it)) },
                    )
                }
                SectionCard("Personalização de Cor, Ki, Dano e Aura", Icons.Rounded.AutoAwesome, accent = Dbz.SaiyanGold) {
                    ColorPickerRow("Cor do Feixe (Blast 2 — L2+△)", charSpec.blast2AColorHex) {
                        onCharChange(charSpec.copy(blast2AColorHex = it))
                    }
                    ColorPickerRow("Cor do Feixe (Ultimate — L2+↓+△)", charSpec.ultimateColorHex) {
                        onCharChange(charSpec.copy(ultimateColorHex = it))
                    }
                    AntiTrapSlider(
                        label = "Escala do Efeito / Feixe",
                        format = { "${it}%" },
                        value = charSpec.effectScalePct,
                        range = 60..200,
                        step = 10,
                        accent = Dbz.KiBlue,
                        onChange = { onCharChange(charSpec.copy(effectScalePct = it)) },
                    )
                    AntiTrapSlider(
                        label = "Estoques de Blast 1 (L2+○)",
                        format = { "$it estoques" },
                        value = charSpec.blast1Stocks,
                        range = 1..5,
                        accent = Dbz.KiBlue,
                        onChange = { onCharChange(charSpec.copy(blast1Stocks = it)) },
                    )
                    AntiTrapSlider(
                        label = "Barras de Ki — Blast 2 (L2+△)",
                        format = { "$it barras" },
                        value = charSpec.blast2AKiBars,
                        range = 1..5,
                        accent = Dbz.SaiyanGold,
                        onChange = { onCharChange(charSpec.copy(blast2AKiBars = it)) },
                    )
                    AntiTrapSlider(
                        label = "Barras de Ki — Ultimate (L2+↓+△)",
                        format = { "$it barras" },
                        value = charSpec.ultimateKiBars,
                        range = 1..5,
                        accent = Color(0xFFA855F7),
                        onChange = { onCharChange(charSpec.copy(ultimateKiBars = it)) },
                    )
                    AntiTrapSlider(
                        label = "Multiplicador de Dano dos Poderes",
                        format = { "${it}%" },
                        value = charSpec.damageMultiplierPct,
                        range = 50..300,
                        step = 10,
                        accent = Color(0xFFEF4444),
                        onChange = { onCharChange(charSpec.copy(damageMultiplierPct = it)) },
                    )
                    HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.4f))
                    Text("Estilo de Aura", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.auraStyles.forEach { st ->
                            FilterChip(
                                selected = charSpec.auraStyle == st,
                                onClick = { onCharChange(charSpec.copy(auraStyle = st)) },
                                label = { Text(st) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    ColorPickerRow("Cor da Aura", charSpec.auraColorHex) {
                        onCharChange(charSpec.copy(auraColorHex = it))
                    }
                    AntiTrapSlider(
                        label = "Intensidade da Aura",
                        format = { "${it}%" },
                        value = charSpec.auraIntensityPct,
                        range = 20..200,
                        step = 10,
                        accent = Dbz.SaiyanGold,
                        onChange = { onCharChange(charSpec.copy(auraIntensityPct = it)) },
                    )
                }
            }
            3 -> {
                // === TAB 3: VOZES CUSTOMIZÁVEIS (COM TRAVA BTBR) ===
                SectionCard("Vozes do Personagem Addon", Icons.Rounded.RecordVoiceOver, accent = Dbz.ShenronGreen) {
                    Surface(
                        color = Dbz.ShenronGreen.copy(alpha = 0.14f),
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(1.dp, Dbz.ShenronGreen.copy(alpha = 0.45f)),
                    ) {
                        Text(
                            "Proteção BTBR Beta 5 ativa: overrides de voz do Estúdio disparam EXCLUSIVAMENTE em slots/trajes Addon — trajes nativos 0..9 do BTBR nunca são interceptados.",
                            style = MaterialTheme.typography.bodySmall,
                            modifier = Modifier.padding(10.dp),
                        )
                    }
                    Text("Banco de Voz Geral (da ISO)", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.fighters.take(10).forEach { f ->
                            FilterChip(
                                selected = charSpec.voiceBaseId == f.canonicalId,
                                onClick = { onCharChange(charSpec.copy(voiceBaseId = f.canonicalId)) },
                                label = { Text(f.displayName) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    Text("Grito de Poder Combinado (da ISO)", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.fighters.take(10).forEach { f ->
                            FilterChip(
                                selected = charSpec.voiceShoutId == f.canonicalId,
                                onClick = { onCharChange(charSpec.copy(voiceShoutId = f.canonicalId)) },
                                label = { Text(f.displayName) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.4f))
                    Text("Importar Áudios Próprios (.wav / .ogg)", style = MaterialTheme.typography.titleSmall)
                    listOf(
                        Triple("blast1", "Gatilho Blast 1 (L2+○)", charSpec.customVoiceBlast1),
                        Triple("blast2", "Gatilho Blast 2 (L2+△)", charSpec.customVoiceBlast2),
                        Triple("ultimate", "Gatilho Ultimate (L2+↓+△)", charSpec.customVoiceUltimate),
                        Triple("intro", "Gatilho Intro da Luta", charSpec.customVoiceIntro),
                        Triple("victory", "Gatilho Vitória", charSpec.customVoiceVictory),
                    ).forEach { (slot, lbl, file) ->
                        OutlinedButton(
                            onClick = { onPickVoice(slot) },
                            modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(10.dp)),
                        ) {
                            Text(if (file.isNotBlank()) "$lbl · $file ✓" else "$lbl · Selecionar .wav/.ogg")
                        }
                    }
                }
            }
            4 -> {
                // === TAB 4: ANIMAÇÕES E EDITOR DE KEYFRAMES ===
                SectionCard("Linha do Tempo e Keyframes de Animação", Icons.Rounded.Animation, accent = Dbz.KiBlue) {
                    AntiTrapSlider(
                        label = "Cursor da Linha do Tempo (Prévia)",
                        format = { "Frame $it" },
                        value = previewFrame,
                        range = 0..60,
                        accent = Dbz.KiBlue,
                        onChange = onPreviewFrameChange,
                    )
                    charSpec.keyframes.forEachIndexed { idx, kf ->
                        Card(
                            colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerLow),
                            shape = RoundedCornerShape(12.dp),
                        ) {
                            Column(Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                                Text("${kf.label} · Vínculo: ${kf.bindTarget}", style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Bold)
                                AntiTrapSlider(
                                    label = "Frame de Impacto",
                                    format = { "F#${it}" },
                                    value = kf.impactFrame,
                                    range = 1..60,
                                    onChange = { v ->
                                        val updated = charSpec.keyframes.toMutableList()
                                        updated[idx] = kf.copy(impactFrame = v)
                                        onCharChange(charSpec.copy(keyframes = updated))
                                        onPreviewFrameChange(v)
                                    },
                                )
                                AntiTrapSlider(
                                    label = "Frame de Projétil / Feixe",
                                    format = { "F#${it}" },
                                    value = kf.projectileFrame,
                                    range = 1..60,
                                    accent = Dbz.SaiyanGold,
                                    onChange = { v ->
                                        val updated = charSpec.keyframes.toMutableList()
                                        updated[idx] = kf.copy(projectileFrame = v)
                                        onCharChange(charSpec.copy(keyframes = updated))
                                        onPreviewFrameChange(v)
                                    },
                                )
                                AntiTrapSlider(
                                    label = "Frame de Som / Voz",
                                    format = { "F#${it}" },
                                    value = kf.soundFrame,
                                    range = 0..60,
                                    accent = Dbz.ShenronGreen,
                                    onChange = { v ->
                                        val updated = charSpec.keyframes.toMutableList()
                                        updated[idx] = kf.copy(soundFrame = v)
                                        onCharChange(charSpec.copy(keyframes = updated))
                                        onPreviewFrameChange(v)
                                    },
                                )
                            }
                        }
                    }
                }
            }
            5 -> {
                // === TAB 5: MAPAS / CENÁRIOS (STAGE ADDON) ===
                SectionCard("Seus Mapas Addon ($gameName)", Icons.Rounded.Landscape, accent = Dbz.KiBlue) {
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedButton(onClick = onNewStage, modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp))) {
                            Text("+ Novo Mapa Addon")
                        }
                        savedStages.forEach { st ->
                            FilterChip(
                                selected = st.id == stageSpec.id,
                                onClick = { onStageChange(st) },
                                label = { Text(st.name) },
                                trailingIcon = {
                                    Icon(
                                        Icons.Rounded.Delete,
                                        contentDescription = "Excluir ${st.name}",
                                        modifier = Modifier.size(16.dp).clickable { onDeleteStage(st.id) },
                                    )
                                },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                }
                SectionCard("Configuração do Cenário Addon", Icons.Rounded.Landscape, accent = MaterialTheme.colorScheme.primary) {
                    OutlinedTextField(
                        value = stageSpec.name,
                        onValueChange = { onStageChange(stageSpec.copy(name = it)) },
                        label = { Text("Nome do Mapa Addon") },
                        singleLine = true,
                        modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(12.dp)),
                    )
                    Text("Base / Geometria do Cenário", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.stageBases.forEach { sb ->
                            FilterChip(
                                selected = stageSpec.baseStageId == sb.canonicalId,
                                onClick = { onStageChange(stageSpec.copy(baseStageId = sb.canonicalId)) },
                                label = { Text(sb.displayName) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    OutlinedButton(
                        onClick = onPickStagePak,
                        modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Text(
                            if (stageSpec.importedPakPath.isNotBlank()) "Arquivo .pak importado ✓ (Trocar)"
                            else "Importar Geometria .pak Customizada (Opcional)",
                        )
                    }
                    Text("Céu e Clima", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.skyPresets.forEach { sky ->
                            FilterChip(
                                selected = stageSpec.skyPreset == sky,
                                onClick = { onStageChange(stageSpec.copy(skyPreset = sky)) },
                                label = { Text(sky) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.weatherPresets.forEach { w ->
                            FilterChip(
                                selected = stageSpec.weatherPreset == w,
                                onClick = { onStageChange(stageSpec.copy(weatherPreset = w)) },
                                label = { Text(w) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    ColorPickerRow("Iluminação do Mapa", stageSpec.lightingHex) {
                        onStageChange(stageSpec.copy(lightingHex = it))
                    }
                    Text("Música do Cenário (BGM)", style = MaterialTheme.typography.titleSmall)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        StudioCatalog.bgmTracks.forEach { tr ->
                            FilterChip(
                                selected = stageSpec.bgmTrack == tr,
                                onClick = { onStageChange(stageSpec.copy(bgmTrack = tr)) },
                                label = { Text(tr) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    AntiTrapSlider(
                        label = "Distância de Spawn dos Lutadores",
                        format = { "${it}%" },
                        value = stageSpec.spawnDistancePct,
                        range = 60..160,
                        step = 10,
                        accent = Dbz.KiBlue,
                        onChange = { onStageChange(stageSpec.copy(spawnDistancePct = it)) },
                    )
                    AntiTrapSlider(
                        label = "Limites da Arena (Escala de Voo/Borda)",
                        format = { "${it}%" },
                        value = stageSpec.arenaBoundsPct,
                        range = 70..180,
                        step = 10,
                        accent = Dbz.SaiyanGold,
                        onChange = { onStageChange(stageSpec.copy(arenaBoundsPct = it)) },
                    )
                }
            }
            else -> {
                // === TAB 6: PACOTES PORTÁTEIS (.drmod / .zip) + ANTI-CHEAT ===
                SectionCard("Exportar e Importar Pacotes (.drmod / .zip)", Icons.Rounded.Inventory2, accent = Dbz.SaiyanGold) {
                    Text(
                        "Pacotes usam identificadores canônicos compatíveis entre BT3, BT4 e BTBR (com fallback automático caso um poder exclusivo seja aberto no BT3 puro).",
                        style = MaterialTheme.typography.bodySmall,
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Button(onClick = onExportChar, modifier = Modifier.gamepadFocusRing(RoundedCornerShape(12.dp))) {
                            Icon(Icons.Rounded.Upload, null, Modifier.size(16.dp))
                            Spacer(Modifier.width(6.dp))
                            Text("Exportar Personagem (.drmod)")
                        }
                        Button(onClick = onExportStage, modifier = Modifier.gamepadFocusRing(RoundedCornerShape(12.dp))) {
                            Icon(Icons.Rounded.Upload, null, Modifier.size(16.dp))
                            Spacer(Modifier.width(6.dp))
                            Text("Exportar Mapa (.drmod)")
                        }
                        OutlinedButton(onClick = onImportPackage, modifier = Modifier.gamepadFocusRing(RoundedCornerShape(12.dp))) {
                            Icon(Icons.Rounded.Download, null, Modifier.size(16.dp))
                            Spacer(Modifier.width(6.dp))
                            Text("Importar Pacote (.drmod / .zip)")
                        }
                    }
                }
                SectionCard("Proteção Anti-Cheat Online", Icons.Rounded.Security, accent = if (antiCheatSummary.first) Dbz.ShenronGreen else Color(0xFFEF4444)) {
                    Surface(
                        color = (if (antiCheatSummary.first) Dbz.ShenronGreen else Color(0xFFEF4444)).copy(alpha = 0.16f),
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(1.dp, (if (antiCheatSummary.first) Dbz.ShenronGreen else Color(0xFFEF4444)).copy(alpha = 0.55f)),
                    ) {
                        Column(Modifier.padding(10.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                            Text(
                                text = "Status Atual · Hash: ${antiCheatSummary.second}",
                                style = MaterialTheme.typography.titleSmall,
                                fontWeight = FontWeight.Bold,
                                color = if (antiCheatSummary.first) Dbz.ShenronGreen else Color(0xFFFCA5A5),
                            )
                            Text(antiCheatSummary.third, style = MaterialTheme.typography.bodySmall)
                        }
                    }
                    if (!antiCheatSummary.first) {
                        OutlinedButton(
                            onClick = onDisableForRanked,
                            modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(10.dp)),
                        ) {
                            Text("Desativar Personagens Addon (Modo Online Ranked Limpo)")
                        }
                    }
                    Text(
                        "• Online Ranked e Público Padrão: bloqueio automático de personagens Addon e qualquer alteração de dano, Ki, vida ou moveset via validação de checksum.\n" +
                            "• Salas Privadas / Custom (Sem ELO): o host pode habilitar 'Permitir Custom (Sem ELO)' exigindo hash idêntico entre ambos os jogadores para garantir zero desync.",
                        style = MaterialTheme.typography.bodySmall,
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                }
            }
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun PowerPickerGroup(
    title: String,
    slotType: PowerSlotType,
    selectedId: String,
    baseFighter: com.dfdx047.dragonrage.data.StudioFighterBase,
    onSelect: (String) -> Unit,
) {
    val options = remember(slotType) { StudioCatalog.powers.filter { it.slotType == slotType } }
    Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Text(title, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.SemiBold)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            options.forEach { p ->
                val compat = StudioCatalog.isPowerCompatible(baseFighter, p)
                FilterChip(
                    selected = selectedId == p.canonicalId,
                    enabled = compat,
                    onClick = { if (compat) onSelect(p.canonicalId) },
                    label = { Text(if (compat) p.name else "${p.name} (Incompatível)") },
                    leadingIcon = if (!compat) {
                        { Icon(Icons.Rounded.Warning, null, Modifier.size(14.dp)) }
                    } else null,
                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                )
            }
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun ColorPickerRow(
    title: String,
    selectedHex: String,
    onSelect: (String) -> Unit,
) {
    Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Text(title, style = MaterialTheme.typography.titleSmall)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            StudioCatalog.colors.forEach { opt: StudioColorOption ->
                val sel = selectedHex.equals(opt.hex, ignoreCase = true)
                FilterChip(
                    selected = sel,
                    onClick = { onSelect(opt.hex) },
                    label = { Text(opt.label) },
                    leadingIcon = {
                        Box(
                            Modifier
                                .size(14.dp)
                                .clip(CircleShape)
                                .background(opt.color)
                                .border(1.dp, Color.White.copy(alpha = 0.6f), CircleShape),
                        ) {
                            if (sel) Icon(Icons.Rounded.Check, null, tint = Color.Black, modifier = Modifier.size(12.dp).align(Alignment.Center))
                        }
                    },
                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                )
            }
        }
    }
}

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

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
import androidx.compose.material.icons.automirrored.rounded.ArrowBack
import androidx.compose.material.icons.rounded.Animation
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Bolt
import androidx.compose.material.icons.rounded.CameraAlt
import androidx.compose.material.icons.rounded.Check
import androidx.compose.material.icons.rounded.Delete
import androidx.compose.material.icons.rounded.Download
import androidx.compose.material.icons.rounded.ExpandLess
import androidx.compose.material.icons.rounded.ExpandMore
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
import androidx.compose.material.icons.rounded.Visibility
import androidx.compose.material.icons.rounded.VisibilityOff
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
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.audio.LauncherAudio
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.GamePaths
import com.dfdx047.dragonrage.data.ModPakImporter
import com.dfdx047.dragonrage.data.PowerSlotType
import com.dfdx047.dragonrage.data.StudioCatalog
import com.dfdx047.dragonrage.data.StudioCharacterSpec
import com.dfdx047.dragonrage.data.StudioColorOption
import com.dfdx047.dragonrage.data.StudioStageSpec
import com.dfdx047.dragonrage.data.StudioStorage
import com.dfdx047.dragonrage.data.UiPrefs
import com.dfdx047.dragonrage.ui.components.AntiTrapSlider
import com.dfdx047.dragonrage.ui.components.FullScreenStudio3DShowroom
import com.dfdx047.dragonrage.ui.components.LocalLauncherController
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.components.Studio3DCameraHud
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.theme.Dbz
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

private data class StudioTabDef(val title: String, val icon: ImageVector, val tabIndex: Int)

private val CHAR_DOCK_TABS = listOf(
    StudioTabDef("Base & Cores", Icons.Rounded.Person, 0),
    StudioTabDef("Combos", Icons.Rounded.SportsMartialArts, 1),
    StudioTabDef("Poderes", Icons.Rounded.Bolt, 2),
    StudioTabDef("Vozes", Icons.Rounded.RecordVoiceOver, 3),
    StudioTabDef("Animação", Icons.Rounded.Animation, 4),
    StudioTabDef("Pacotes", Icons.Rounded.Inventory2, 6),
)

private val STAGE_DOCK_TABS = listOf(
    StudioTabDef("Maquete & Luz", Icons.Rounded.Landscape, 5),
    StudioTabDef("Pacotes", Icons.Rounded.Inventory2, 6),
)

private val STUDIO_TARGET_GAMES = listOf(Game.BT3, Game.BT4, Game.BTBR)

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun CreationStudioScreen(
    vm: AppViewModel,
    onBack: () -> Unit = {},
    onSelectTargetGame: ((Game) -> Unit)? = null,
    onOpenGameSetup: ((Game) -> Unit)? = null,
    onReplayGuide: (() -> Unit)? = null,
    suppressTargetPicker: Boolean = false,
    returnFromGameTick: Int = 0,
    returnStudioTab: String? = null,
    returnStudioSlug: String? = null,
) {
    val ctx = LocalContext.current
    val uiPrefs = remember { UiPrefs.get(ctx) }
    val uiState = uiPrefs.state
    val scope = rememberCoroutineScope()
    val ctl = LocalLauncherController.current
    val cfg = LocalConfiguration.current
    val splitView = cfg.screenWidthDp >= 720 // RP5 1920x1080 Split View vs RG Cube 720x720 vertical layout

    val storage = remember(vm.game) { StudioStorage(ctx, vm.game) }
    var refreshTick by remember { mutableIntStateOf(0) }
    LaunchedEffect(vm.game) {
        withContext(Dispatchers.IO) { storage.repairAllStudioMods() }
        refreshTick++
    }
    val savedChars = remember(vm.game, refreshTick) { storage.listCharacters() }
    val savedStages = remember(vm.game, refreshTick) { storage.listStages() }

    // Check which Studio target games have their ISO/CHD already installed (BT3, BT4, BTBR — never BT2)
    val gameIsoReady = remember(refreshTick) {
        STUDIO_TARGET_GAMES.associateWith { g ->
            val p = GamePaths(ctx, g)
            p.installedMarker.isFile || p.gameData.listFiles().orEmpty().any {
                it.name.endsWith(".iso", true) || it.name.endsWith(".chd", true) || it.name.equals("disc", true)
            }
        }
    }
    var showTargetPickerCard by rememberSaveable {
        mutableStateOf(onSelectTargetGame != null && !uiState.value.studioTargetChosen)
    }

    var isStageMode by rememberSaveable(vm.game) { mutableStateOf(false) }
    var activeTab by rememberSaveable(vm.game) { mutableIntStateOf(0) }
    var hideHud by rememberSaveable { mutableStateOf(false) }
    var compactDrawerOpen by rememberSaveable { mutableStateOf(true) }
    var charSpec by remember(vm.game) { mutableStateOf(savedChars.firstOrNull() ?: StudioCharacterSpec()) }
    var stageSpec by remember(vm.game) { mutableStateOf(savedStages.firstOrNull() ?: StudioStageSpec()) }

    // Restore exact sub-tab (CHARACTER vs STAGE) and active slug when returning from GameActivity test!
    LaunchedEffect(returnFromGameTick, vm.game) {
        if (returnFromGameTick > 0) {
            refreshTick++
            if (returnStudioTab.equals("STAGE", ignoreCase = true)) {
                isStageMode = true
                activeTab = STAGE_DOCK_TABS.first().tabIndex
                if (!returnStudioSlug.isNullOrBlank()) {
                    storage.listStages().firstOrNull { it.id == returnStudioSlug }?.let { stageSpec = it }
                }
            } else if (returnStudioTab.equals("CHARACTER", ignoreCase = true)) {
                isStageMode = false
                if (activeTab !in CHAR_DOCK_TABS.map { it.tabIndex }) activeTab = 0
                if (!returnStudioSlug.isNullOrBlank()) {
                    storage.listCharacters().firstOrNull { it.id == returnStudioSlug }?.let { charSpec = it }
                }
            }
        }
    }
    var notice by remember { mutableStateOf<String?>(null) }
    var showPakImporter by rememberSaveable { mutableStateOf(false) }
    var previewTempPakPath by remember { mutableStateOf("") }
    var snapshotTick by remember { mutableIntStateOf(0) }

    // Interactive Preview state
    var previewTimelineFrame by rememberSaveable { mutableIntStateOf(14) }
    var testDummyMode by rememberSaveable { mutableIntStateOf(0) } // 0 parado, 1 defendendo, 2 atacando
    var testInfiniteKi by rememberSaveable { mutableStateOf(true) }

    val activeDockTabs = if (isStageMode) STAGE_DOCK_TABS else CHAR_DOCK_TABS

    // Intercept L1 / R1 inside Creation Studio so physical controller cycles current mode's dock tabs cleanly
    DisposableEffect(ctl, isStageMode) {
        ctl.subTabHandler = { delta ->
            LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TAB)
            val tabs = if (isStageMode) STAGE_DOCK_TABS else CHAR_DOCK_TABS
            val curPos = tabs.indexOfFirst { it.tabIndex == activeTab }.coerceAtLeast(0)
            activeTab = tabs[(curPos + delta + tabs.size) % tabs.size].tabIndex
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
                    val mime = ctx.contentResolver.getType(uri).orEmpty().lowercase()
                    val out = File(dir, "voice_${voicePickSlot}.wav")
                    withContext(Dispatchers.IO) {
                        if (mime.contains("wav")) {
                            ctx.contentResolver.openInputStream(uri)?.use { inp -> out.outputStream().use { inp.copyTo(it) } }
                        } else {
                            // Convert .ogg / .mp3 / .m4a / .opus / .flac -> 16-bit PCM WAV so BT3, BTBR & BT4 play natively!
                            runCatching {
                                com.dfdx047.dragonrage.data.AudioConverter.convertUriToWav(ctx, uri, out)
                            }.onFailure {
                                ctx.contentResolver.openInputStream(uri)?.use { inp -> out.outputStream().use { inp.copyTo(it) } }
                            }
                        }
                    }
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

    var pendingPostCapture by remember { mutableStateOf<String?>(null) }

    fun finishSaveCharacter(bmp: android.graphics.Bitmap?) {
        runCatching {
            val saved = storage.saveCharacter(charSpec, portraitBitmap = bmp)
            bmp?.recycle()
            charSpec = saved
            refreshTick++
            "Personagem Addon salvo (${vm.game.id.uppercase()}): ${saved.name}"
        }.onSuccess { notice = it }.onFailure { notice = "Erro ao salvar: ${it.message}" }
    }

    fun finishTestInGame(bmp: android.graphics.Bitmap?) {
        runCatching {
            val cSaved = storage.saveCharacter(charSpec, portraitBitmap = bmp)
            bmp?.recycle()
            charSpec = cSaved
            val sSaved = if (isStageMode) storage.saveStage(stageSpec).also { stageSpec = it } else null
            refreshTick++
            storage.writeQuickTestRequest(
                characterId = cSaved.id,
                stageId = sSaved?.id,
                dummyMode = testDummyMode,
                infiniteKi = testInfiniteKi,
                tab = if (isStageMode) "STAGE" else "CHARACTER",
                slug = if (isStageMode) sSaved?.id.orEmpty() else cSaved.id,
            )
            vm.play()
        }.onFailure { notice = "Não foi possível abrir o teste no jogo: ${it.message}" }
    }

    fun doSaveActive() {
        if (isStageMode) {
            runCatching {
                stageSpec = storage.saveStage(stageSpec)
                refreshTick++
                "Mapa Addon salvo (${vm.game.id.uppercase()}): ${stageSpec.name}"
            }.onSuccess { notice = it }.onFailure { notice = "Erro ao salvar: ${it.message}" }
        } else {
            // Auto-generate transparent 3D portrait + HUD face icon from current model unless user imported a gallery photo
            val hasManualGallery = charSpec.id.isNotBlank() &&
                File(storage.paths.mods, "${charSpec.id}/.manual_portrait").isFile &&
                File(storage.paths.mods, "${charSpec.id}/portrait_src.png").isFile
            if (!hasManualGallery) {
                pendingPostCapture = "SAVE"
                snapshotTick++
            } else {
                finishSaveCharacter(null)
            }
        }
    }

    fun doTestInGame() {
        if (!isStageMode) {
            val hasManualGallery = charSpec.id.isNotBlank() &&
                File(storage.paths.mods, "${charSpec.id}/.manual_portrait").isFile &&
                File(storage.paths.mods, "${charSpec.id}/portrait_src.png").isFile
            if (!hasManualGallery) {
                pendingPostCapture = "TEST"
                snapshotTick++
                return
            }
        }
        finishTestInGame(null)
    }

    val auraColor = StudioCatalog.parseColor(charSpec.auraColorHex, Dbz.SaiyanGold)
    val accentColor = if (isStageMode) Dbz.KiBlue else auraColor
    val bodyFighter = StudioCatalog.fighterById(charSpec.bodyFighterId)
    val hairFighterId = if (charSpec.hairFighterId.isNotBlank()) StudioCatalog.fighterById(charSpec.hairFighterId).idFor(vm.game) else -1
    val stageBase = StudioCatalog.stageBaseById(stageSpec.baseStageId)
    val effectiveCustomBodyPak = remember(previewTempPakPath, charSpec.id, charSpec.importedBodyPak, vm.game, refreshTick) {
        when {
            previewTempPakPath.isNotBlank() && File(previewTempPakPath).isFile -> previewTempPakPath
            charSpec.importedBodyPak.isNotBlank() && charSpec.id.isNotBlank() ->
                File(storage.paths.mods, "${charSpec.id}/${charSpec.importedBodyPak}").takeIf { it.isFile }?.absolutePath.orEmpty()
            else -> ""
        }
    }

    // Keep the 3D subject centered in the unobstructed showroom area (left 64% on RP5, top 54% on RG Cube)
    val viewportOffX = if (showPakImporter && splitView) -0.46f else if (!hideHud && splitView) -0.36f else 0.0f
    val viewportOffY = if (showPakImporter && !splitView) 0.30f else if (!hideHud && !splitView && compactDrawerOpen) 0.24f else if (splitView && !hideHud) -0.05f else 0.0f

    val partFighterIds12 = remember(charSpec.parts, charSpec.hairFighterId, vm.game) {
        IntArray(12) { idx ->
            val key = StudioCatalog.partSlots12.getOrNull(idx)?.first.orEmpty()
            val cid = charSpec.parts[key]?.takeIf { it.isNotBlank() }
                ?: if (key == "hair" && charSpec.hairFighterId.isNotBlank()) charSpec.hairFighterId else ""
            if (cid.isNotBlank()) StudioCatalog.fighterById(cid).idFor(vm.game) else -1
        }
    }
    val bodySizes7 = remember(charSpec.bodySizes) {
        intArrayOf(
            charSpec.bodySizes["headsize"] ?: 100,
            charSpec.bodySizes["hairsize"] ?: 100,
            charSpec.bodySizes["handsize"] ?: 100,
            charSpec.bodySizes["footsize"] ?: 100,
            charSpec.bodySizes["armbuild"] ?: 100,
            charSpec.bodySizes["torsobuild"] ?: 100,
            charSpec.bodySizes["legbuild"] ?: 100,
        )
    }

    val extraSlots4 = remember(charSpec.extraLayers) {
        IntArray(4) { idx ->
            val layer = charSpec.extraLayers.getOrNull(idx)
            if (layer == null || layer.fighterId.isBlank()) -1
            else StudioCatalog.extraLayerSlots13.indexOf(layer.slot.lowercase()).let { if (it >= 0) it else -1 }
        }
    }
    val extraFighters4 = remember(charSpec.extraLayers, vm.game) {
        IntArray(4) { idx ->
            val layer = charSpec.extraLayers.getOrNull(idx)
            if (layer == null || layer.fighterId.isBlank()) -1
            else StudioCatalog.fighterById(layer.fighterId).idFor(vm.game)
        }
    }
    val extraCostumes4 = remember(charSpec.extraLayers) {
        IntArray(4) { idx ->
            charSpec.extraLayers.getOrNull(idx)?.costume ?: 0
        }
    }

    Box(modifier = Modifier.fillMaxSize()) {
        // 1. FULL-SCREEN INFINITE CYCLORAMA 3D SHOWROOM (100% of screen behind floating Studio UI)
        FullScreenStudio3DShowroom(
            isStageMode = isStageMode && !showPakImporter,
            gameDataDir = storage.paths.gameData.absolutePath,
            gameId = vm.game.id,
            bodyId = bodyFighter.idFor(vm.game),
            bodyCostume = charSpec.bodyCostume,
            damageLevel = charSpec.damageLevel,
            partFighterIds12 = partFighterIds12,
            extraSlots4 = extraSlots4,
            extraFighters4 = extraFighters4,
            extraCostumes4 = extraCostumes4,
            bodySizes7 = bodySizes7,
            hairId = hairFighterId,
            damaged = charSpec.battleDamaged,
            customBodyPak = effectiveCustomBodyPak,
            hairColorHex = charSpec.hairColorHex,
            outfitColorHex = charSpec.outfitColorHex,
            accentColorHex = charSpec.accentColorHex,
            auraColorHex = charSpec.auraColorHex,
            auraStyle = charSpec.auraStyle,
            auraIntensityPct = charSpec.auraIntensityPct,
            bodyScalePct = charSpec.bodyScale,
            poseIdx = charSpec.previewPose,
            stageDiscIndex = stageBase.discStageIndex,
            stageCustomPak = stageSpec.importedPakPath,
            skyPreset = stageSpec.skyPreset,
            lightingHex = stageSpec.lightingHex,
            weatherPreset = stageSpec.weatherPreset,
            arenaBoundsPct = stageSpec.arenaBoundsPct,
            viewportOffsetX = viewportOffX,
            viewportOffsetY = viewportOffY,
            returnFromGameTick = returnFromGameTick,
            snapshotRequestTick = snapshotTick,
            onSnapshotCaptured = { bmp ->
                val post = pendingPostCapture
                pendingPostCapture = null
                when (post) {
                    "SAVE" -> scope.launch { finishSaveCharacter(bmp) }
                    "TEST" -> scope.launch { finishTestInGame(bmp) }
                    else -> if (bmp != null) {
                        scope.launch {
                            runCatching {
                                if (isStageMode) {
                                    val saved = storage.saveStage(stageSpec, thumbnailBitmap = bmp)
                                    bmp.recycle()
                                    stageSpec = saved
                                    refreshTick++
                                    "Miniatura 3D do mapa salva: ${saved.name}"
                                } else {
                                    val saved = storage.saveCharacter(charSpec, portraitBitmap = bmp)
                                    bmp.recycle()
                                    charSpec = saved
                                    refreshTick++
                                    ctx.getString(R.string.studio_capture_3d_portrait_ok)
                                }
                            }.onSuccess { notice = it }.onFailure { notice = it.message }
                        }
                    }
                }
            },
            modifier = Modifier.fillMaxSize(),
        )

        // 2. TOP FLOATING TRANSLUCENT BAR: [← Games] [BT3|BT4|BTBR] [Character | Map] [Project] [?] [HUD] [Save] [Test in Game]
        Surface(
            color = Color(0xCC0B101D),
            shape = RoundedCornerShape(16.dp),
            border = BorderStroke(1.dp, accentColor.copy(alpha = 0.42f)),
            modifier = Modifier
                .align(Alignment.TopCenter)
                .fillMaxWidth()
                .padding(horizontal = if (splitView) 14.dp else 8.dp, vertical = 8.dp),
        ) {
            Column(Modifier.fillMaxWidth()) {
                Row(
                    modifier = Modifier.fillMaxWidth().padding(horizontal = 8.dp, vertical = 6.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(5.dp),
                ) {
                    Surface(
                        color = Color(0x33FFFFFF),
                        shape = RoundedCornerShape(10.dp),
                        modifier = Modifier
                            .clickable(onClick = onBack)
                            .gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Row(
                            Modifier.padding(horizontal = if (splitView) 9.dp else 6.dp, vertical = 6.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(3.dp),
                        ) {
                            Icon(Icons.AutoMirrored.Rounded.ArrowBack, stringResource(R.string.studio_back_games), tint = Color.White, modifier = Modifier.size(18.dp))
                            if (splitView) {
                                Text(
                                    stringResource(R.string.studio_back_games),
                                    color = Color.White,
                                    style = MaterialTheme.typography.labelMedium,
                                    fontWeight = FontWeight.Bold,
                                    maxLines = 1,
                                )
                            }
                        }
                    }

                    // Dedicated isolated Target Game Selector (BT3 | BT4 | BTBR) — shown inline on wide screens
                    if (splitView && onSelectTargetGame != null) {
                        StudioTargetGamePills(
                            activeGame = vm.game,
                            gameIsoReady = gameIsoReady,
                            compact = false,
                            onPick = { target ->
                                LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TOGGLE)
                                onSelectTargetGame(target)
                                showTargetPickerCard = false
                                notice = ctx.getString(R.string.studio_target_switched, target.id.uppercase())
                            },
                        )
                    }

                    FilterChip(
                        selected = !isStageMode,
                        onClick = {
                            LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TAB)
                            isStageMode = false
                            if (activeTab == 5) activeTab = 0
                        },
                        label = { Text(stringResource(R.string.studio_mode_character), fontWeight = FontWeight.Bold, maxLines = 1) },
                        leadingIcon = { Icon(Icons.Rounded.Person, null, Modifier.size(15.dp)) },
                        colors = FilterChipDefaults.filterChipColors(
                            selectedContainerColor = Dbz.SaiyanGold,
                            selectedLabelColor = Color.Black,
                            selectedLeadingIconColor = Color.Black,
                        ),
                        modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                    )
                    FilterChip(
                        selected = isStageMode,
                        onClick = {
                            LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TAB)
                            isStageMode = true
                            activeTab = 5
                        },
                        label = { Text(stringResource(R.string.studio_mode_map), fontWeight = FontWeight.Bold, maxLines = 1) },
                        leadingIcon = { Icon(Icons.Rounded.Landscape, null, Modifier.size(15.dp)) },
                        colors = FilterChipDefaults.filterChipColors(
                            selectedContainerColor = Dbz.KiBlue,
                            selectedLabelColor = Color.Black,
                            selectedLeadingIconColor = Color.Black,
                        ),
                        modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                    )

                    if (splitView) {
                        Column(Modifier.weight(1f).padding(horizontal = 4.dp)) {
                            Text(
                                text = if (isStageMode) stageSpec.name else charSpec.name,
                                style = MaterialTheme.typography.titleSmall,
                                fontWeight = FontWeight.Bold,
                                color = Color.White,
                                maxLines = 1,
                                overflow = TextOverflow.Ellipsis,
                            )
                            Text(
                                text = "${vm.game.id.uppercase()} · ${savedChars.size} / ${savedStages.size}",
                                style = MaterialTheme.typography.labelSmall,
                                color = accentColor.copy(alpha = 0.9f),
                                maxLines = 1,
                            )
                        }
                    } else {
                        Spacer(Modifier.weight(1f))
                    }

                    if (onReplayGuide != null) {
                        IconButton(
                            onClick = onReplayGuide,
                            modifier = Modifier.size(32.dp).gamepadFocusRing(CircleShape),
                        ) {
                            Icon(
                                Icons.Rounded.AutoAwesome,
                                contentDescription = stringResource(R.string.studio_guide_replay),
                                tint = Dbz.SaiyanGold,
                                modifier = Modifier.size(18.dp),
                            )
                        }
                    }

                    IconButton(
                        onClick = { hideHud = !hideHud },
                        modifier = Modifier.size(32.dp).gamepadFocusRing(CircleShape),
                    ) {
                        Icon(
                            imageVector = if (hideHud) Icons.Rounded.Visibility else Icons.Rounded.VisibilityOff,
                            contentDescription = stringResource(if (hideHud) R.string.studio_show_hud else R.string.studio_hide_hud),
                            tint = if (hideHud) Dbz.SaiyanGold else Color.White.copy(alpha = 0.85f),
                            modifier = Modifier.size(18.dp),
                        )
                    }

                    IconButton(
                        onClick = ::doSaveActive,
                        modifier = Modifier.size(32.dp).gamepadFocusRing(CircleShape),
                    ) {
                        Icon(Icons.Rounded.Save, stringResource(R.string.studio_save), tint = Dbz.KiBlue, modifier = Modifier.size(19.dp))
                    }

                    Button(
                        onClick = ::doTestInGame,
                        contentPadding = PaddingValues(horizontal = if (splitView) 12.dp else 9.dp, vertical = 6.dp),
                        colors = ButtonDefaults.buttonColors(containerColor = Dbz.ShenronGreen, contentColor = Color.Black),
                        shape = RoundedCornerShape(10.dp),
                        modifier = Modifier.defaultMinSize(minHeight = 32.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Icon(Icons.Rounded.PlayArrow, null, Modifier.size(16.dp))
                        Spacer(Modifier.width(3.dp))
                        Text(
                            stringResource(if (splitView) R.string.studio_test_in_game else R.string.studio_test_short),
                            fontWeight = FontWeight.ExtraBold,
                            style = MaterialTheme.typography.labelMedium,
                            maxLines = 1,
                        )
                    }
                }

                // Compact 1:1 screens (RG Cube 720x720): dedicated second slim row for [BT3 | BT4 | BTBR] pills with zero truncation!
                if (!splitView && onSelectTargetGame != null && !hideHud) {
                    Row(
                        modifier = Modifier.fillMaxWidth().padding(start = 8.dp, end = 8.dp, bottom = 6.dp),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(6.dp),
                    ) {
                        StudioTargetGamePills(
                            activeGame = vm.game,
                            gameIsoReady = gameIsoReady,
                            compact = true,
                            onPick = { target ->
                                LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TOGGLE)
                                onSelectTargetGame(target)
                                showTargetPickerCard = false
                                notice = ctx.getString(R.string.studio_target_switched, target.id.uppercase())
                            },
                        )
                        Spacer(Modifier.weight(1f))
                        Text(
                            text = if (isStageMode) stageSpec.name else charSpec.name,
                            style = MaterialTheme.typography.labelSmall,
                            fontWeight = FontWeight.Bold,
                            color = Color.White.copy(alpha = 0.88f),
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis,
                        )
                    }
                }
            }
        }

        // 3. FLOATING NOTICE TOAST
        notice?.let { msg ->
            Surface(
                color = Color(0xE6101B30),
                shape = RoundedCornerShape(12.dp),
                border = BorderStroke(1.dp, accentColor.copy(alpha = 0.65f)),
                modifier = Modifier
                    .align(Alignment.TopStart)
                    .padding(
                        top = if (splitView) 66.dp else 104.dp,
                        start = 14.dp,
                        end = if (splitView && !hideHud) 370.dp else 14.dp,
                    ),
            ) {
                Text(
                    text = msg,
                    style = MaterialTheme.typography.labelMedium,
                    color = Color.White,
                    modifier = Modifier.padding(horizontal = 12.dp, vertical = 7.dp),
                )
            }
        }

        // 4. FLOATING CAMERA HUD (- / + / Reset) + Quick Pose/Damaged pills on the open 3D stage
        if (splitView) {
            Column(
                modifier = Modifier
                    .align(Alignment.BottomStart)
                    .padding(start = 14.dp, bottom = 14.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                if (!hideHud && !isStageMode) {
                    Surface(
                        color = Color(0xB80B101D),
                        shape = RoundedCornerShape(12.dp),
                        border = BorderStroke(1.dp, Color.White.copy(alpha = 0.16f)),
                    ) {
                        Row(
                            Modifier.padding(horizontal = 6.dp, vertical = 3.dp),
                            horizontalArrangement = Arrangement.spacedBy(4.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            listOf("Combate" to 0, "Ki" to 1, "Ataque" to 2, "Especial" to 3, "Vitória" to 4).forEach { (poseName, idx) ->
                                FilterChip(
                                    selected = charSpec.previewPose == idx,
                                    onClick = { charSpec = charSpec.copy(previewPose = idx) },
                                    label = { Text(poseName, style = MaterialTheme.typography.labelSmall) },
                                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
                                )
                            }
                            FilterChip(
                                selected = charSpec.battleDamaged,
                                onClick = {
                                    charSpec = charSpec.copy(
                                        battleDamaged = !charSpec.battleDamaged,
                                        damageLevel = if (!charSpec.battleDamaged && charSpec.damageLevel == 0) 2 else charSpec.damageLevel,
                                    )
                                },
                                label = { Text(if (charSpec.battleDamaged) "Dano" else "Normal", style = MaterialTheme.typography.labelSmall) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
                            )
                        }
                    }
                }
                Studio3DCameraHud(isStageMode = isStageMode, accentColor = accentColor)
            }
        } else {
            Studio3DCameraHud(
                isStageMode = isStageMode,
                accentColor = accentColor,
                modifier = Modifier
                    .align(Alignment.BottomStart)
                    .padding(start = 8.dp, bottom = if (hideHud) 10.dp else if (compactDrawerOpen) 292.dp else 58.dp),
            )
        }

        // 5. FLOATING COMPACT CATEGORY DOCK + TRANSLUCENT EDITOR PANEL
        if (!hideHud) {
            val dockListState = rememberLazyListState()
            LaunchedEffect(activeTab, isStageMode) {
                val idx = activeDockTabs.indexOfFirst { it.tabIndex == activeTab }.coerceAtLeast(0)
                dockListState.animateScrollToItem(idx)
            }

            if (splitView) {
                // === RETROID POCKET 5 (1920x1080 16:9): RIGHT FLOATING TRANSLUCENT PANEL (~35% width, ~65% FREE FOR 3D!) ===
                Surface(
                    color = Color(0xDC0B101D),
                    shape = RoundedCornerShape(18.dp),
                    border = BorderStroke(1.dp, accentColor.copy(alpha = 0.45f)),
                    modifier = Modifier
                        .align(Alignment.CenterEnd)
                        .padding(top = 64.dp, bottom = 12.dp, end = 12.dp)
                        .width(348.dp)
                        .fillMaxHeight(),
                ) {
                    Column(Modifier.fillMaxSize().padding(10.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        LazyRow(
                            state = dockListState,
                            horizontalArrangement = Arrangement.spacedBy(6.dp),
                            modifier = Modifier.fillMaxWidth(),
                        ) {
                            itemsIndexed(activeDockTabs) { _, t ->
                                val selected = activeTab == t.tabIndex
                                FilterChip(
                                    selected = selected,
                                    onClick = {
                                        LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TAB)
                                        activeTab = t.tabIndex
                                    },
                                    label = { Text(t.title, style = MaterialTheme.typography.labelSmall, fontWeight = if (selected) FontWeight.Bold else FontWeight.Medium) },
                                    leadingIcon = { Icon(t.icon, null, Modifier.size(14.dp)) },
                                    colors = FilterChipDefaults.filterChipColors(
                                        selectedContainerColor = accentColor,
                                        selectedLabelColor = Color.Black,
                                        selectedLeadingIconColor = Color.Black,
                                    ),
                                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                                )
                            }
                        }

                        Row(
                            Modifier.fillMaxWidth(),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(4.dp),
                        ) {
                            listOf("Parado" to 0, "Defesa" to 1, "Ataca" to 2).forEach { (lbl, m) ->
                                FilterChip(
                                    selected = testDummyMode == m,
                                    onClick = { testDummyMode = m },
                                    label = { Text(lbl, style = MaterialTheme.typography.labelSmall) },
                                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
                                )
                            }
                            Spacer(Modifier.weight(1f))
                            FilterChip(
                                selected = testInfiniteKi,
                                onClick = { testInfiniteKi = !testInfiniteKi },
                                label = { Text("Ki ∞", style = MaterialTheme.typography.labelSmall, fontWeight = FontWeight.Bold) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
                            )
                        }

                        HorizontalDivider(color = Color.White.copy(alpha = 0.12f))

                        Box(Modifier.weight(1f).fillMaxWidth()) {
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
                                onCapture3DPortrait = { snapshotTick++ },
                                onOpenPakImporter = { showPakImporter = true },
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
                                isCharEnabled = { id -> storage.isCharacterEnabled(id) },
                                onToggleCharEnabled = { id, en ->
                                    storage.toggleCharacterEnabled(id, en)
                                    refreshTick++
                                },
                                onDuplicateChar = { spec ->
                                    val dup = storage.duplicateCharacter(spec)
                                    charSpec = dup
                                    refreshTick++
                                    notice = ctx.getString(R.string.zw_mod_duplicated, dup.name)
                                },
                            )
                        }
                    }
                }
            } else {
                // === ANBERNIC RG CUBE (720x720 1:1): COMPACT COLLAPSIBLE BOTTOM DRAWER (TOP HALF FREE FOR 3D!) ===
                Surface(
                    color = Color(0xE20B101D),
                    shape = RoundedCornerShape(topStart = 18.dp, topEnd = 18.dp),
                    border = BorderStroke(1.dp, accentColor.copy(alpha = 0.45f)),
                    modifier = Modifier
                        .align(Alignment.BottomCenter)
                        .fillMaxWidth()
                        .height(if (compactDrawerOpen) 286.dp else 52.dp),
                ) {
                    Column(Modifier.fillMaxSize().padding(horizontal = 10.dp, vertical = 6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            LazyRow(
                                state = dockListState,
                                horizontalArrangement = Arrangement.spacedBy(6.dp),
                                modifier = Modifier.weight(1f),
                            ) {
                                itemsIndexed(activeDockTabs) { _, t ->
                                    val selected = activeTab == t.tabIndex
                                    FilterChip(
                                        selected = selected,
                                        onClick = {
                                            LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.TAB)
                                            activeTab = t.tabIndex
                                            compactDrawerOpen = true
                                        },
                                        label = { Text(t.title, style = MaterialTheme.typography.labelSmall, fontWeight = if (selected) FontWeight.Bold else FontWeight.Medium) },
                                        leadingIcon = { Icon(t.icon, null, Modifier.size(14.dp)) },
                                        colors = FilterChipDefaults.filterChipColors(
                                            selectedContainerColor = accentColor,
                                            selectedLabelColor = Color.Black,
                                            selectedLeadingIconColor = Color.Black,
                                        ),
                                        modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                                    )
                                }
                            }
                            IconButton(
                                onClick = { compactDrawerOpen = !compactDrawerOpen },
                                modifier = Modifier.size(34.dp).gamepadFocusRing(CircleShape),
                            ) {
                                Icon(
                                    imageVector = if (compactDrawerOpen) Icons.Rounded.ExpandMore else Icons.Rounded.ExpandLess,
                                    contentDescription = if (compactDrawerOpen) "Recolher Painel" else "Expandir Painel",
                                    tint = Color.White,
                                )
                            }
                        }

                        if (compactDrawerOpen) {
                            Box(Modifier.weight(1f).fillMaxWidth()) {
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
                                    onCapture3DPortrait = { snapshotTick++ },
                                    onOpenPakImporter = { showPakImporter = true },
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
                                    isCharEnabled = { id -> storage.isCharacterEnabled(id) },
                                    onToggleCharEnabled = { id, en ->
                                        storage.toggleCharacterEnabled(id, en)
                                        refreshTick++
                                    },
                                    onDuplicateChar = { spec ->
                                        val dup = storage.duplicateCharacter(spec)
                                        charSpec = dup
                                        refreshTick++
                                        notice = ctx.getString(R.string.zw_mod_duplicated, dup.name)
                                    },
                                )
                            }
                        }
                    }
                }
            }
        }

        // 5. NATIVE 1-CLICK MODDED PAK / ISO / CHD / AFS IMPORTER PANEL
        if (showPakImporter) {
            ModPakImporterPanel(
                game = vm.game,
                storage = storage,
                splitView = splitView,
                onPreviewPakPath = { path, msg ->
                    isStageMode = false
                    previewTempPakPath = path
                    notice = msg
                },
                onImported = { imported, msg ->
                    previewTempPakPath = ""
                    showPakImporter = false
                    isStageMode = false
                    activeTab = 0
                    imported.lastOrNull()?.let { charSpec = it }
                    refreshTick++
                    notice = msg
                },
                onClose = {
                    previewTempPakPath = ""
                    ModPakImporter.clearStagingCache(ctx, storage.paths)
                    showPakImporter = false
                },
            )
        }

        // 6. FIRST-ENTRY / TARGET GAME PICKER CARD (BT3 | BT4 | BTBR — never BT2)
        if (showTargetPickerCard && !suppressTargetPicker && onSelectTargetGame != null) {
            StudioTargetGamePickerOverlay(
                activeGame = vm.game,
                gameIsoReady = gameIsoReady,
                onSelect = { target ->
                    LauncherAudio.get(ctx).playSfx(LauncherAudio.Sfx.CONFIRM)
                    onSelectTargetGame(target)
                    showTargetPickerCard = false
                    notice = ctx.getString(R.string.studio_target_switched, target.id.uppercase())
                },
                onOpenGameSetup = { target ->
                    showTargetPickerCard = false
                    onOpenGameSetup?.invoke(target)
                },
                onDismiss = {
                    uiPrefs.setStudioGame(vm.game)
                    showTargetPickerCard = false
                },
            )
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
    onCapture3DPortrait: () -> Unit,
    onOpenPakImporter: () -> Unit,
    onPickVoice: (String) -> Unit,
    onPickStagePak: () -> Unit,
    onExportChar: () -> Unit,
    onExportStage: () -> Unit,
    onImportPackage: () -> Unit,
    antiCheatSummary: Triple<Boolean, String, String>,
    onDisableForRanked: () -> Unit,
    isCharEnabled: (String) -> Boolean,
    onToggleCharEnabled: (String, Boolean) -> Unit,
    onDuplicateChar: (StudioCharacterSpec) -> Unit,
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
                onCapture3DPortrait = onCapture3DPortrait,
                onOpenPakImporter = onOpenPakImporter,
                onPickVoice = onPickVoice,
                onPickStagePak = onPickStagePak,
                onExportChar = onExportChar,
                onExportStage = onExportStage,
                onImportPackage = onImportPackage,
                antiCheatSummary = antiCheatSummary,
                onDisableForRanked = onDisableForRanked,
                isCharEnabled = isCharEnabled,
                onToggleCharEnabled = onToggleCharEnabled,
                onDuplicateChar = onDuplicateChar,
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
    onCapture3DPortrait: () -> Unit,
    onOpenPakImporter: () -> Unit,
    onPickVoice: (String) -> Unit,
    onPickStagePak: () -> Unit,
    onExportChar: () -> Unit,
    onExportStage: () -> Unit,
    onImportPackage: () -> Unit,
    antiCheatSummary: Triple<Boolean, String, String>,
    onDisableForRanked: () -> Unit,
    isCharEnabled: (String) -> Boolean,
    onToggleCharEnabled: (String, Boolean) -> Unit,
    onDuplicateChar: (StudioCharacterSpec) -> Unit,
) {
    val baseFighter = StudioCatalog.fighterById(charSpec.baseFighterId)
    Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
        when (activeTab) {
            0 -> {
                // === TAB 0: 100% Z WARRIORS PARITY (IDENTIDADE, 12 PEÇAS + 4 CAMADAS EXTRAS, 8 PROPORÇÕES, CORES & LUZ) ===
                StudioBaseBodyParityPanel(
                    gameName = gameName,
                    charSpec = charSpec,
                    savedChars = savedChars,
                    onCharChange = onCharChange,
                    onNewChar = onNewChar,
                    onDeleteChar = onDeleteChar,
                    onPickPortrait = onPickPortrait,
                    onCapture3DPortrait = onCapture3DPortrait,
                    onOpenPakImporter = onOpenPakImporter,
                )
            }
            1 -> {
                // === TAB 1: 100% Z WARRIORS PARITY (ESTILO & STATS / Z-ITEMS, 8 ANIMAÇÕES, 4 FORMAS & 3 FUSÕES) ===
                StudioCombatStatsParityPanel(
                    charSpec = charSpec,
                    onCharChange = onCharChange,
                )
            }
            2 -> {
                // === TAB 2: 100% Z WARRIORS PARITY (PODERES ESPECIAIS & TECHNIQUE LAB COMPLETO) ===
                StudioPowersTechLabParityPanel(
                    charSpec = charSpec,
                    baseFighter = baseFighter,
                    onCharChange = onCharChange,
                )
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
                        val gameEnum = when (gameName.uppercase()) {
                            "BT4" -> Game.BT4
                            "BTBR" -> Game.BTBR
                            else -> Game.BT3
                        }
                        StudioCatalog.stageBasesFor(gameEnum).forEach { sb ->
                            FilterChip(
                                selected = stageSpec.baseStageId == sb.canonicalId,
                                onClick = { onStageChange(stageSpec.copy(baseStageId = sb.canonicalId)) },
                                label = { Text(sb.displayName) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }
                    }
                    Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedButton(
                            onClick = onPickStagePak,
                            modifier = Modifier.weight(1f).gamepadFocusRing(RoundedCornerShape(10.dp)),
                        ) {
                            Text(
                                if (stageSpec.importedPakPath.isNotBlank()) "Mapa .pak ✓"
                                else "Importar .pak",
                                style = MaterialTheme.typography.labelSmall,
                            )
                        }
                        Button(
                            onClick = onCapture3DPortrait,
                            colors = ButtonDefaults.buttonColors(containerColor = Dbz.KiBlue, contentColor = Color.Black),
                            modifier = Modifier.weight(1f).gamepadFocusRing(RoundedCornerShape(10.dp)),
                        ) {
                            Icon(Icons.Rounded.CameraAlt, null, Modifier.size(16.dp))
                            Spacer(Modifier.width(4.dp))
                            Text("Capturar Miniatura 3D", style = MaterialTheme.typography.labelSmall, fontWeight = FontWeight.Bold)
                        }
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
                    var bgmPlaying by remember { mutableStateOf(false) }
                    val bgmPlayerRef = remember { arrayOfNulls<android.media.MediaPlayer>(1) }
                    val bgmToneRef = remember { arrayOfNulls<Thread>(1) }
                    val bgmStopFlag = remember { java.util.concurrent.atomic.AtomicBoolean(false) }
                    fun stopBgmPreview() {
                        bgmStopFlag.set(true)
                        runCatching { bgmPlayerRef[0]?.stop(); bgmPlayerRef[0]?.release() }
                        bgmPlayerRef[0] = null
                        bgmToneRef[0] = null
                        bgmPlaying = false
                    }
                    androidx.compose.runtime.DisposableEffect(stageSpec.bgmTrack, stageSpec.customBgmPath) {
                        onDispose { stopBgmPreview() }
                    }
                    OutlinedButton(
                        onClick = {
                            if (bgmPlaying) {
                                stopBgmPreview()
                            } else {
                                stopBgmPreview()
                                bgmStopFlag.set(false)
                                bgmPlaying = true
                                val customFile = stageSpec.customBgmPath.takeIf { it.isNotBlank() }?.let { File(it) }
                                if (customFile != null && customFile.isFile) {
                                    runCatching {
                                        val mp = android.media.MediaPlayer().apply {
                                            setDataSource(customFile.absolutePath)
                                            isLooping = true
                                            prepare()
                                            start()
                                        }
                                        bgmPlayerRef[0] = mp
                                    }.onFailure { stopBgmPreview() }
                                } else {
                                    val trackIdx = StudioCatalog.bgmTracks.indexOf(stageSpec.bgmTrack).coerceAtLeast(0)
                                    val t = Thread {
                                        runCatching {
                                            val sr = 22050
                                            val notes = when (trackIdx % 5) {
                                                0 -> doubleArrayOf(220.0, 261.6, 329.6, 392.0, 329.6, 440.0, 392.0, 329.6)
                                                1 -> doubleArrayOf(196.0, 246.9, 293.7, 392.0, 349.2, 293.7, 246.9, 196.0)
                                                2 -> doubleArrayOf(164.8, 196.0, 220.0, 246.9, 261.6, 246.9, 220.0, 196.0)
                                                3 -> doubleArrayOf(293.7, 349.2, 440.0, 523.3, 440.0, 392.0, 349.2, 293.7)
                                                else -> doubleArrayOf(146.8, 174.6, 220.0, 261.6, 220.0, 196.0, 174.6, 146.8)
                                            }
                                            val chunkLen = sr / 4
                                            val minBuf = android.media.AudioTrack.getMinBufferSize(
                                                sr,
                                                android.media.AudioFormat.CHANNEL_OUT_MONO,
                                                android.media.AudioFormat.ENCODING_PCM_16BIT,
                                            ).coerceAtLeast(chunkLen * 2)
                                            val at = android.media.AudioTrack.Builder()
                                                .setAudioAttributes(
                                                    android.media.AudioAttributes.Builder()
                                                        .setUsage(android.media.AudioAttributes.USAGE_MEDIA)
                                                        .setContentType(android.media.AudioAttributes.CONTENT_TYPE_MUSIC)
                                                        .build(),
                                                )
                                                .setAudioFormat(
                                                    android.media.AudioFormat.Builder()
                                                        .setEncoding(android.media.AudioFormat.ENCODING_PCM_16BIT)
                                                        .setSampleRate(sr)
                                                        .setChannelMask(android.media.AudioFormat.CHANNEL_OUT_MONO)
                                                        .build(),
                                                )
                                                .setBufferSizeInBytes(minBuf)
                                                .setTransferMode(android.media.AudioTrack.MODE_STREAM)
                                                .build()
                                            at.play()
                                            val pcm = ShortArray(chunkLen)
                                            var step = 0
                                            while (!bgmStopFlag.get() && step < 32) {
                                                val f = notes[step % notes.size]
                                                for (i in 0 until chunkLen) {
                                                    val env = if (i < 400) i / 400.0 else if (i > chunkLen - 600) (chunkLen - i) / 600.0 else 1.0
                                                    val s = kotlin.math.sin(2.0 * Math.PI * f * i / sr) * 0.55 +
                                                        kotlin.math.sin(2.0 * Math.PI * (f * 0.5) * i / sr) * 0.30
                                                    pcm[i] = (s * env * 6500.0).toInt().coerceIn(-32767, 32767).toShort()
                                                }
                                                at.write(pcm, 0, pcm.size)
                                                step++
                                            }
                                            at.stop()
                                            at.release()
                                        }
                                        bgmPlaying = false
                                    }.apply { isDaemon = true; start() }
                                    bgmToneRef[0] = t
                                }
                            }
                        },
                        modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Icon(Icons.Rounded.PlayArrow, null, Modifier.size(16.dp))
                        Spacer(Modifier.width(6.dp))
                        Text(if (bgmPlaying) "⏹ Parar Prévia BGM (${stageSpec.bgmTrack})" else "▶ Ouvir Prévia BGM (${stageSpec.bgmTrack})")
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
                // === TAB 6: GERENCIADOR DE MODS + PACOTES PORTÁTEIS (.drmod / .zip) + ANTI-CHEAT ===
                StudioModManagerCard(
                    gameName = gameName,
                    savedChars = savedChars,
                    activeCharId = charSpec.id,
                    isEnabled = isCharEnabled,
                    onSelect = onCharChange,
                    onToggleEnabled = onToggleCharEnabled,
                    onDuplicate = onDuplicateChar,
                    onDelete = onDeleteChar,
                )
                SectionCard("Exportar e Importar Pacotes (.drmod / .zip)", Icons.Rounded.Inventory2, accent = Dbz.SaiyanGold) {
                    Text(
                        "Pacotes usam identificadores canônicos compatíveis entre BT3, BT4 e BTBR (com fallback automático caso um poder exclusivo seja aberto no BT3 puro).",
                        style = MaterialTheme.typography.bodySmall,
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Button(
                            onClick = onOpenPakImporter,
                            colors = ButtonDefaults.buttonColors(containerColor = Dbz.SaiyanGold, contentColor = Color.Black),
                            modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(12.dp)),
                        ) {
                            Icon(Icons.Rounded.Download, null, Modifier.size(16.dp))
                            Spacer(Modifier.width(6.dp))
                            Text(stringResource(R.string.studio_import_pak_btn), fontWeight = FontWeight.Black)
                        }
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

@Composable
private fun StudioTargetGamePills(
    activeGame: Game,
    gameIsoReady: Map<Game, Boolean>,
    compact: Boolean,
    onPick: (Game) -> Unit,
) {
    Surface(
        color = Color(0x40050A14),
        shape = RoundedCornerShape(10.dp),
        border = BorderStroke(1.dp, Color.White.copy(alpha = 0.16f)),
    ) {
        Row(
            Modifier.padding(horizontal = 3.dp, vertical = 3.dp),
            horizontalArrangement = Arrangement.spacedBy(3.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            STUDIO_TARGET_GAMES.forEach { g ->
                val selected = activeGame == g
                val ready = gameIsoReady[g] == true
                val accent = when (g) {
                    Game.BT3 -> Dbz.SaiyanGold
                    Game.BT4 -> Dbz.KiBlue
                    else -> Dbz.ShenronGreen
                }
                Row(
                    modifier = Modifier
                        .clip(RoundedCornerShape(8.dp))
                        .background(if (selected) accent else Color.Transparent)
                        .clickable { onPick(g) }
                        .gamepadFocusRing(RoundedCornerShape(8.dp))
                        .padding(horizontal = if (compact) 7.dp else 8.dp, vertical = 4.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(4.dp),
                ) {
                    Box(
                        Modifier
                            .size(6.dp)
                            .clip(CircleShape)
                            .background(
                                when {
                                    ready && selected -> Color(0xFF0A2E14)
                                    ready -> Dbz.ShenronGreen
                                    selected -> Color(0xFF5A2A00)
                                    else -> Color(0xFFFFB020)
                                },
                            ),
                    )
                    Text(
                        text = g.id.uppercase(),
                        color = if (selected) Color.Black else Color.White.copy(alpha = 0.88f),
                        fontSize = if (compact) 10.sp else 11.sp,
                        fontWeight = FontWeight.Black,
                        maxLines = 1,
                    )
                }
            }
        }
    }
}

@Composable
private fun StudioTargetGamePickerOverlay(
    activeGame: Game,
    gameIsoReady: Map<Game, Boolean>,
    onSelect: (Game) -> Unit,
    onOpenGameSetup: (Game) -> Unit,
    onDismiss: () -> Unit,
) {
    var picked by remember { mutableStateOf(if (activeGame == Game.BT2) Game.BT3 else activeGame) }
    val pickedReady = gameIsoReady[picked] == true

    Box(
        Modifier
            .fillMaxSize()
            .background(Color(0xB8050812))
            .clickable(onClick = {}),
        contentAlignment = Alignment.Center,
    ) {
        Surface(
            color = Color(0xF510172B),
            shape = RoundedCornerShape(20.dp),
            border = BorderStroke(1.5.dp, Dbz.SaiyanGold.copy(alpha = 0.55f)),
            modifier = Modifier
                .fillMaxWidth(0.92f)
                .padding(12.dp),
        ) {
            Column(
                Modifier
                    .verticalScroll(rememberScrollState())
                    .padding(18.dp),
                verticalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                Text(
                    text = stringResource(R.string.studio_target_pick_title),
                    style = MaterialTheme.typography.titleMedium,
                    fontWeight = FontWeight.Black,
                    color = Dbz.SaiyanGold,
                )
                Text(
                    text = stringResource(R.string.studio_target_pick_subtitle),
                    style = MaterialTheme.typography.bodySmall,
                    color = Color(0xFFD2D8EA),
                )

                Row(
                    Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                ) {
                    STUDIO_TARGET_GAMES.forEach { g ->
                        val sel = picked == g
                        val ready = gameIsoReady[g] == true
                        val accent = when (g) {
                            Game.BT3 -> Dbz.SaiyanGold
                            Game.BT4 -> Dbz.KiBlue
                            else -> Dbz.ShenronGreen
                        }
                        Surface(
                            color = if (sel) accent.copy(alpha = 0.22f) else Color(0xFF172038),
                            shape = RoundedCornerShape(14.dp),
                            border = BorderStroke(if (sel) 2.dp else 1.dp, if (sel) accent else Color.White.copy(alpha = 0.16f)),
                            modifier = Modifier
                                .weight(1f)
                                .clickable { picked = g }
                                .gamepadFocusRing(RoundedCornerShape(14.dp)),
                        ) {
                            Column(
                                Modifier.padding(horizontal = 10.dp, vertical = 12.dp),
                                horizontalAlignment = Alignment.CenterHorizontally,
                                verticalArrangement = Arrangement.spacedBy(6.dp),
                            ) {
                                Text(
                                    text = g.id.uppercase(),
                                    style = MaterialTheme.typography.titleMedium,
                                    fontWeight = FontWeight.Black,
                                    color = if (sel) accent else Color.White,
                                )
                                Row(
                                    verticalAlignment = Alignment.CenterVertically,
                                    horizontalArrangement = Arrangement.spacedBy(4.dp),
                                ) {
                                    Box(
                                        Modifier
                                            .size(7.dp)
                                            .clip(CircleShape)
                                            .background(if (ready) Dbz.ShenronGreen else Color(0xFFFFB020)),
                                    )
                                    Text(
                                        text = stringResource(if (ready) R.string.studio_target_iso_ready else R.string.studio_target_iso_missing),
                                        style = MaterialTheme.typography.labelSmall,
                                        color = if (ready) Dbz.ShenronGreen else Color(0xFFFFCA66),
                                        maxLines = 2,
                                    )
                                }
                            }
                        }
                    }
                }

                if (!pickedReady) {
                    Surface(
                        color = Color(0x33FFB020),
                        shape = RoundedCornerShape(12.dp),
                        border = BorderStroke(1.dp, Color(0x88FFB020)),
                    ) {
                        Row(
                            Modifier.fillMaxWidth().padding(10.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(8.dp),
                        ) {
                            Icon(Icons.Rounded.Warning, null, tint = Color(0xFFFFCA66), modifier = Modifier.size(18.dp))
                            Text(
                                text = stringResource(R.string.studio_target_iso_missing_hint, picked.id.uppercase()),
                                style = MaterialTheme.typography.bodySmall,
                                color = Color(0xFFFFE5B4),
                                modifier = Modifier.weight(1f),
                            )
                        }
                    }
                }

                Row(
                    Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    if (!pickedReady) {
                        OutlinedButton(
                            onClick = { onOpenGameSetup(picked) },
                            modifier = Modifier.weight(1f).gamepadFocusRing(RoundedCornerShape(10.dp)),
                        ) {
                            Text(stringResource(R.string.studio_target_open_game_setup, picked.id.uppercase()), maxLines = 1)
                        }
                    }
                    Button(
                        onClick = { onSelect(picked) },
                        colors = ButtonDefaults.buttonColors(containerColor = Dbz.SaiyanGold, contentColor = Color.Black),
                        modifier = Modifier.weight(1f).gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Text(
                            stringResource(if (pickedReady) R.string.studio_target_continue_anyway else R.string.studio_target_continue_anyway),
                            fontWeight = FontWeight.Black,
                            maxLines = 1,
                        )
                    }
                }
            }
        }
    }
}

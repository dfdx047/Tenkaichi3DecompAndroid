package com.dfdx047.dragonrage.data

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.Uri
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONObject
import java.io.File
import java.io.FileOutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipInputStream
import java.util.zip.ZipOutputStream

/**
 * Persistence & Native Engine Bridge for the DragonRage Creation Studio (BT3, BT4, BTBR).
 * - Characters compile to `mods/<slug>/warrior.txt` + `mod.txt` + `studio.json` + alpha-preserving PNG portraits
 *   (`portrait_src.png`, `hd_0.png`, `hud_photo.raw`, `hud_photo_hd.raw`) + optional custom `.wav`/`.ogg` voice triggers.
 * - Stages compile to `stages/<slug>.pak` (valid PS2 stage container cloned from base or imported) +
 *   `stages/<slug>.studio.json` (sky/lighting/weather/BGM/spawn/bounds metadata consumed by native engines).
 * - Portable `.drmod` / `.zip` round-trip packages work across BT3, BT4, and BTBR via canonical IDs.
 * - NEVER overwrites original roster characters or original disc stages.
 */
class StudioStorage(private val context: Context, val game: Game) {

    val paths = GamePaths(context, game)
    val addonManager = AddonManager(context, paths)

    val exportsDir: File get() = File(paths.root, "studio_exports").also { it.mkdirs() }
    val stagesDir: File get() = paths.stages.also { it.mkdirs() }

    fun listCharacters(): List<StudioCharacterSpec> {
        val dir = paths.mods
        if (!dir.isDirectory) return emptyList()
        return dir.listFiles { f -> f.isDirectory && File(f, "studio.json").isFile }
            .orEmpty()
            .mapNotNull { folder ->
                runCatching {
                    val obj = JSONObject(File(folder, "studio.json").readText())
                    val spec = StudioCharacterSpec.fromJson(obj)
                    spec.copy(
                        id = folder.name,
                        portraitPath = File(folder, "portrait_src.png").takeIf { it.isFile }?.absolutePath ?: spec.portraitPath,
                    )
                }.getOrNull()
            }
            .sortedBy { it.name.lowercase() }
    }

    fun listStages(): List<StudioStageSpec> {
        val dir = stagesDir
        if (!dir.isDirectory) return emptyList()
        return dir.listFiles { f -> f.isFile && f.name.endsWith(".studio.json") }
            .orEmpty()
            .mapNotNull { f ->
                runCatching {
                    val obj = JSONObject(f.readText())
                    val slug = f.name.removeSuffix(".studio.json")
                    StudioStageSpec.fromJson(obj).copy(id = slug)
                }.getOrNull()
            }
            .sortedBy { it.name.lowercase() }
    }

    /**
     * Saves a Studio Character as an Addon in `mods/<slug>/` generating a valid `warrior.txt`
     * with full Technique Lab (`lab_blast*`), custom beam/aura colors, battle-damaged level,
     * combo style/stance/finishers, voice mix/custom audio, animation keyframes, and PNG portrait.
     */
    fun saveCharacter(spec: StudioCharacterSpec, portraitBitmap: Bitmap? = null): StudioCharacterSpec {
        paths.mods.mkdirs()
        val slug = spec.id.takeIf { it.isNotBlank() } ?: uniqueSlug(paths.mods, "st_${spec.name}")
        val dir = File(paths.mods, slug).apply { mkdirs() }

        val base = StudioCatalog.fighterById(spec.baseFighterId)
        val body = StudioCatalog.fighterById(spec.bodyFighterId)
        val stance = StudioCatalog.fighterById(spec.stanceId)
        val style = StudioCatalog.fighterById(spec.combatStyleId)
        val finishers = StudioCatalog.fighterById(spec.finishersId)
        val voiceBase = StudioCatalog.fighterById(spec.voiceBaseId)

        // Structural compatibility guard (never allow Giant-only moves on non-giant fighters)
        val b1a = safePower(base, spec.blast1AId, "b1_wild_sense")
        val b1b = safePower(base, spec.blast1BId, "b1_kaioken")
        val b2a = safePower(base, spec.blast2AId, "b2_kamehameha")
        val b2b = safePower(base, spec.blast2BId, "b2_meteor_smash")
        val ult = safePower(base, spec.ultimateId, "ult_spirit_bomb")

        val dmgMul = spec.damageMultiplierPct.coerceIn(50, 300) / 100.0
        val b2aDmg = (b2a.defaultDamage * dmgMul).toInt().coerceIn(500, 35000)
        val b2bDmg = (b2b.defaultDamage * dmgMul).toInt().coerceIn(500, 35000)
        val ultDmg = (ult.defaultDamage * dmgMul).toInt().coerceIn(1000, 45000)
        // PS2 Ki units: 20,000 per Ki bar
        val b2aCost = spec.blast2AKiBars.coerceIn(1, 5) * 20000
        val b2bCost = spec.blast2BKiBars.coerceIn(1, 5) * 20000
        val ultCost = spec.ultimateKiBars.coerceIn(1, 5) * 20000
        val b1Stocks = spec.blast1Stocks.coerceIn(1, 5)
        val fxScale = spec.effectScalePct.coerceIn(60, 200)
        val dmgMode = if (spec.battleDamaged) spec.damageLevel.coerceIn(1, 3) else 0

        val lines = mutableListOf(
            "name=${spec.name.trim().ifEmpty { slug }}",
            "title=Studio Addon",
            "body=${body.bt3Id}",
            "moves=${base.bt3Id}",
            "stance=${stance.bt3Id}",
            "style=${style.bt3Id}",
            "finishers=${finishers.bt3Id}",
            "voice=${voiceBase.bt3Id}",
            "bodyscale=${spec.bodyScale.coerceIn(50, 200)}",
            "aura=${spec.auraColorHex.removePrefix("#")}",
            "damage=$dmgMode",
            "blast1_1=${b1a.sourceFighterId}:${b1a.sourceSlotIndex + 1}",
            "blast1_2=${b1b.sourceFighterId}:${b1b.sourceSlotIndex + 1}",
            "blast2_1=${b2a.sourceFighterId}:${b2a.sourceSlotIndex + 1}",
            "blast2_2=${b2b.sourceFighterId}:${b2b.sourceSlotIndex + 1}",
            "ultimate=${ult.sourceFighterId}:3",
            "blast2_1name=${b2a.name}",
            "blast2_2name=${b2b.name}",
            "ultimatename=${ult.name}",
            "blast2_1colour=${spec.blast2AColorHex.removePrefix("#")}",
            "blast2_2colour=${spec.blast2BColorHex.removePrefix("#")}",
            "ultimatecolour=${spec.ultimateColorHex.removePrefix("#")}",
            "lab_blast1_1=1:$b1Stocks",
            "lab_blast1_2=1:$b1Stocks",
            "lab_blast2_1=0:$b2aDmg,1:$b2aCost,4:$fxScale",
            "lab_blast2_2=0:$b2bDmg,1:$b2bCost,4:$fxScale",
            "lab_ultimate=0:$ultDmg,1:$ultCost,4:$fxScale",
            "studio_addon=1",
        )
        if (spec.hairFighterId.isNotBlank()) {
            val hair = StudioCatalog.fighterById(spec.hairFighterId)
            lines += "hair=${hair.bt3Id}"
        }
        if (spec.importedBodyPak.isNotBlank()) {
            lines += "studio_body_pak=${spec.importedBodyPak}"
        }
        if (spec.hairColorHex.isNotBlank()) {
            val h = spec.hairColorHex.removePrefix("#").trim().takeLast(6)
            if (h.length == 6) lines += "studio_hair_rgb=$h"
        }
        if (spec.outfitColorHex.isNotBlank()) {
            val h = spec.outfitColorHex.removePrefix("#").trim().takeLast(6)
            if (h.length == 6) lines += "studio_outfit_rgb=$h"
        }
        if (spec.accentColorHex.isNotBlank()) {
            val h = spec.accentColorHex.removePrefix("#").trim().takeLast(6)
            if (h.length == 6) lines += "studio_accent_rgb=$h"
        }
        spec.transformForms.take(4).forEachIndexed { idx, fId ->
            val target = StudioCatalog.fighterById(fId)
            lines += "form${idx + 1}=1,0,${target.bt3Id}"
        }
        File(dir, "warrior.txt").writeText(lines.joinToString("\n", postfix = "\n"))

        // Copy portrait bitmap if supplied, or preserve existing portrait_src.png
        if (portraitBitmap != null) {
            addonManager.writePortraitFromBitmap(dir, portraitBitmap)
        } else if (spec.portraitPath.isNotBlank()) {
            val srcFile = File(spec.portraitPath)
            val dstFile = File(dir, "portrait_src.png")
            if (srcFile.isFile && srcFile.canonicalPath != dstFile.canonicalPath) {
                val bmp = BitmapFactory.decodeFile(srcFile.absolutePath)
                if (bmp != null) {
                    addonManager.writePortraitFromBitmap(dir, bmp)
                    bmp.recycle()
                }
            }
        }

        // Write mod.txt in exact plat_mods.c Addon format (mode=new + template=<bt3Id> + white/yellow + enabled.txt!)
        val displayName = spec.name.trim().ifEmpty { slug }
        val modTxt = File(dir, "mod.txt")
        val modProps = LinkedHashMap(AddonManager.readKeyValues(modTxt))
        modProps["mode"] = "new"
        modProps["template"] = base.bt3Id.toString()
        modProps["white"] = displayName
        modProps["yellow"] = "Studio Addon"
        modProps["name"] = displayName
        modProps["on"] = "1"
        modProps["addon"] = "1"
        modProps["studio"] = "1"
        if (File(dir, "portrait_src.png").isFile) {
            modProps["artsrc"] = "portrait_src.png"
            modProps["art"] = "0,0,100,100"
        }
        AddonManager.writeKeyValues(modTxt, modProps)
        syncEnabledTxt(slug, enable = true)

        // Write studio_voice.txt & studio_anim.txt sidecars for C-side Studio hooks (BT3, BT4, BTBR)
        writeVoiceSidecar(dir, spec)
        writeAnimSidecar(dir, spec)

        // Save canonical studio.json
        val savedSpec = spec.copy(
            id = slug,
            portraitPath = File(dir, "portrait_src.png").takeIf { it.isFile }?.absolutePath ?: spec.portraitPath,
        )
        File(dir, "studio.json").writeText(savedSpec.toJson().toString(2))
        // Clean stale compiled .pak/.cdbt files (preserving imported_body.pak!) so changing base moveset never leaves orphaned character files
        dir.listFiles { f ->
            f.isFile &&
                (f.name.endsWith(".pak") || f.name.endsWith(".cdbt")) &&
                !f.name.equals("imported_body.pak", ignoreCase = true)
        }?.forEach { it.delete() }
        File(dir, ".warrior_built").delete()
        return savedSpec
    }

    /**
     * Saves a Studio Stage Addon into `stages/` without overwriting any original stage.
     * Writes `<slug>.studio.json` + `<slug>.studio.txt` (read by native stage loader) + valid `.pak` if imported or cloned.
     */
    fun saveStage(spec: StudioStageSpec): StudioStageSpec {
        stagesDir.mkdirs()
        val slug = spec.id.takeIf { it.isNotBlank() } ?: uniqueStageSlug(spec.name)
        val saved = spec.copy(id = slug)
        File(stagesDir, "$slug.studio.json").writeText(saved.toJson().toString(2))

        val base = StudioCatalog.stageBaseById(saved.baseStageId)
        val sidecar = listOf(
            "name=${saved.name.trim().ifEmpty { slug }}",
            "base_id=${base.canonicalId}",
            "base_index=${base.discStageIndex}",
            "sky=${saved.skyPreset}",
            "lighting=${saved.lightingHex.removePrefix("#")}",
            "weather=${saved.weatherPreset}",
            "bgm=${saved.bgmTrack}",
            "custom_bgm=${saved.customBgmPath}",
            "spawn_pct=${saved.spawnDistancePct.coerceIn(60, 160)}",
            "bounds_pct=${saved.arenaBoundsPct.coerceIn(70, 180)}",
        )
        File(stagesDir, "$slug.studio.txt").writeText(sidecar.joinToString("\n", postfix = "\n"))

        // If user imported a custom .pak/.unk stage file, copy it into stages/<slug>.unk so plat_stages.c mounts it directly!
        val unkDst = File(stagesDir, "$slug.unk")
        if (saved.importedPakPath.isNotBlank()) {
            val src = File(saved.importedPakPath)
            if (src.isFile && src.canonicalPath != unkDst.canonicalPath) {
                src.copyTo(unkDst, overwrite = true)
            }
        }
        // Render a crisp 320x180 preview thumbnail for Stage Select (BT3, BT4, BTBR)
        renderStagePreviewPng(saved, File(stagesDir, "$slug.png"))
        return saved
    }

    private fun renderStagePreviewPng(spec: StudioStageSpec, dest: File) {
        runCatching {
            val bmp = Bitmap.createBitmap(320, 180, Bitmap.Config.ARGB_8888)
            val canvas = android.graphics.Canvas(bmp)
            val light = runCatching { android.graphics.Color.parseColor(spec.lightingHex) }.getOrDefault(0xFFFFD54F.toInt())
            val bgPaint = android.graphics.Paint().apply {
                shader = android.graphics.LinearGradient(
                    0f, 0f, 0f, 180f,
                    intArrayOf(light, 0xFF131B2E.toInt(), 0xFF0A0F1A.toInt()),
                    floatArrayOf(0f, 0.55f, 1f),
                    android.graphics.Shader.TileMode.CLAMP,
                )
            }
            canvas.drawRect(0f, 0f, 320f, 180f, bgPaint)
            val textPaint = android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG).apply {
                color = android.graphics.Color.WHITE
                textSize = 22f
                isFakeBoldText = true
                textAlign = android.graphics.Paint.Align.CENTER
            }
            canvas.drawText(spec.name.take(24), 160f, 92f, textPaint)
            val subPaint = android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG).apply {
                color = light
                textSize = 14f
                textAlign = android.graphics.Paint.Align.CENTER
            }
            canvas.drawText("${spec.skyPreset} · ${spec.weatherPreset} (${spec.arenaBoundsPct}%)", 160f, 120f, subPaint)
            FileOutputStream(dest).use { out -> bmp.compress(Bitmap.CompressFormat.PNG, 95, out) }
            bmp.recycle()
        }
    }

    fun deleteCharacter(id: String) {
        if (id.isBlank()) return
        syncEnabledTxt(id, enable = false)
        File(paths.mods, id).deleteRecursively()
    }

    fun deleteStage(id: String) {
        if (id.isBlank()) return
        File(stagesDir, "$id.studio.json").delete()
        File(stagesDir, "$id.studio.txt").delete()
        File(stagesDir, "$id.pak").delete()
        File(stagesDir, "$id.png").delete()
    }

    /** Exports a Studio Character into a portable multi-game `.drmod` (.zip) package. */
    fun exportCharacterPackage(spec: StudioCharacterSpec): File {
        val ensured = saveCharacter(spec)
        val dir = File(paths.mods, ensured.id)
        val out = File(exportsDir, "${ensured.id}.drmod")
        addonManager.exportDrMod(dir, out)
        return out
    }

    /** Exports a Studio Stage into a portable multi-game `.drmod` (.zip) package. */
    fun exportStagePackage(spec: StudioStageSpec): File {
        val ensured = saveStage(spec)
        val out = File(exportsDir, "stage_${ensured.id}.drmod")
        ZipOutputStream(FileOutputStream(out)).use { zos ->
            listOf("${ensured.id}.studio.json", "${ensured.id}.studio.txt", "${ensured.id}.unk", "${ensured.id}.pak", "${ensured.id}.png")
                .distinct()
                .map { File(stagesDir, it) }
                .filter { it.isFile }
                .forEach { file ->
                    zos.putNextEntry(ZipEntry(file.name))
                    file.inputStream().use { it.copyTo(zos) }
                    zos.closeEntry()
                }
        }
        return out
    }

    /** Imports a portable `.drmod` / `.zip` Studio package (character or stage) into this game's isolated Addon storage. */
    suspend fun importPackageFromFile(pkgFile: File): String = withContext(Dispatchers.IO) {
        val tmpDir = File(paths.root, "studio_import_tmp_${System.currentTimeMillis()}").apply { mkdirs() }
        try {
            ZipInputStream(pkgFile.inputStream()).use { zis ->
                var entry = zis.nextEntry
                while (entry != null) {
                    if (!entry.isDirectory && !entry.name.contains("..")) {
                        val dest = File(tmpDir, entry.name)
                        dest.parentFile?.mkdirs()
                        FileOutputStream(dest).use { out -> zis.copyTo(out) }
                    }
                    zis.closeEntry()
                    entry = zis.nextEntry
                }
            }
            val charJson = tmpDir.walkTopDown().firstOrNull { it.isFile && it.name == "studio.json" }
            if (charJson != null) {
                val srcRoot = charJson.parentFile!!
                val spec = StudioCharacterSpec.fromJson(JSONObject(charJson.readText()))
                val slug = spec.id.takeIf { it.isNotBlank() && !File(paths.mods, it).exists() }
                    ?: uniqueSlug(paths.mods, "st_${spec.name}")
                val dstDir = File(paths.mods, slug).apply { mkdirs() }
                srcRoot.walkTopDown().filter { it.isFile && it.name != ".warrior_built" }.forEach { f ->
                    val rel = f.relativeTo(srcRoot).path
                    val out = File(dstDir, rel)
                    out.parentFile?.mkdirs()
                    f.copyTo(out, overwrite = true)
                }
                val saved = saveCharacter(spec.copy(id = slug))
                return@withContext "Personagem Addon importado: ${saved.name} (${game.id.uppercase()})"
            }
            val stageJson = tmpDir.walkTopDown().firstOrNull { it.isFile && it.name.endsWith(".studio.json") }
            if (stageJson != null) {
                val spec = StudioStageSpec.fromJson(JSONObject(stageJson.readText()))
                val slug = spec.id.takeIf { it.isNotBlank() && !File(stagesDir, "$it.studio.json").exists() }
                    ?: uniqueStageSlug(spec.name)
                val pakInTmp = tmpDir.walkTopDown().firstOrNull { it.isFile && it.name.endsWith(".pak") }
                val finalSpec = if (pakInTmp != null) {
                    val dstPak = File(stagesDir, "$slug.pak")
                    pakInTmp.copyTo(dstPak, overwrite = true)
                    spec.copy(id = slug, importedPakPath = dstPak.absolutePath)
                } else {
                    spec.copy(id = slug)
                }
                val saved = saveStage(finalSpec)
                return@withContext "Mapa Addon importado: ${saved.name} (${game.id.uppercase()})"
            }
            throw IllegalArgumentException("Pacote .drmod não contém studio.json nem .studio.json válido.")
        } finally {
            tmpDir.deleteRecursively()
        }
    }

    suspend fun importPackageFromUri(uri: Uri): String = withContext(Dispatchers.IO) {
        val tmpPkg = File(exportsDir, "import_${System.currentTimeMillis()}.drmod")
        try {
            context.contentResolver.openInputStream(uri)?.use { inp ->
                FileOutputStream(tmpPkg).use { out -> inp.copyTo(out) }
            } ?: throw IllegalArgumentException("Não foi possível abrir o arquivo selecionado.")
            importPackageFromFile(tmpPkg)
        } finally {
            tmpPkg.delete()
        }
    }

    /** Computes deterministic Anti-Cheat status & package hash for Online Ranked vs Private Custom Room verification. */
    fun antiCheatSummary(): Triple<Boolean, String, String> {
        val activeChars = listCharacters().filter { c ->
            val props = AddonManager.readKeyValues(File(File(paths.mods, c.id), "mod.txt"))
            props["on"]?.trim() != "0"
        }
        val activeStages = listStages()
        val clean = activeChars.isEmpty() && activeStages.isEmpty()
        var h = -0x340d631b7bdddcdbL // FNV-1a 64-bit offset basis
        activeChars.forEach { c ->
            val f = File(File(paths.mods, c.id), "warrior.txt")
            if (f.isFile) f.readBytes().forEach { b -> h = (h xor (b.toLong() and 0xFF)) * 0x100000001b3L }
        }
        activeStages.forEach { s ->
            val f = File(stagesDir, "${s.id}.studio.txt")
            if (f.isFile) f.readBytes().forEach { b -> h = (h xor (b.toLong() and 0xFF)) * 0x100000001b3L }
        }
        val hex = if (clean) "ORIGINAL" else "%08X".format((h ushr 32) and 0xFFFFFFFFL)
        val desc = if (clean) {
            "Limpo para Online Ranked e Público Padrão (0 Addons ativos)."
        } else {
            "BLOQUEADO no Online Ranked/Público: ${activeChars.size} personagem(ns) e ${activeStages.size} mapa(s) Addon ativos (Hash $hex). Liberado em Salas Privadas com 'Permitir Custom (Sem ELO)'."
        }
        return Triple(clean, hex, desc)
    }

    /** Temporarily disables all Studio Character Addons (sets mod.txt on=0 & removes from enabled.txt) for clean Ranked play. */
    fun disableAllCharsForRanked(): Int {
        var count = 0
        listCharacters().forEach { c ->
            val modTxt = File(File(paths.mods, c.id), "mod.txt")
            val props = LinkedHashMap(AddonManager.readKeyValues(modTxt))
            if (props["on"] != "0") {
                props["on"] = "0"
                AddonManager.writeKeyValues(modTxt, props)
                count++
            }
            syncEnabledTxt(c.id, enable = false)
        }
        return count
    }

    /** Keeps `<gameData>/mods/enabled.txt` and `roster.txt` atomically synchronized with zero duplicates! */
    fun syncEnabledTxt(slug: String, enable: Boolean) {
        paths.mods.mkdirs()
        for (fileName in listOf("enabled.txt", "roster.txt")) {
            val targetFile = File(paths.mods, fileName)
            val existing = if (targetFile.isFile) {
                targetFile.readLines().map { it.trim() }.filter { it.isNotEmpty() }.toMutableList()
            } else {
                mutableListOf()
            }
            existing.removeAll { it == slug }
            if (enable) {
                existing.add(slug)
            }
            // Remove stale entries whose folder no longer exists, deduplicating cleanly
            val cleaned = existing.filter { File(paths.mods, it).isDirectory }.distinct()
            val tmp = File(paths.mods, "$fileName.tmp")
            tmp.writeText(if (cleaned.isEmpty()) "" else cleaned.joinToString("\n", postfix = "\n"))
            if (!tmp.renameTo(targetFile)) {
                tmp.copyTo(targetFile, overwrite = true)
                tmp.delete()
            }
        }
    }

    /** Repairs any older Studio Addon folders missing mode=new / template= / enabled.txt registration. */
    fun repairAllStudioMods() {
        listCharacters().forEach { spec ->
            runCatching {
                val dir = File(paths.mods, spec.id)
                val props = AddonManager.readKeyValues(File(dir, "mod.txt"))
                val enabled = props["on"]?.trim() != "0"
                if (props["mode"] != "new" || props["template"].isNullOrBlank()) {
                    saveCharacter(spec)
                    if (!enabled) {
                        val m = LinkedHashMap(AddonManager.readKeyValues(File(dir, "mod.txt")))
                        m["on"] = "0"
                        AddonManager.writeKeyValues(File(dir, "mod.txt"), m)
                        syncEnabledTxt(spec.id, enable = false)
                    }
                } else if (enabled) {
                    syncEnabledTxt(spec.id, enable = true)
                }
            }
        }
    }

    /** Writes a 1-tap "Testar no Jogo" launch request consumed by the native engine & GameActivity. */
    fun writeQuickTestRequest(characterId: String?, stageId: String?, dummyMode: Int, infiniteKi: Boolean) {
        val f = File(paths.root, "studio_test_request.txt")
        f.writeText(
            buildString {
                appendLine("active=1")
                appendLine("char_id=${characterId.orEmpty()}")
                appendLine("stage_id=${stageId.orEmpty()}")
                appendLine("dummy_mode=$dummyMode") // 0 parado, 1 defendendo, 2 atacando
                appendLine("infinite_ki=${if (infiniteKi) 1 else 0}")
            },
        )
    }

    private fun safePower(base: StudioFighterBase, powerId: String, fallbackId: String): StudioPowerOption {
        val p = StudioCatalog.powerById(powerId)
        return if (StudioCatalog.isPowerCompatible(base, p)) p else StudioCatalog.powerById(fallbackId)
    }

    private fun writeVoiceSidecar(dir: File, spec: StudioCharacterSpec) {
        val lines = mutableListOf(
            "voice_base=${spec.voiceBaseId}",
            "voice_shout=${spec.voiceShoutId}",
            "addon_only=1", // Mandatory BTBR safety: NEVER intercept native Beta 5 costumes 0..9
        )
        if (spec.customVoiceBlast1.isNotBlank()) lines += "wav_blast1=${spec.customVoiceBlast1}"
        if (spec.customVoiceBlast2.isNotBlank()) lines += "wav_blast2=${spec.customVoiceBlast2}"
        if (spec.customVoiceUltimate.isNotBlank()) lines += "wav_ultimate=${spec.customVoiceUltimate}"
        if (spec.customVoiceIntro.isNotBlank()) lines += "wav_intro=${spec.customVoiceIntro}"
        if (spec.customVoiceVictory.isNotBlank()) lines += "wav_victory=${spec.customVoiceVictory}"
        File(dir, "studio_voice.txt").writeText(lines.joinToString("\n", postfix = "\n"))
    }

    private fun writeAnimSidecar(dir: File, spec: StudioCharacterSpec) {
        val lines = mutableListOf<String>()
        if (spec.importedAnimPath.isNotBlank()) lines += "anim_file=${spec.importedAnimPath}"
        spec.keyframes.forEachIndexed { i, kf ->
            lines += "kf_${i}=${kf.bindTarget},${kf.startFrame},${kf.impactFrame},${kf.projectileFrame},${kf.soundFrame},${kf.label}"
        }
        File(dir, "studio_anim.txt").writeText(lines.joinToString("\n", postfix = "\n"))
    }

    private fun uniqueSlug(parent: File, raw: String): String {
        val base = raw.lowercase().replace(Regex("""[^a-z0-9]+"""), "_").trim('_').take(32).ifEmpty { "studio_char" }
        var c = base
        var n = 2
        while (File(parent, c).exists()) c = "${base}_${n++}"
        return c
    }

    private fun uniqueStageSlug(raw: String): String {
        val base = raw.lowercase().replace(Regex("""[^a-z0-9]+"""), "_").trim('_').take(32).ifEmpty { "studio_stage" }
        var c = base
        var n = 2
        while (File(stagesDir, "$c.studio.json").exists()) c = "${base}_${n++}"
        return c
    }
}

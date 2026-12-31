// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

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
        return dir.listFiles { f ->
            f.isDirectory && (File(f, "studio.json").isFile || File(f, "warrior.txt").isFile)
        }
            .orEmpty()
            .mapNotNull { folder ->
                runCatching {
                    val studioFile = File(folder, "studio.json")
                    val base = if (studioFile.isFile) {
                        val parsed = StudioCharacterSpec.fromJson(JSONObject(studioFile.readText()))
                        // Also refresh preserved native Z Warriors lines if warrior.txt was edited in-game!
                        val wt = File(folder, "warrior.txt")
                        if (wt.isFile) mergePreservedFromWarriorTxt(parsed, wt) else parsed
                    } else {
                        parseWarriorTxt(folder)
                    }
                    base.copy(
                        id = folder.name,
                        portraitPath = File(folder, "portrait_src.png").takeIf { it.isFile }?.absolutePath ?: base.portraitPath,
                    )
                }.getOrNull()
            }
            .sortedBy { it.name.lowercase() }
    }

    fun isCharacterEnabled(id: String): Boolean {
        if (id.isBlank()) return false
        val props = AddonManager.readKeyValues(File(File(paths.mods, id), "mod.txt"))
        return props["on"]?.trim() != "0"
    }

    fun toggleCharacterEnabled(id: String, enabled: Boolean) {
        if (id.isBlank()) return
        val dir = File(paths.mods, id)
        if (!dir.isDirectory) return
        val modTxt = File(dir, "mod.txt")
        val props = LinkedHashMap(AddonManager.readKeyValues(modTxt))
        props["on"] = if (enabled) "1" else "0"
        AddonManager.writeKeyValues(modTxt, props)
        syncEnabledTxt(id, enable = enabled)
    }

    fun duplicateCharacter(spec: StudioCharacterSpec): StudioCharacterSpec {
        val copyName = "${spec.name.trim().take(24)} Copy"
        val copySpec = spec.copy(id = "", name = copyName)
        val saved = saveCharacter(copySpec)
        val srcDir = File(paths.mods, spec.id)
        val dstDir = File(paths.mods, saved.id)
        if (spec.id.isNotBlank() && srcDir.isDirectory) {
            listOf("imported_body.pak", "portrait_src.png", "hd_0.png", "hud_photo.raw", "hud_photo_hd.raw").forEach { fn ->
                val f = File(srcDir, fn)
                if (f.isFile) f.copyTo(File(dstDir, fn), overwrite = true)
            }
        }
        return saveCharacter(saved)
    }

    private val structuredWarriorKeys = setOf(
        "name", "title", "body", "moves", "stance", "style", "finishers", "voice", "effects",
        "render", "hud", "aurafrom", "aura", "shadefrom", "dynamic", "damage", "bodyscale",
        "damaged", "look2", "look3", "look4",
        "hair", "head", "face", "chest", "waist", "upperarms", "forearms", "hands", "hips", "shins", "feet", "accessories",
        "headsize", "hairsize", "handsize", "footsize", "armbuild", "torsobuild", "legbuild",
        "extra1", "extra2", "extra3", "extra4",
        "anim_move", "anim_charge", "anim_melee", "anim_ki", "anim_grab", "anim_guard", "anim_intro", "anim_victory", "anim_taunt",
        "blast1_1", "blast1_2", "blast2_1", "blast2_2", "ultimate",
        "blast1_1name", "blast1_2name", "blast2_1name", "blast2_2name", "ultimatename",
        "blast1_1fx", "blast1_2fx", "blast2_1fx", "blast2_2fx", "ultimatefx",
        "blast1_1colour", "blast1_2colour", "blast2_1colour", "blast2_2colour", "ultimatecolour",
        "cam_blast2_1", "cam_blast2_2", "cam_ultimate_in", "cam_ultimate_loop",
        "lab_blast1_1", "lab_blast1_2", "lab_blast2_1", "lab_blast2_2", "lab_ultimate",
        "form1", "form2", "form3", "form4", "fusion1", "fusion2", "fusion3",
        "id_space", "studio_addon", "studio_hair_rgb", "studio_outfit_rgb", "studio_accent_rgb", "studio_body_pak",
    )

    private fun mergePreservedFromWarriorTxt(spec: StudioCharacterSpec, wt: File): StudioCharacterSpec {
        val extras = wt.readLines().map { it.trim() }.filter { line ->
            line.isNotEmpty() && !line.startsWith("#") && '=' in line &&
                line.substringBefore('=').trim().lowercase() !in structuredWarriorKeys
        }
        return if (extras.isEmpty()) spec else spec.copy(preservedWarriorLines = (spec.preservedWarriorLines + extras).distinct())
    }

    /** Bidirectional loader for native in-game Z Warriors folders (`warrior.txt` without `studio.json`). */
    private fun parseWarriorTxt(folder: File): StudioCharacterSpec {
        val wt = File(folder, "warrior.txt")
        val modProps = AddonManager.readKeyValues(File(folder, "mod.txt"))
        var name = modProps["white"]?.takeIf { it.isNotBlank() } ?: folder.name
        var title = modProps["yellow"]?.takeIf { it.isNotBlank() } ?: "Z Warrior"
        var bodyId = "goku_mid"
        var bodyCos = 0
        var movesId = "goku_mid"
        var stanceId = "goku_mid"
        var styleId = "goku_mid"
        var finishersId = "goku_mid"
        var voiceId = "goku_mid"
        var effectsId = ""
        var renderId = ""
        var hudId = ""
        var auraFromId = ""
        var auraHex = "#FACC15"
        var shadeFromId = ""
        var dynGlow = 0
        var damageLevel = 0
        var bodyScale = 100
        var damagedLook = ""
        val altLooks = mutableListOf("", "", "")
        val parts = mutableMapOf<String, String>()
        val extraLayers = mutableListOf<StudioExtraLayer>()
        val sizes = mutableMapOf<String, Int>()
        val anims = mutableMapOf<String, String>()
        val forms = mutableListOf<StudioTransformSlot>()
        val fusions = mutableListOf<StudioFusionSlot>()
        val preserved = mutableListOf<String>()
        var hairRgb = ""
        var outfitRgb = ""
        var accentRgb = ""
        var bodyPak = ""

        fun resolveFighter(v: String): String {
            val raw = v.substringBefore(',').trim()
            val num = raw.removePrefix("bt4id_").toIntOrNull()
            if (num != null) {
                return StudioCatalog.fighterByGameId(num, game)?.canonicalId
                    ?: StudioCatalog.fighterByBt3Id(num)?.canonicalId
                    ?: raw
            }
            return StudioCatalog.fighters.firstOrNull {
                it.bt3Name.equals(raw, true) || it.displayName.equals(raw, true) || it.canonicalId.equals(raw, true)
            }?.canonicalId ?: raw
        }

        if (wt.isFile) {
            wt.readLines().forEach { rawLine ->
                val line = rawLine.trim()
                if (line.isEmpty() || line.startsWith("#") || '=' !in line) return@forEach
                val k = line.substringBefore('=').trim().lowercase()
                val v = line.substringAfter('=').trim()
                when {
                    k == "name" -> name = v
                    k == "title" -> title = v
                    k == "body" -> {
                        bodyId = resolveFighter(v)
                        val cosM = Regex("costume\\s+(\\d+)", RegexOption.IGNORE_CASE).find(v)
                        if (cosM != null) bodyCos = cosM.groupValues[1].toIntOrNull()?.coerceIn(0, 10) ?: 0
                    }
                    k == "moves" -> movesId = resolveFighter(v)
                    k == "stance" -> stanceId = resolveFighter(v)
                    k == "style" -> styleId = resolveFighter(v)
                    k == "finishers" -> finishersId = resolveFighter(v)
                    k == "voice" -> voiceId = resolveFighter(v)
                    k == "effects" -> effectsId = resolveFighter(v)
                    k == "render" -> renderId = resolveFighter(v)
                    k == "hud" -> hudId = resolveFighter(v)
                    k == "aurafrom" -> auraFromId = resolveFighter(v)
                    k == "aura" -> if (v.length == 6) auraHex = "#$v"
                    k == "shadefrom" -> shadeFromId = resolveFighter(v)
                    k == "dynamic" -> dynGlow = when (v.lowercase()) { "on", "1" -> 1; "off", "2" -> 2; else -> 0 }
                    k == "damage" -> damageLevel = when (v.lowercase()) { "scuffed", "1" -> 1; "torn", "2" -> 2; "clean", "3" -> 3; else -> 0 }
                    k == "bodyscale" -> bodyScale = v.toIntOrNull()?.coerceIn(50, 250) ?: 100
                    k == "damaged" -> damagedLook = v
                    k == "look2" -> altLooks[0] = v
                    k == "look3" -> altLooks[1] = v
                    k == "look4" -> altLooks[2] = v
                    k == "studio_hair_rgb" -> hairRgb = "#${v.removePrefix("#")}"
                    k == "studio_outfit_rgb" -> outfitRgb = "#${v.removePrefix("#")}"
                    k == "studio_accent_rgb" -> accentRgb = "#${v.removePrefix("#")}"
                    k == "studio_body_pak" -> bodyPak = v
                    StudioCatalog.partSlots12.any { it.first == k } -> parts[k] = resolveFighter(v)
                    k in listOf("headsize", "hairsize", "handsize", "footsize", "armbuild", "torsobuild", "legbuild") -> {
                        v.toIntOrNull()?.let { sizes[k] = it.coerceIn(50, 180) }
                    }
                    k.startsWith("anim_") -> anims[k] = resolveFighter(v)
                    k.startsWith("extra") -> {
                        val colonIdx = v.indexOf(':')
                        val (slotRaw, rest) = if (colonIdx > 0) {
                            v.substring(0, colonIdx).trim() to v.substring(colonIdx + 1).trim()
                        } else {
                            v.substringBefore(',').trim() to v.substringAfter(',', "").trim()
                        }
                        if (slotRaw.isNotEmpty() && rest.isNotEmpty()) {
                            val cosM = Regex("costume\\s+(\\d+)", RegexOption.IGNORE_CASE).find(rest)
                            val cos = cosM?.groupValues?.get(1)?.toIntOrNull()?.coerceIn(0, 4) ?: 0
                            extraLayers += StudioExtraLayer(slotRaw, resolveFighter(rest), cos)
                        }
                    }
                    k.startsWith("form") -> {
                        val p = v.split(',').map { it.trim() }
                        if (p.size >= 3) {
                            forms += StudioTransformSlot(
                                targetId = resolveFighter(p[2]),
                                kiCost = p[0].toIntOrNull()?.coerceIn(0, 5) ?: 1,
                                kind = p[1].toIntOrNull()?.coerceIn(0, 4) ?: 0,
                            )
                        }
                    }
                    k.startsWith("fusion") -> {
                        val p = v.split(',').map { it.trim() }
                        if (p.size >= 4) {
                            fusions += StudioFusionSlot(
                                resultId = resolveFighter(p[2]),
                                partnerId = resolveFighter(p[3]),
                                type = p[1].toIntOrNull()?.coerceIn(1, 2) ?: 1,
                                kiCost = p[0].toIntOrNull()?.coerceIn(1, 5) ?: 3,
                            )
                        }
                    }
                    k !in structuredWarriorKeys -> preserved += line
                }
            }
        }
        val zItems = modProps["items"]?.split(',')?.mapNotNull { it.trim().toIntOrNull() }?.let { list ->
            List(4) { idx -> list.getOrElse(idx) { 0 } }
        } ?: listOf(0, 0, 0, 0)

        return StudioCharacterSpec(
            id = folder.name,
            name = name,
            title = title,
            baseFighterId = movesId,
            bodyFighterId = bodyId,
            bodyCostume = bodyCos,
            importedBodyPak = bodyPak,
            hairFighterId = parts["hair"].orEmpty(),
            parts = parts,
            extraLayers = extraLayers,
            bodySizes = sizes,
            hairColorHex = hairRgb,
            outfitColorHex = outfitRgb,
            accentColorHex = accentRgb,
            shadeFromId = shadeFromId,
            superSaiyanGlow = dynGlow,
            portraitFighterId = renderId,
            hudFighterId = hudId,
            damagedLookSlug = damagedLook,
            altCostumeLooks = altLooks,
            battleDamaged = damageLevel in 1..2,
            damageLevel = damageLevel,
            bodyScale = bodyScale,
            transformForms = forms.map { it.targetId }.filter { it.isNotBlank() },
            transformEntries = forms,
            fusionEntries = fusions,
            stanceId = stanceId,
            combatStyleId = styleId,
            kiBlastEffectsId = effectsId,
            zItems = zItems,
            animOverrides = anims,
            finishersId = finishersId,
            auraFromId = auraFromId,
            auraColorHex = auraHex,
            voiceBaseId = voiceId,
            preservedWarriorLines = preserved,
        )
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
        val dmgMode = when {
            spec.damageLevel in 1..3 -> spec.damageLevel
            spec.battleDamaged -> 2
            else -> 0
        }

        fun fighterToken(id: String): String {
            val found = StudioCatalog.fighters.firstOrNull { it.canonicalId == id }
            if (found != null) return found.idFor(game).toString()
            return id
        }

        val bodyNativeId = body.idFor(game)
        val baseNativeId = base.idFor(game)
        val stanceNativeId = stance.idFor(game)
        val styleNativeId = style.idFor(game)
        val finishersNativeId = finishers.idFor(game)
        val voiceNativeId = voiceBase.idFor(game)

        val bodyLine = if (spec.bodyCostume in 1..10) "body=$bodyNativeId, costume ${spec.bodyCostume}" else "body=$bodyNativeId"
        val titleClean = spec.title.trim().ifEmpty { "Studio Addon" }

        val lines = mutableListOf(
            "id_space=${if (game == Game.BT4) "bt4" else "bt3"}",
            "name=${spec.name.trim().ifEmpty { slug }}",
            "title=$titleClean",
            bodyLine,
            "moves=$baseNativeId",
            "stance=$stanceNativeId",
            "style=$styleNativeId",
            "finishers=$finishersNativeId",
            "voice=$voiceNativeId",
            "bodyscale=${spec.bodyScale.coerceIn(50, 250)}",
            "aura=${spec.auraColorHex.removePrefix("#")}",
            "damage=$dmgMode",
            "blast1_1=${b1a.sourceFighterIdFor(game)}:${b1a.sourceSlotIndex + 1}",
            "blast1_2=${b1b.sourceFighterIdFor(game)}:${b1b.sourceSlotIndex + 1}",
            "blast2_1=${b2a.sourceFighterIdFor(game)}:${b2a.sourceSlotIndex + 1}",
            "blast2_2=${b2b.sourceFighterIdFor(game)}:${b2b.sourceSlotIndex + 1}",
            "ultimate=${ult.sourceFighterIdFor(game)}:3",
            "blast1_1name=${spec.blast1AName.trim().ifEmpty { b1a.name }}",
            "blast1_2name=${spec.blast1BName.trim().ifEmpty { b1b.name }}",
            "blast2_1name=${spec.blast2AName.trim().ifEmpty { b2a.name }}",
            "blast2_2name=${spec.blast2BName.trim().ifEmpty { b2b.name }}",
            "ultimatename=${spec.ultimateName.trim().ifEmpty { ult.name }}",
            "blast2_1colour=${spec.blast2AColorHex.removePrefix("#")}",
            "blast2_2colour=${spec.blast2BColorHex.removePrefix("#")}",
            "ultimatecolour=${spec.ultimateColorHex.removePrefix("#")}",
            "lab_blast1_1=${spec.blast1ALab.toLabLine(b1Stocks)}",
            "lab_blast1_2=${spec.blast1BLab.toLabLine(b1Stocks)}",
            "lab_blast2_1=${spec.blast2ALab.toLabLine(b2aDmg, b2aCost, fxScale)}",
            "lab_blast2_2=${spec.blast2BLab.toLabLine(b2bDmg, b2bCost, fxScale)}",
            "lab_ultimate=${spec.ultimateLab.toLabLine(ultDmg, ultCost, fxScale)}",
            "studio_addon=1",
        )
        // Optional Blast 1 colors & FX overrides + Blast 2 / Ultimate FX & Cinematic Cameras
        if (spec.blast1AColorHex.isNotBlank()) lines += "blast1_1colour=${spec.blast1AColorHex.removePrefix("#")}"
        if (spec.blast1BColorHex.isNotBlank()) lines += "blast1_2colour=${spec.blast1BColorHex.removePrefix("#")}"
        if (spec.blast1AFxId.isNotBlank()) lines += "blast1_1fx=${fighterToken(spec.blast1AFxId)}:1"
        if (spec.blast1BFxId.isNotBlank()) lines += "blast1_2fx=${fighterToken(spec.blast1BFxId)}:2"
        if (spec.blast2AFxId.isNotBlank()) lines += "blast2_1fx=${fighterToken(spec.blast2AFxId)}:1"
        if (spec.blast2BFxId.isNotBlank()) lines += "blast2_2fx=${fighterToken(spec.blast2BFxId)}:2"
        if (spec.ultimateFxId.isNotBlank()) lines += "ultimatefx=${fighterToken(spec.ultimateFxId)}:3"
        if (spec.camBlast2AId.isNotBlank()) lines += "cam_blast2_1=${fighterToken(spec.camBlast2AId)}:1"
        if (spec.camBlast2BId.isNotBlank()) lines += "cam_blast2_2=${fighterToken(spec.camBlast2BId)}:2"
        if (spec.camUltimateInId.isNotBlank()) lines += "cam_ultimate_in=${fighterToken(spec.camUltimateInId)}:3"
        if (spec.camUltimateLoopId.isNotBlank()) lines += "cam_ultimate_loop=${fighterToken(spec.camUltimateLoopId)}:3"

        // Ki blasts, aura style, shading, Super Saiyan glow, portraits & alt costume looks
        if (spec.kiBlastEffectsId.isNotBlank()) lines += "effects=${fighterToken(spec.kiBlastEffectsId)}"
        val resolvedAuraFrom = spec.auraFromId.ifBlank {
            when {
                spec.auraStyle.contains("SSJ2", true) || spec.auraStyle.contains("Raios", true) -> "gohan_teen_ssj2"
                spec.auraStyle.contains("Lend", true) || spec.auraStyle.contains("Bio", true) -> "broly_lssj"
                spec.auraStyle.contains("Deus", true) || spec.auraStyle.contains("Chamas", true) -> "goku_ssj3"
                spec.auraStyle.contains("Instinto", true) -> "gogeta_ssj4"
                spec.auraStyle.contains("Sombria", true) || spec.auraStyle.contains("Ros", true) -> "frieza_final"
                spec.auraStyle.contains("Super", true) -> "vegito_ssj"
                else -> ""
            }
        }
        if (resolvedAuraFrom.isNotBlank()) lines += "aurafrom=${fighterToken(resolvedAuraFrom)}"
        if (spec.shadeFromId.isNotBlank()) lines += "shadefrom=${fighterToken(spec.shadeFromId)}"
        if (spec.superSaiyanGlow == 1) lines += "dynamic=on" else if (spec.superSaiyanGlow == 2) lines += "dynamic=off"
        if (spec.portraitFighterId.isNotBlank()) lines += "render=${fighterToken(spec.portraitFighterId)}"
        if (spec.hudFighterId.isNotBlank()) lines += "hud=${fighterToken(spec.hudFighterId)}"
        if (spec.damagedLookSlug.isNotBlank()) lines += "damaged=${spec.damagedLookSlug.trim()}"
        spec.altCostumeLooks.take(3).forEachIndexed { idx, look ->
            if (look.isNotBlank()) lines += "look${idx + 2}=${look.trim()}"
        }

        // All 12 Body Parts (keeping hair synced with hairFighterId)
        val mergedParts = LinkedHashMap(spec.parts)
        if (spec.hairFighterId.isNotBlank() && mergedParts["hair"].isNullOrBlank()) {
            mergedParts["hair"] = spec.hairFighterId
        }
        StudioCatalog.partSlots12.forEach { (key, _) ->
            val fId = mergedParts[key].orEmpty()
            if (fId.isNotBlank()) lines += "$key=${fighterToken(fId)}"
        }

        // Up to 4 Extra Layers (including tail) — canonical ':' separator matching plat_mods.c warrior_xlayer_of()
        spec.extraLayers.filter { it.fighterId.isNotBlank() }.take(4).forEachIndexed { idx, layer ->
            val cosSuffix = if (layer.costume in 1..4) ", costume ${layer.costume}" else ""
            lines += "extra${idx + 1}=${layer.slot}:${fighterToken(layer.fighterId)}$cosSuffix"
        }

        // 7 Proportion / Build sliders
        spec.bodySizes.forEach { (key, pct) ->
            if (pct != 100) lines += "$key=${pct.coerceIn(50, 180)}"
        }

        // 8/9 Animation category overrides
        spec.animOverrides.forEach { (key, fId) ->
            if (fId.isNotBlank()) lines += "$key=${fighterToken(fId)}"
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

        // Up to 4 Transformations (prefer rich transformEntries; fall back to legacy transformForms)
        val formsToWrite = if (spec.transformEntries.any { it.targetId.isNotBlank() }) {
            spec.transformEntries.filter { it.targetId.isNotBlank() }.take(4)
        } else {
            spec.transformForms.filter { it.isNotBlank() }.take(4).map { StudioTransformSlot(it, 1, 0) }
        }
        formsToWrite.forEachIndexed { idx, slot ->
            lines += "form${idx + 1}=${slot.kiCost.coerceIn(0, 5)},${slot.kind.coerceIn(0, 4)},${fighterToken(slot.targetId)}"
        }

        // Up to 3 Fusions (BT4 native + preserved recipe)
        spec.fusionEntries.filter { it.resultId.isNotBlank() && it.partnerId.isNotBlank() }.take(3).forEachIndexed { idx, f ->
            lines += "fusion${idx + 1}=${f.kiCost.coerceIn(1, 5)},${f.type.coerceIn(1, 2)},${fighterToken(f.resultId)},${fighterToken(f.partnerId)}"
        }

        // Preserve any extra native Z Warriors lines (pose=, edit=, colour=, shade_tex=, shape*=, etc.)
        spec.preservedWarriorLines.filter { it.isNotBlank() }.forEach { lines += it }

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

        // Write mod.txt in exact plat_mods.c Addon format (mode=new + native template ID + white/yellow + enabled.txt!)
        val displayName = spec.name.trim().ifEmpty { slug }
        val modTxt = File(dir, "mod.txt")
        val modProps = LinkedHashMap(AddonManager.readKeyValues(modTxt))
        modProps["mode"] = "new"
        modProps["template"] = baseNativeId.toString()
        modProps["white"] = displayName
        modProps["yellow"] = titleClean
        modProps["name"] = displayName
        modProps["on"] = "1"
        modProps["addon"] = "1"
        modProps["studio"] = "1"
        val itemsClean = List(4) { idx -> spec.zItems.getOrElse(idx) { 0 }.coerceIn(0, 157) }
        if (itemsClean.any { it > 0 }) {
            modProps["items"] = itemsClean.joinToString(",")
        } else {
            modProps.remove("items")
        }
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
     * Writes `<slug>.studio.json` + `<slug>.studio.txt` (read by native stage loader) + valid `.unk` if imported + real 3D PNG thumbnail.
     */
    fun saveStage(spec: StudioStageSpec, thumbnailBitmap: Bitmap? = null): StudioStageSpec {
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
        // Save real 3D preview capture (320x180) for Stage Select when available; fallback to crisp banner
        val pngDest = File(stagesDir, "$slug.png")
        if (thumbnailBitmap != null) {
            runCatching {
                val scaled = Bitmap.createScaledBitmap(thumbnailBitmap, 320, 180, true)
                FileOutputStream(pngDest).use { out -> scaled.compress(Bitmap.CompressFormat.PNG, 94, out) }
                if (scaled !== thumbnailBitmap) scaled.recycle()
            }.onFailure { renderStagePreviewPng(saved, pngDest) }
        } else if (!pngDest.isFile) {
            renderStagePreviewPng(saved, pngDest)
        }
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
        File(stagesDir, "$id.unk").delete()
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
                val pakInTmp = tmpDir.walkTopDown().firstOrNull { it.isFile && (it.name.endsWith(".unk") || it.name.endsWith(".pak")) }
                val pngInTmp = tmpDir.walkTopDown().firstOrNull { it.isFile && it.name.endsWith(".png") }
                if (pngInTmp != null) {
                    pngInTmp.copyTo(File(stagesDir, "$slug.png"), overwrite = true)
                }
                val finalSpec = if (pakInTmp != null) {
                    val dstUnk = File(stagesDir, "$slug.unk")
                    pakInTmp.copyTo(dstUnk, overwrite = true)
                    spec.copy(id = slug, importedPakPath = dstUnk.absolutePath)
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
    fun writeQuickTestRequest(
        characterId: String?,
        stageId: String?,
        dummyMode: Int,
        infiniteKi: Boolean,
        tab: String = if (!stageId.isNullOrBlank()) "STAGE" else "CHARACTER",
        slug: String = if (tab == "STAGE") stageId.orEmpty() else characterId.orEmpty(),
    ) {
        val f = File(paths.root, "studio_test_request.txt")
        f.writeText(
            buildString {
                appendLine("active=1")
                appendLine("tab=$tab")
                appendLine("slug=$slug")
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

        // Mirror custom voices into native Z Warriors voices/slot_0..12.{wav,mp3,flac} slots so
        // BT4 (plat_warrior_voice.inc) & BT3/BTBR both fire custom Studio voices deterministically!
        val voicesDir = File(dir, "voices")
        val slotCopies = listOf(
            spec.customVoiceBlast1 to listOf(0),            // slot_0: charge / Blast 1 cue
            spec.customVoiceBlast2 to listOf(1, 2, 5, 6),   // slot_1..8: Blast 2 cues
            spec.customVoiceUltimate to listOf(9, 10),      // slot_9..12: Ultimate cues
        )
        for ((fn, slots) in slotCopies) {
            if (fn.isBlank()) continue
            val src = if (fn.startsWith("/")) File(fn) else File(dir, fn)
            if (!src.isFile || src.length() <= 0L) continue
            val ext = src.extension.lowercase().takeIf { it in setOf("wav", "mp3", "flac", "bin") } ?: "wav"
            voicesDir.mkdirs()
            for (slot in slots) {
                val dst = File(voicesDir, "slot_${slot}.$ext")
                if (!dst.isFile || dst.length() != src.length()) {
                    runCatching { src.copyTo(dst, overwrite = true) }
                }
            }
        }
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

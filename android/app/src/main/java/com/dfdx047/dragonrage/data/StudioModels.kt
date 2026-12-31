// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import androidx.compose.ui.graphics.Color
import org.json.JSONArray
import org.json.JSONObject

/**
 * Canonical Studio Creation models & catalogs shared across BT3, BT4, and BTBR.
 * All references use canonical IDs translated cleanly per engine (with safe fallback when
 * a BT4/BTBR-only technique is imported into vanilla BT3).
 */

data class StudioFighterBase(
    val canonicalId: String,
    val displayName: String,
    val bt3Name: String,
    val bt3Id: Int,
    val isGiant: Boolean = false,
    val bt4Only: Boolean = false,
    val btbrOnly: Boolean = false,
) {
    /** Resolves the native fighter ID for the target game (translates moved BT3 slots to native BT4 IDs). */
    fun idFor(game: Game): Int = when {
        game != Game.BT4 -> bt3Id
        bt4Only -> bt3Id // Already a native BT4 disc slot (e.g. Beerus=71, Goku Black=99, Jiren=151)
        else -> StudioCatalog.bt3ToBt4Id(bt3Id)
    }
}

data class StudioPowerOption(
    val canonicalId: String,
    val name: String,
    val slotType: PowerSlotType,
    val sourceFighter: String,
    val sourceFighterId: Int,
    val sourceSlotIndex: Int, // 0..1 for Blast 1, 0..1 for Blast 2, 0 for Ultimate
    val defaultKiBars: Int,   // Blast 1: stocks (1..4); Blast 2/Ult: Ki bars (2..5)
    val defaultDamage: Int,
    val requiresGiant: Boolean = false,
    val bt4Only: Boolean = false,
) {
    fun sourceFighterIdFor(game: Game): Int = when {
        game != Game.BT4 || bt4Only -> sourceFighterId
        else -> StudioCatalog.bt3ToBt4Id(sourceFighterId)
    }
}

enum class PowerSlotType { BLAST1, BLAST2, ULTIMATE }

data class StudioColorOption(
    val id: String,
    val label: String,
    val hex: String,
    val color: Color,
)

data class StudioKeyframe(
    val id: String,
    val label: String,
    val bindTarget: String, // "attack", "blast2_1", "blast2_2", "ultimate", "pose"
    val startFrame: Int,
    val impactFrame: Int,
    val projectileFrame: Int,
    val soundFrame: Int,
)

data class StudioExtraLayer(
    val slot: String = "accessories", // one of StudioCatalog.extraLayerSlots (incl. "tail")
    val fighterId: String = "",       // "" = disabled
    val costume: Int = 0,             // 0 = default, 1..4 = specific costume
)

data class StudioTransformSlot(
    val targetId: String = "", // fighter canonicalId or another Addon slug; "" = none
    val kiCost: Int = 1,       // 0..5 blast stocks
    val kind: Int = 0,         // 0=Power Up, 1=Base, 2=Great Ape, 3=Absorption, 4=Mech Merge
)

data class StudioFusionSlot(
    val resultId: String = "",  // fighter canonicalId or Addon slug; "" = none
    val partnerId: String = "", // partner fighter canonicalId or Addon slug
    val type: Int = 1,          // 1=Fusion Dance, 2=Potara
    val kiCost: Int = 3,        // 1..5 blast stocks
)

/** Complete Z Warriors Technique Lab parameters for Blast 1 skills (lab_blast1_1 / lab_blast1_2). */
data class StudioSkillLab(
    val enabled: Boolean = false,
    val damage: Int = 0,             // LAB_DAMAGE (0)
    val costStocks: Int = 2,         // LAB_COST (1): 1..5 blast stocks
    val attackBuffPct: Int = 100,    // LAB_ATTACK (3): 50..200%
    val defenseBuffPct: Int = 100,   // LAB_DEFENSE (4): 50..200%
    val kiSpeedBuffPct: Int = 100,   // LAB_KIBOOST (5): 50..200%
    val blastBuffPct: Int = 100,     // LAB_BLAST (6): 50..200%
    val durationPct: Int = 100,      // LAB_TIME (7): 50..250%
    val healHp: Int = 0,             // LAB_HEAL (13): 0..20000
    val kiDelta: Int = 0,            // LAB_KI (14): -40000..+60000
    val maxPowerMode: Boolean = false, // LAB_UNBLOCK (11): bit 0x200 Max Power / Sparking
) {
    fun toJson(): JSONObject = JSONObject().apply {
        put("enabled", enabled); put("damage", damage); put("costStocks", costStocks)
        put("attackBuffPct", attackBuffPct); put("defenseBuffPct", defenseBuffPct)
        put("kiSpeedBuffPct", kiSpeedBuffPct); put("blastBuffPct", blastBuffPct)
        put("durationPct", durationPct); put("healHp", healHp); put("kiDelta", kiDelta)
        put("maxPowerMode", maxPowerMode)
    }
    fun toLabLine(defaultStocks: Int): String {
        val parts = mutableListOf("1:${costStocks.coerceIn(1, 5)}")
        if (enabled) {
            if (damage > 0) parts += "0:$damage"
            if (attackBuffPct != 100) parts += "3:$attackBuffPct"
            if (defenseBuffPct != 100) parts += "4:$defenseBuffPct"
            if (kiSpeedBuffPct != 100) parts += "5:$kiSpeedBuffPct"
            if (blastBuffPct != 100) parts += "6:$blastBuffPct"
            if (durationPct != 100) parts += "7:$durationPct"
            if (healHp != 0) parts += "13:$healHp"
            if (kiDelta != 0) parts += "14:$kiDelta"
            if (maxPowerMode) parts += "11:1"
        } else {
            parts[0] = "1:${defaultStocks.coerceIn(1, 5)}"
        }
        return parts.joinToString(",")
    }
    companion object {
        fun fromJson(o: JSONObject?): StudioSkillLab = if (o == null) StudioSkillLab() else StudioSkillLab(
            enabled = o.optBoolean("enabled", false),
            damage = o.optInt("damage", 0),
            costStocks = o.optInt("costStocks", 2),
            attackBuffPct = o.optInt("attackBuffPct", 100),
            defenseBuffPct = o.optInt("defenseBuffPct", 100),
            kiSpeedBuffPct = o.optInt("kiSpeedBuffPct", 100),
            blastBuffPct = o.optInt("blastBuffPct", 100),
            durationPct = o.optInt("durationPct", 100),
            healHp = o.optInt("healHp", 0),
            kiDelta = o.optInt("kiDelta", 0),
            maxPowerMode = o.optBoolean("maxPowerMode", false),
        )
    }
}

/** Complete Z Warriors Technique Lab parameters for Blast 2 & Ultimate (lab_blast2_1 / lab_blast2_2 / lab_ultimate). */
data class StudioTechLab(
    val enabled: Boolean = false,
    val damage: Int = 0,              // LAB_DAMAGE (0): 0 = derive from multiplier
    val kiBars: Int = 0,              // LAB_COST (1): 0 = derive from top-level ki bars (x20000)
    val hits: Int = 0,                // LAB_HITS (2): 0 = default, 1..30
    val shots: Int = 0,               // LAB_SHOTS (3): 0 = default, 1..20
    val sizePct: Int = 0,             // LAB_SIZE (4): 0 = derive from effectScalePct, 50..250%
    val speed: Int = 0,               // LAB_SPEED (5): 0 = default, 1..100
    val homing: Int = 0,              // LAB_HOMING (6): 0 = default, 1..100
    val durationPct: Int = 0,         // LAB_TIME (7): 0 = default, 50..250%
    val push: Int = 0,                // LAB_PUSH (8): 0 = default, 1..100
    val chargePct: Int = 0,           // LAB_CHARGE (9): 0 = default, 30..200%
    val recoil: Int = 0,              // LAB_RECOIL (10): 0 = default, 1..10000
    val unblockable: Boolean = false, // LAB_UNBLOCK (11): bit 0 super guard only
) {
    fun toJson(): JSONObject = JSONObject().apply {
        put("enabled", enabled); put("damage", damage); put("kiBars", kiBars)
        put("hits", hits); put("shots", shots); put("sizePct", sizePct)
        put("speed", speed); put("homing", homing); put("durationPct", durationPct)
        put("push", push); put("chargePct", chargePct); put("recoil", recoil)
        put("unblockable", unblockable)
    }
    fun toLabLine(fallbackDamage: Int, fallbackKiCost: Int, fallbackScalePct: Int): String {
        val dmg = if (enabled && damage > 0) damage else fallbackDamage
        val cost = if (enabled && kiBars > 0) kiBars.coerceIn(1, 5) * 20000 else fallbackKiCost
        val sz = if (enabled && sizePct > 0) sizePct.coerceIn(50, 250) else fallbackScalePct
        val parts = mutableListOf("0:$dmg", "1:$cost", "4:$sz")
        if (enabled) {
            if (hits > 0) parts += "2:${hits.coerceIn(1, 30)}"
            if (shots > 0) parts += "3:${shots.coerceIn(1, 20)}"
            if (speed > 0) parts += "5:${speed.coerceIn(1, 100)}"
            if (homing > 0) parts += "6:${homing.coerceIn(1, 100)}"
            if (durationPct > 0) parts += "7:${durationPct.coerceIn(50, 250)}"
            if (push > 0) parts += "8:${push.coerceIn(1, 100)}"
            if (chargePct > 0) parts += "9:${chargePct.coerceIn(30, 200)}"
            if (recoil > 0) parts += "10:${recoil.coerceIn(1, 10000)}"
            if (unblockable) parts += "11:1"
        }
        return parts.joinToString(",")
    }
    companion object {
        fun fromJson(o: JSONObject?): StudioTechLab = if (o == null) StudioTechLab() else StudioTechLab(
            enabled = o.optBoolean("enabled", false),
            damage = o.optInt("damage", 0),
            kiBars = o.optInt("kiBars", 0),
            hits = o.optInt("hits", 0),
            shots = o.optInt("shots", 0),
            sizePct = o.optInt("sizePct", 0),
            speed = o.optInt("speed", 0),
            homing = o.optInt("homing", 0),
            durationPct = o.optInt("durationPct", 0),
            push = o.optInt("push", 0),
            chargePct = o.optInt("chargePct", 0),
            recoil = o.optInt("recoil", 0),
            unblockable = o.optBoolean("unblockable", false),
        )
    }
}

data class StudioZItemPreset(
    val id: Int,
    val label: String,
)

data class StudioCharacterSpec(
    val id: String = "",
    val name: String = "Guerreiro Custom",
    val title: String = "Studio Addon",
    val baseFighterId: String = "goku_mid",
    val bodyFighterId: String = "goku_mid",
    val bodyCostume: Int = 0,              // 0 = default, 1..4 = specific disc costume
    val importedBodyPak: String = "",      // "" = disc fighter body, else "imported_body.pak" inside Addon folder
    val hairFighterId: String = "",        // "" = original hair of bodyFighterId (synced with parts["hair"])
    val parts: Map<String, String> = emptyMap(), // 12 Z Warriors part slots: hair, head, face, chest, waist, upperarms, forearms, hands, hips, shins, feet, accessories
    val extraLayers: List<StudioExtraLayer> = emptyList(), // up to 4 extra layers (extra1..extra4, incl. tail)
    val bodySizes: Map<String, Int> = emptyMap(), // 7 Z Warriors build sliders: headsize, hairsize, handsize, footsize, armbuild, torsobuild, legbuild (50..180)
    val hairColorHex: String = "",         // "" = original hair color, else #RRGGBB live texture paint
    val outfitColorHex: String = "",       // "" = original gi/armor color, else #RRGGBB live texture paint
    val accentColorHex: String = "",       // "" = original secondary/boots/belt color
    val shadeFromId: String = "",          // shadefrom= (borrowed shading fighter)
    val superSaiyanGlow: Int = 0,          // dynamic= (0=auto, 1=on, 2=off)
    val previewPose: Int = 0,              // 0=Combate, 1=Carregar Ki, 2=Ataque, 3=Especial, 4=Vitória
    val portraitPath: String = "",
    val portraitFighterId: String = "",    // render= (disc portrait fighter, "" = body's)
    val hudFighterId: String = "",         // hud= (health bar face fighter, "" = body's)
    val damagedLookSlug: String = "",      // damaged= (another warrior folder)
    val altCostumeLooks: List<String> = listOf("", "", ""), // look2=, look3=, look4=
    val battleDamaged: Boolean = false,
    val damageLevel: Int = 0, // 0=own, 1=scuffed, 2=torn, 3=clean
    val bodyScale: Int = 100, // 50..250 %
    val extraCostumeSlots: Int = 1,
    val transformForms: List<String> = emptyList(),
    val transformEntries: List<StudioTransformSlot> = emptyList(), // up to 4 (form1..form4)
    val fusionEntries: List<StudioFusionSlot> = emptyList(),       // up to 3 (fusion1..fusion3)
    // Combos, Stats & Defense
    val stanceId: String = "goku_mid",
    val combatStyleId: String = "goku_mid",
    val kiBlastEffectsId: String = "",     // effects= (ki blasts fighter, "" = moves')
    val zItems: List<Int> = listOf(0, 0, 0, 0), // mod.txt items=a,b,c,d (4 permanent Z-Items/Potaras)
    val animOverrides: Map<String, String> = emptyMap(), // 8/9 anim_* categories
    val rushSequence: String = "Padrão (□×5)",
    val finishersId: String = "goku_mid",
    val chargedAttack: String = "Quebra-Guarda Pesada",
    val airCombo: String = "Sequência Aérea Rápida",
    val grabStyle: String = "Arremesso Clássico",
    val defenseStyle: String = "Contra-Ataque Z",
    // Special Powers (native catalog)
    val blast1AId: String = "b1_wild_sense",
    val blast1BId: String = "b1_kaioken",
    val blast2AId: String = "b2_kamehameha",
    val blast2BId: String = "b2_meteor_smash",
    val ultimateId: String = "ult_spirit_bomb",
    // Power custom names, FX overrides, colors, cinematic cameras & FULL Technique Lab
    val blast1AName: String = "",
    val blast1BName: String = "",
    val blast2AName: String = "",
    val blast2BName: String = "",
    val ultimateName: String = "",
    val blast1AFxId: String = "",
    val blast1BFxId: String = "",
    val blast2AFxId: String = "",
    val blast2BFxId: String = "",
    val ultimateFxId: String = "",
    val blast1AColorHex: String = "",
    val blast1BColorHex: String = "",
    val blast2AColorHex: String = "#38BDF8",
    val blast2BColorHex: String = "#F59E0B",
    val ultimateColorHex: String = "#A855F7",
    val camBlast2AId: String = "",
    val camBlast2BId: String = "",
    val camUltimateInId: String = "",
    val camUltimateLoopId: String = "",
    val blast1ALab: StudioSkillLab = StudioSkillLab(),
    val blast1BLab: StudioSkillLab = StudioSkillLab(),
    val blast2ALab: StudioTechLab = StudioTechLab(),
    val blast2BLab: StudioTechLab = StudioTechLab(),
    val ultimateLab: StudioTechLab = StudioTechLab(),
    val effectScalePct: Int = 115, // 60..200 %
    val blast1Stocks: Int = 2,     // 1..5
    val blast2AKiBars: Int = 3,    // 1..5
    val blast2BKiBars: Int = 3,    // 1..5
    val ultimateKiBars: Int = 4,   // 1..5
    val damageMultiplierPct: Int = 120, // 50..300 %
    // Aura
    val auraFromId: String = "",   // aurafrom= (aura flames/type from fighter)
    val auraStyle: String = "Super Saiyajin",
    val auraColorHex: String = "#FACC15",
    val auraIntensityPct: Int = 100, // 20..200 %
    // Voices (ISO bank mix or custom wav/ogg — BTBR native 0..9 NEVER intercepted)
    val voiceBaseId: String = "goku_mid",
    val voiceShoutId: String = "vegeta_scouter",
    val customVoiceBlast1: String = "",
    val customVoiceBlast2: String = "",
    val customVoiceUltimate: String = "",
    val customVoiceIntro: String = "",
    val customVoiceVictory: String = "",
    // Animations & Keyframes
    val importedAnimPath: String = "",
    val keyframes: List<StudioKeyframe> = listOf(
        StudioKeyframe("kf_1", "Golpe Especial", "blast2_1", 0, 14, 18, 12),
        StudioKeyframe("kf_2", "Ataque Supremo", "ultimate", 0, 26, 30, 20),
    ),
    // Bidirectional Z Warriors preservation (pose=, edit=, colour=, shade_tex=, shape*=, etc.)
    val preservedWarriorLines: List<String> = emptyList(),
) {
    fun toJson(): JSONObject = JSONObject().apply {
        put("schema", "dragonrage_studio_char_v2")
        put("id", id)
        put("name", name)
        put("title", title)
        put("baseFighterId", baseFighterId)
        put("bodyFighterId", bodyFighterId)
        put("bodyCostume", bodyCostume)
        put("importedBodyPak", importedBodyPak)
        put("hairFighterId", hairFighterId)
        put("parts", JSONObject().apply { parts.forEach { (k, v) -> if (v.isNotBlank()) put(k, v) } })
        put("extraLayers", JSONArray().apply {
            extraLayers.forEach { l ->
                put(JSONObject().apply { put("slot", l.slot); put("fighterId", l.fighterId); put("costume", l.costume) })
            }
        })
        put("bodySizes", JSONObject().apply { bodySizes.forEach { (k, v) -> put(k, v) } })
        put("hairColorHex", hairColorHex)
        put("outfitColorHex", outfitColorHex)
        put("accentColorHex", accentColorHex)
        put("shadeFromId", shadeFromId)
        put("superSaiyanGlow", superSaiyanGlow)
        put("previewPose", previewPose)
        put("portraitPath", portraitPath)
        put("portraitFighterId", portraitFighterId)
        put("hudFighterId", hudFighterId)
        put("damagedLookSlug", damagedLookSlug)
        put("altCostumeLooks", JSONArray(altCostumeLooks))
        put("battleDamaged", battleDamaged)
        put("damageLevel", damageLevel)
        put("bodyScale", bodyScale)
        put("extraCostumeSlots", extraCostumeSlots)
        put("transformForms", JSONArray(transformForms))
        put("transformEntries", JSONArray().apply {
            transformEntries.forEach { t ->
                put(JSONObject().apply { put("targetId", t.targetId); put("kiCost", t.kiCost); put("kind", t.kind) })
            }
        })
        put("fusionEntries", JSONArray().apply {
            fusionEntries.forEach { f ->
                put(JSONObject().apply { put("resultId", f.resultId); put("partnerId", f.partnerId); put("type", f.type); put("kiCost", f.kiCost) })
            }
        })
        put("stanceId", stanceId)
        put("combatStyleId", combatStyleId)
        put("kiBlastEffectsId", kiBlastEffectsId)
        put("zItems", JSONArray(zItems))
        put("animOverrides", JSONObject().apply { animOverrides.forEach { (k, v) -> if (v.isNotBlank()) put(k, v) } })
        put("rushSequence", rushSequence)
        put("finishersId", finishersId)
        put("chargedAttack", chargedAttack)
        put("airCombo", airCombo)
        put("grabStyle", grabStyle)
        put("defenseStyle", defenseStyle)
        put("blast1AId", blast1AId)
        put("blast1BId", blast1BId)
        put("blast2AId", blast2AId)
        put("blast2BId", blast2BId)
        put("ultimateId", ultimateId)
        put("blast1AName", blast1AName)
        put("blast1BName", blast1BName)
        put("blast2AName", blast2AName)
        put("blast2BName", blast2BName)
        put("ultimateName", ultimateName)
        put("blast1AFxId", blast1AFxId)
        put("blast1BFxId", blast1BFxId)
        put("blast2AFxId", blast2AFxId)
        put("blast2BFxId", blast2BFxId)
        put("ultimateFxId", ultimateFxId)
        put("blast1AColorHex", blast1AColorHex)
        put("blast1BColorHex", blast1BColorHex)
        put("blast2AColorHex", blast2AColorHex)
        put("blast2BColorHex", blast2BColorHex)
        put("ultimateColorHex", ultimateColorHex)
        put("camBlast2AId", camBlast2AId)
        put("camBlast2BId", camBlast2BId)
        put("camUltimateInId", camUltimateInId)
        put("camUltimateLoopId", camUltimateLoopId)
        put("blast1ALab", blast1ALab.toJson())
        put("blast1BLab", blast1BLab.toJson())
        put("blast2ALab", blast2ALab.toJson())
        put("blast2BLab", blast2BLab.toJson())
        put("ultimateLab", ultimateLab.toJson())
        put("effectScalePct", effectScalePct)
        put("blast1Stocks", blast1Stocks)
        put("blast2AKiBars", blast2AKiBars)
        put("blast2BKiBars", blast2BKiBars)
        put("ultimateKiBars", ultimateKiBars)
        put("damageMultiplierPct", damageMultiplierPct)
        put("auraFromId", auraFromId)
        put("auraStyle", auraStyle)
        put("auraColorHex", auraColorHex)
        put("auraIntensityPct", auraIntensityPct)
        put("voiceBaseId", voiceBaseId)
        put("voiceShoutId", voiceShoutId)
        put("customVoiceBlast1", customVoiceBlast1)
        put("customVoiceBlast2", customVoiceBlast2)
        put("customVoiceUltimate", customVoiceUltimate)
        put("customVoiceIntro", customVoiceIntro)
        put("customVoiceVictory", customVoiceVictory)
        put("importedAnimPath", importedAnimPath)
        put("preservedWarriorLines", JSONArray(preservedWarriorLines))
        put(
            "keyframes",
            JSONArray().apply {
                keyframes.forEach { kf ->
                    put(
                        JSONObject().apply {
                            put("id", kf.id)
                            put("label", kf.label)
                            put("bindTarget", kf.bindTarget)
                            put("startFrame", kf.startFrame)
                            put("impactFrame", kf.impactFrame)
                            put("projectileFrame", kf.projectileFrame)
                            put("soundFrame", kf.soundFrame)
                        },
                    )
                }
            },
        )
    }

    companion object {
        fun fromJson(o: JSONObject): StudioCharacterSpec {
            val forms = mutableListOf<String>()
            o.optJSONArray("transformForms")?.let { arr ->
                for (i in 0 until arr.length()) arr.optString(i).takeIf { it.isNotBlank() }?.let { forms += it }
            }
            val transformEntries = mutableListOf<StudioTransformSlot>()
            o.optJSONArray("transformEntries")?.let { arr ->
                for (i in 0 until arr.length()) {
                    val t = arr.optJSONObject(i) ?: continue
                    transformEntries += StudioTransformSlot(
                        targetId = t.optString("targetId", ""),
                        kiCost = t.optInt("kiCost", 1),
                        kind = t.optInt("kind", 0),
                    )
                }
            }
            val fusionEntries = mutableListOf<StudioFusionSlot>()
            o.optJSONArray("fusionEntries")?.let { arr ->
                for (i in 0 until arr.length()) {
                    val f = arr.optJSONObject(i) ?: continue
                    fusionEntries += StudioFusionSlot(
                        resultId = f.optString("resultId", ""),
                        partnerId = f.optString("partnerId", ""),
                        type = f.optInt("type", 1),
                        kiCost = f.optInt("kiCost", 3),
                    )
                }
            }
            val parts = mutableMapOf<String, String>()
            o.optJSONObject("parts")?.let { po ->
                val it = po.keys()
                while (it.hasNext()) {
                    val k = it.next()
                    val v = po.optString(k, "")
                    if (v.isNotBlank()) parts[k] = v
                }
            }
            val hairLegacy = o.optString("hairFighterId", "")
            if (hairLegacy.isNotBlank() && parts["hair"].isNullOrBlank()) parts["hair"] = hairLegacy
            val extraLayers = mutableListOf<StudioExtraLayer>()
            o.optJSONArray("extraLayers")?.let { arr ->
                for (i in 0 until arr.length()) {
                    val l = arr.optJSONObject(i) ?: continue
                    extraLayers += StudioExtraLayer(
                        slot = l.optString("slot", "accessories"),
                        fighterId = l.optString("fighterId", ""),
                        costume = l.optInt("costume", 0),
                    )
                }
            }
            val bodySizes = mutableMapOf<String, Int>()
            o.optJSONObject("bodySizes")?.let { so ->
                val it = so.keys()
                while (it.hasNext()) {
                    val k = it.next()
                    bodySizes[k] = so.optInt(k, 100)
                }
            }
            val animOverrides = mutableMapOf<String, String>()
            o.optJSONObject("animOverrides")?.let { ao ->
                val it = ao.keys()
                while (it.hasNext()) {
                    val k = it.next()
                    val v = ao.optString(k, "")
                    if (v.isNotBlank()) animOverrides[k] = v
                }
            }
            val zItems = mutableListOf(0, 0, 0, 0)
            o.optJSONArray("zItems")?.let { arr ->
                for (i in 0 until minOf(4, arr.length())) zItems[i] = arr.optInt(i, 0)
            }
            val altLooks = mutableListOf("", "", "")
            o.optJSONArray("altCostumeLooks")?.let { arr ->
                for (i in 0 until minOf(3, arr.length())) altLooks[i] = arr.optString(i, "")
            }
            val preserved = mutableListOf<String>()
            o.optJSONArray("preservedWarriorLines")?.let { arr ->
                for (i in 0 until arr.length()) arr.optString(i).takeIf { it.isNotBlank() }?.let { preserved += it }
            }
            val kfs = mutableListOf<StudioKeyframe>()
            o.optJSONArray("keyframes")?.let { arr ->
                for (i in 0 until arr.length()) {
                    val k = arr.optJSONObject(i) ?: continue
                    kfs += StudioKeyframe(
                        id = k.optString("id", "kf_${i + 1}"),
                        label = k.optString("label", "Pose ${i + 1}"),
                        bindTarget = k.optString("bindTarget", "blast2_1"),
                        startFrame = k.optInt("startFrame", 0),
                        impactFrame = k.optInt("impactFrame", 14),
                        projectileFrame = k.optInt("projectileFrame", 18),
                        soundFrame = k.optInt("soundFrame", 12),
                    )
                }
            }
            return StudioCharacterSpec(
                id = o.optString("id", ""),
                name = o.optString("name", "Guerreiro Custom"),
                title = o.optString("title", "Studio Addon"),
                baseFighterId = o.optString("baseFighterId", "goku_mid"),
                bodyFighterId = o.optString("bodyFighterId", o.optString("baseFighterId", "goku_mid")),
                bodyCostume = o.optInt("bodyCostume", 0),
                importedBodyPak = o.optString("importedBodyPak", ""),
                hairFighterId = parts["hair"].orEmpty(),
                parts = parts,
                extraLayers = extraLayers,
                bodySizes = bodySizes,
                hairColorHex = o.optString("hairColorHex", ""),
                outfitColorHex = o.optString("outfitColorHex", ""),
                accentColorHex = o.optString("accentColorHex", ""),
                shadeFromId = o.optString("shadeFromId", ""),
                superSaiyanGlow = o.optInt("superSaiyanGlow", 0),
                previewPose = o.optInt("previewPose", 0),
                portraitPath = o.optString("portraitPath", ""),
                portraitFighterId = o.optString("portraitFighterId", ""),
                hudFighterId = o.optString("hudFighterId", ""),
                damagedLookSlug = o.optString("damagedLookSlug", ""),
                altCostumeLooks = altLooks,
                battleDamaged = o.optBoolean("battleDamaged", false),
                damageLevel = o.optInt("damageLevel", 0),
                bodyScale = o.optInt("bodyScale", 100),
                extraCostumeSlots = o.optInt("extraCostumeSlots", 1),
                transformForms = forms,
                transformEntries = transformEntries,
                fusionEntries = fusionEntries,
                stanceId = o.optString("stanceId", "goku_mid"),
                combatStyleId = o.optString("combatStyleId", "goku_mid"),
                kiBlastEffectsId = o.optString("kiBlastEffectsId", ""),
                zItems = zItems,
                animOverrides = animOverrides,
                rushSequence = o.optString("rushSequence", "Padrão (□×5)"),
                finishersId = o.optString("finishersId", "goku_mid"),
                chargedAttack = o.optString("chargedAttack", "Quebra-Guarda Pesada"),
                airCombo = o.optString("airCombo", "Sequência Aérea Rápida"),
                grabStyle = o.optString("grabStyle", "Arremesso Clássico"),
                defenseStyle = o.optString("defenseStyle", "Contra-Ataque Z"),
                blast1AId = o.optString("blast1AId", "b1_wild_sense"),
                blast1BId = o.optString("blast1BId", "b1_kaioken"),
                blast2AId = o.optString("blast2AId", "b2_kamehameha"),
                blast2BId = o.optString("blast2BId", "b2_meteor_smash"),
                ultimateId = o.optString("ultimateId", "ult_spirit_bomb"),
                blast1AName = o.optString("blast1AName", ""),
                blast1BName = o.optString("blast1BName", ""),
                blast2AName = o.optString("blast2AName", ""),
                blast2BName = o.optString("blast2BName", ""),
                ultimateName = o.optString("ultimateName", ""),
                blast1AFxId = o.optString("blast1AFxId", ""),
                blast1BFxId = o.optString("blast1BFxId", ""),
                blast2AFxId = o.optString("blast2AFxId", ""),
                blast2BFxId = o.optString("blast2BFxId", ""),
                ultimateFxId = o.optString("ultimateFxId", ""),
                blast1AColorHex = o.optString("blast1AColorHex", ""),
                blast1BColorHex = o.optString("blast1BColorHex", ""),
                blast2AColorHex = o.optString("blast2AColorHex", "#38BDF8"),
                blast2BColorHex = o.optString("blast2BColorHex", "#F59E0B"),
                ultimateColorHex = o.optString("ultimateColorHex", "#A855F7"),
                camBlast2AId = o.optString("camBlast2AId", ""),
                camBlast2BId = o.optString("camBlast2BId", ""),
                camUltimateInId = o.optString("camUltimateInId", ""),
                camUltimateLoopId = o.optString("camUltimateLoopId", ""),
                blast1ALab = StudioSkillLab.fromJson(o.optJSONObject("blast1ALab")),
                blast1BLab = StudioSkillLab.fromJson(o.optJSONObject("blast1BLab")),
                blast2ALab = StudioTechLab.fromJson(o.optJSONObject("blast2ALab")),
                blast2BLab = StudioTechLab.fromJson(o.optJSONObject("blast2BLab")),
                ultimateLab = StudioTechLab.fromJson(o.optJSONObject("ultimateLab")),
                effectScalePct = o.optInt("effectScalePct", 115),
                blast1Stocks = o.optInt("blast1Stocks", 2),
                blast2AKiBars = o.optInt("blast2AKiBars", 3),
                blast2BKiBars = o.optInt("blast2BKiBars", 3),
                ultimateKiBars = o.optInt("ultimateKiBars", 4),
                damageMultiplierPct = o.optInt("damageMultiplierPct", 120),
                auraFromId = o.optString("auraFromId", ""),
                auraStyle = o.optString("auraStyle", "Super Saiyajin"),
                auraColorHex = o.optString("auraColorHex", "#FACC15"),
                auraIntensityPct = o.optInt("auraIntensityPct", 100),
                voiceBaseId = o.optString("voiceBaseId", "goku_mid"),
                voiceShoutId = o.optString("voiceShoutId", "vegeta_scouter"),
                customVoiceBlast1 = o.optString("customVoiceBlast1", ""),
                customVoiceBlast2 = o.optString("customVoiceBlast2", ""),
                customVoiceUltimate = o.optString("customVoiceUltimate", ""),
                customVoiceIntro = o.optString("customVoiceIntro", ""),
                customVoiceVictory = o.optString("customVoiceVictory", ""),
                importedAnimPath = o.optString("importedAnimPath", ""),
                keyframes = kfs.ifEmpty { StudioCharacterSpec().keyframes },
                preservedWarriorLines = preserved,
            )
        }
    }
}

data class StudioStageSpec(
    val id: String = "",
    val name: String = "Arena Custom",
    val baseStageId: String = "wasteland",
    val importedPakPath: String = "",
    val customTexturePath: String = "",
    val skyPreset: String = "Dia Claro",
    val lightingHex: String = "#FFF3D6",
    val weatherPreset: String = "Limpo",
    val bgmTrack: String = "Batalha Clássica (Padrão)",
    val customBgmPath: String = "",
    val spawnDistancePct: Int = 100, // 60..160 %
    val arenaBoundsPct: Int = 100,   // 70..180 %
) {
    fun toJson(): JSONObject = JSONObject().apply {
        put("schema", "dragonrage_studio_stage_v1")
        put("id", id)
        put("name", name)
        put("baseStageId", baseStageId)
        put("importedPakPath", importedPakPath)
        put("customTexturePath", customTexturePath)
        put("skyPreset", skyPreset)
        put("lightingHex", lightingHex)
        put("weatherPreset", weatherPreset)
        put("bgmTrack", bgmTrack)
        put("customBgmPath", customBgmPath)
        put("spawnDistancePct", spawnDistancePct)
        put("arenaBoundsPct", arenaBoundsPct)
    }

    companion object {
        fun fromJson(o: JSONObject): StudioStageSpec = StudioStageSpec(
            id = o.optString("id", ""),
            name = o.optString("name", "Arena Custom"),
            baseStageId = o.optString("baseStageId", "wasteland"),
            importedPakPath = o.optString("importedPakPath", ""),
            customTexturePath = o.optString("customTexturePath", ""),
            skyPreset = o.optString("skyPreset", "Dia Claro"),
            lightingHex = o.optString("lightingHex", "#FFF3D6"),
            weatherPreset = o.optString("weatherPreset", "Limpo"),
            bgmTrack = o.optString("bgmTrack", "Batalha Clássica (Padrão)"),
            customBgmPath = o.optString("customBgmPath", ""),
            spawnDistancePct = o.optInt("spawnDistancePct", 100),
            arenaBoundsPct = o.optInt("arenaBoundsPct", 100),
        )
    }
}

data class StudioStageBase(
    val canonicalId: String,
    val displayName: String,
    val discStageIndex: Int, // BT3/BT4/BTBR base stage index for cloning/geometry inheritance
    val accentHex: String,
    val btbrOnly: Boolean = false,
)

object StudioCatalog {

    val fighters: List<StudioFighterBase> = listOf(
        StudioFighterBase("goku_mid", "Goku (Mid)", "Goku (Med)", 1),
        StudioFighterBase("goku_end", "Goku (End)", "Goku (End)", 3),
        StudioFighterBase("goku_ssj3", "Goku (End) SSJ3", "Goku (End) Super Saiyan 3", 6),
        StudioFighterBase("vegeta_scouter", "Vegeta (Scouter)", "Vegeta (Scouter)", 29),
        StudioFighterBase("vegeta_end", "Vegeta (2nd Form)", "Vegeta (2nd Form)", 34),
        StudioFighterBase("gohan_teen_ssj2", "Gohan (Teen) SSJ2", "Teen Gohan Super Saiyan 2", 16),
        StudioFighterBase("piccolo_end", "Piccolo (End)", "Piccolo (End)", 23),
        StudioFighterBase("trunks_sword", "Trunks (Sword)", "Trunks (Sword)", 39),
        StudioFighterBase("frieza_final", "Freeza (Final)", "Frieza Final Form", 94),
        StudioFighterBase("cell_perfect", "Cell (Perfeito)", "Perfect Cell", 107),
        StudioFighterBase("buu_kid", "Kid Buu", "Kid Buu", 117),
        StudioFighterBase("broly_lssj", "Broly (LSSJ)", "Broly Legendary Super Saiyan", 133),
        StudioFighterBase("gogeta_ssj4", "Gogeta SSJ4", "Gogeta Super Saiyan 4", 54),
        StudioFighterBase("vegito_ssj", "Super Vegito", "Super Vegito", 52),
        StudioFighterBase("bardock", "Bardock", "Bardock", 73),
        StudioFighterBase("great_ape", "Oozaru (Gigante)", "Great Ape", 12, isGiant = true),
        // BT4 exclusive roster overrides (real BT4 disc IDs in pzs4us1/00003.bin)
        StudioFighterBase("bt4_beerus", "Beerus (BT4)", "King Vegeta", 71, bt4Only = true),
        StudioFighterBase("bt4_goku_black", "Goku Black (BT4)", "Frieza Soldier", 99, bt4Only = true),
        StudioFighterBase("bt4_jiren", "Jiren (BT4)", "Akuman", 151, bt4Only = true),
    )

    fun fightersFor(game: Game): List<StudioFighterBase> = fighters.filter { f ->
        when (game) {
            Game.BT4 -> !f.btbrOnly
            Game.BTBR -> !f.bt4Only
            else -> !f.bt4Only && !f.btbrOnly
        }
    }

    val powers: List<StudioPowerOption> = listOf(
        // Blast 1 (L2+○, L2+↑/↓+○)
        StudioPowerOption("b1_wild_sense", "Sentido Selvagem (Wild Sense)", PowerSlotType.BLAST1, "Goku (Med)", 1, 0, 2, 0),
        StudioPowerOption("b1_kaioken", "Kaioken (Impulso de Ataque)", PowerSlotType.BLAST1, "Goku (Early)", 0, 1, 2, 0),
        StudioPowerOption("b1_instant_tx", "Teletransporte Instantâneo", PowerSlotType.BLAST1, "Goku (End)", 3, 0, 2, 0),
        StudioPowerOption("b1_afterimage", "Ataque Pós-Imagem (Afterimage)", PowerSlotType.BLAST1, "Teen Gohan Super Saiyan 2", 16, 0, 2, 0),
        StudioPowerOption("b1_explosive_wave", "Onda Explosiva", PowerSlotType.BLAST1, "Vegeta (Scouter)", 29, 0, 2, 0),
        StudioPowerOption("b1_full_power", "Poder Máximo (Full Power)", PowerSlotType.BLAST1, "Broly Legendary Super Saiyan", 133, 1, 3, 0),
        StudioPowerOption("b1_giant_roar", "Rugido Colossal (Exclusivo Gigante)", PowerSlotType.BLAST1, "Great Ape", 12, 0, 2, 0, requiresGiant = true),
        // Blast 2 (L2+△, L2+↑/↓+△)
        StudioPowerOption("b2_kamehameha", "Kamehameha", PowerSlotType.BLAST2, "Goku (Med)", 1, 0, 3, 7500),
        StudioPowerOption("b2_meteor_smash", "Impacto Meteoro (Rush)", PowerSlotType.BLAST2, "Goku (Med)", 1, 1, 3, 8200),
        StudioPowerOption("b2_galick_gun", "Galick Ho", PowerSlotType.BLAST2, "Vegeta (Scouter)", 29, 0, 3, 7800),
        StudioPowerOption("b2_big_bang", "Ataque Big Bang", PowerSlotType.BLAST2, "Vegeta (2nd Form)", 34, 0, 3, 8600),
        StudioPowerOption("b2_special_beam", "Makankosappo", PowerSlotType.BLAST2, "Piccolo (End)", 23, 0, 3, 8400),
        StudioPowerOption("b2_burning_attack", "Ataque Ardente", PowerSlotType.BLAST2, "Trunks (Sword)", 39, 0, 3, 7900),
        StudioPowerOption("b2_death_beam", "Raio da Morte", PowerSlotType.BLAST2, "Frieza Final Form", 94, 0, 2, 6800),
        StudioPowerOption("b2_giant_mouth", "Chou Makouhou Colossal (Gigante)", PowerSlotType.BLAST2, "Great Ape", 12, 0, 3, 9500, requiresGiant = true),
        // Ultimate (L2+↓+△)
        StudioPowerOption("ult_spirit_bomb", "Genki Dama (Spirit Bomb)", PowerSlotType.ULTIMATE, "Goku (Med)", 1, 0, 4, 15000),
        StudioPowerOption("ult_final_flash", "Resplendor Final (Final Flash)", PowerSlotType.ULTIMATE, "Vegeta (2nd Form)", 34, 0, 4, 15500),
        StudioPowerOption("ult_father_son", "Kamehameha Pai e Filho", PowerSlotType.ULTIMATE, "Teen Gohan Super Saiyan 2", 16, 0, 4, 16500),
        StudioPowerOption("ult_dragon_fist", "Punho do Dragão (Dragon Fist)", PowerSlotType.ULTIMATE, "Goku (End) Super Saiyan 3", 6, 0, 4, 16800),
        StudioPowerOption("ult_solar_kame", "Kamehameha Solar", PowerSlotType.ULTIMATE, "Perfect Cell", 107, 0, 4, 16200),
        StudioPowerOption("ult_omega_blaster", "Omega Blaster", PowerSlotType.ULTIMATE, "Broly Legendary Super Saiyan", 133, 0, 4, 17000),
        StudioPowerOption("ult_big_bang_kame", "Big Bang Kamehameha", PowerSlotType.ULTIMATE, "Gogeta Super Saiyan 4", 54, 0, 5, 18500),
        StudioPowerOption("ult_giant_super", "Super Galick Colossal (Gigante)", PowerSlotType.ULTIMATE, "Great Ape", 12, 0, 4, 16000, requiresGiant = true),
    )

    val colors: List<StudioColorOption> = listOf(
        StudioColorOption("ki_cyan", "Azul Ki", "#38BDF8", Color(0xFF38BDF8)),
        StudioColorOption("ssj_gold", "Dourado SSJ", "#FACC15", Color(0xFFFACC15)),
        StudioColorOption("kaioken_red", "Vermelho Kaioken", "#EF4444", Color(0xFFEF4444)),
        StudioColorOption("broly_green", "Verde Lendário", "#22C55E", Color(0xFF22C55E)),
        StudioColorOption("galick_purple", "Roxo Galick", "#A855F7", Color(0xFFA855F7)),
        StudioColorOption("rose_pink", "Rosa Rosé", "#EC4899", Color(0xFFEC4899)),
        StudioColorOption("ui_silver", "Prata Instinto", "#E2E8F0", Color(0xFFE2E8F0)),
        StudioColorOption("flame_orange", "Laranja Solar", "#F97316", Color(0xFFF97316)),
    )

    val appearanceColors: List<StudioColorOption> = listOf(
        StudioColorOption("orig", "Original", "", Color(0xFF64748B)),
        StudioColorOption("ssj_gold", "Dourado", "#FACC15", Color(0xFFFACC15)),
        StudioColorOption("blue_god", "Azul Divino", "#2563EB", Color(0xFF2563EB)),
        StudioColorOption("crimson", "Vermelho", "#DC2626", Color(0xFFDC2626)),
        StudioColorOption("rose", "Rosé", "#EC4899", Color(0xFFEC4899)),
        StudioColorOption("emerald", "Verde", "#16A34A", Color(0xFF16A34A)),
        StudioColorOption("violet", "Roxo", "#9333EA", Color(0xFF9333EA)),
        StudioColorOption("silver", "Prata", "#E2E8F0", Color(0xFFE2E8F0)),
        StudioColorOption("obsidian", "Preto", "#1E293B", Color(0xFF1E293B)),
    )

    val previewPoses = listOf("Combate", "Carregar Ki", "Ataque", "Especial", "Vitória")

    val auraStyles = listOf("Clássica", "Super Saiyajin", "Kaioken", "Deus / Blue", "Instinto Superior", "Lendário Verde", "Energia Negra")
    val rushSequences = listOf("Padrão (□×5)", "Combo Rápido (□×4+△)", "Sequência Pesada (□×3+△△)", "Pressão Saiyajin (□×5+Vanish)")
    val chargedAttacks = listOf("Quebra-Guarda Pesada", "Gancho Ascendente", "Chute Giratório", "Soco Sônico")
    val airCombos = listOf("Sequência Aérea Rápida", "Esmagamento Descendente", "Combo Meteoro Aéreo")
    val grabStyles = listOf("Arremesso Clássico", "Giro de Cauda / Impacto", "Lançamento com Ki")
    val defenseStyles = listOf("Contra-Ataque Z", "Guarda Reforçada", "Esquiva Sônica")

    val stageBases: List<StudioStageBase> = listOf(
        StudioStageBase("wasteland", "Terras Áridas (Wasteland)", 0, "#D97706"),
        StudioStageBase("kami_lookout", "Templo de Kami", 4, "#38BDF8"),
        StudioStageBase("namek", "Planeta Namek", 2, "#22C55E"),
        StudioStageBase("world_tournament", "Torneio de Artes Marciais", 5, "#FACC15"),
        StudioStageBase("cell_games", "Arena dos Jogos de Cell", 6, "#A3E635"),
        StudioStageBase("hyperbolic", "Sala do Tempo", 7, "#E2E8F0"),
        StudioStageBase("destroyed_city", "Cidade em Ruínas", 8, "#EF4444"),
        StudioStageBase("space", "Órbita do Planeta Vegeta", 10, "#818CF8"),
        // BTBR Beta 5 exclusive arenas (real 76-stage 4-bucket disc IDs)
        StudioStageBase("btbr_top", "Torneio do Poder (Beta 5)", 40, "#A855F7", btbrOnly = true),
        StudioStageBase("btbr_beerus", "Planeta Beerus (Beta 5)", 48, "#38BDF8", btbrOnly = true),
        StudioStageBase("btbr_red_ribbon", "Base Red Ribbon (Beta 5)", 59, "#EF4444", btbrOnly = true),
    )

    fun stageBasesFor(game: Game): List<StudioStageBase> = stageBases.filter { s ->
        !s.btbrOnly || game == Game.BTBR
    }

    val skyPresets = listOf("Dia Claro", "Pôr do Sol", "Noite Estrelada", "Tempestade Vermelha", "Namek Esmeralda", "Vazio Cósmico")
    val weatherPresets = listOf("Limpo", "Vento e Poeira", "Raios / Trovoada", "Brasas / Fogo", "Neve / Neblina")
    val bgmTracks = listOf(
        "Batalha Clássica (Padrão)",
        "Confronto Saiyajin (Intenso)",
        "Torneio Mundial (Ritmo Rápido)",
        "Batalha em Namek (Épico)",
        "Clímax Final (Boss Theme)",
    )

    val partSlots12: List<Pair<String, String>> = listOf(
        "hair" to "Hair",
        "head" to "Head",
        "face" to "Face",
        "chest" to "Chest",
        "waist" to "Waist",
        "upperarms" to "Upper Arms",
        "forearms" to "Forearms",
        "hands" to "Hands",
        "hips" to "Hips",
        "shins" to "Shins",
        "feet" to "Feet",
        "accessories" to "Accessories",
    )

    val extraLayerSlots13: List<String> = listOf(
        "hair", "head", "face", "chest", "waist", "upperarms", "forearms",
        "hands", "hips", "shins", "feet", "accessories", "tail",
    )

    val animCategories8: List<Pair<String, String>> = listOf(
        "anim_move" to "Move & Fly",
        "anim_charge" to "Ki Charge",
        "anim_ki" to "Ki Blasts",
        "anim_grab" to "Grabs & Throws",
        "anim_guard" to "Guard & Dodge",
        "anim_intro" to "Intro",
        "anim_victory" to "Victory",
        "anim_taunt" to "Taunt",
    )

    val zItemPresets: List<StudioZItemPreset> = listOf(
        StudioZItemPreset(0, "None"),
        StudioZItemPreset(1, "Health +1"),
        StudioZItemPreset(2, "Health +2"),
        StudioZItemPreset(3, "Health +3"),
        StudioZItemPreset(10, "Attack +1"),
        StudioZItemPreset(11, "Attack +2"),
        StudioZItemPreset(12, "Attack +3"),
        StudioZItemPreset(13, "Defense +1"),
        StudioZItemPreset(14, "Defense +2"),
        StudioZItemPreset(15, "Defense +3"),
        StudioZItemPreset(16, "Ki +1"),
        StudioZItemPreset(17, "Ki +2"),
        StudioZItemPreset(18, "Ki +3"),
        StudioZItemPreset(19, "Super +1"),
        StudioZItemPreset(20, "Super +2"),
        StudioZItemPreset(21, "Super +3"),
        StudioZItemPreset(22, "Ultimate +1"),
        StudioZItemPreset(23, "Ultimate +2"),
        StudioZItemPreset(24, "Ultimate +3"),
        StudioZItemPreset(45, "Ki Charge Up"),
        StudioZItemPreset(55, "Super Armor"),
        StudioZItemPreset(62, "Halo"),
        StudioZItemPreset(90, "Serious!"),
        StudioZItemPreset(95, "King Kai Training"),
    )

    /** Exact BT3 -> BT4 fighter ID translation table matching bt4/port/src/plat_mods.c bt3_to_bt4(). */
    fun bt3ToBt4Id(id: Int): Int = when (id) {
        34 -> 31; 35 -> 32; 57 -> 165; 59 -> 191; 64 -> 196; 68 -> 177; 69 -> 179
        70 -> 178; 71 -> 167; 72 -> 168; 74 -> 173; 76 -> 172; 78 -> 169; 79 -> 184
        81 -> 170; 85 -> 79; 98 -> 222; 99 -> 223; 104 -> 185; 108 -> 107; 110 -> 193
        113 -> 192; 118 -> 182; 119 -> 183; 122 -> 171; 125 -> 186; 131 -> 188; 132 -> 189
        133 -> 190; 134 -> 187; 135 -> 166; 139 -> 195; 146 -> 197; 149 -> 181; 150 -> 175
        151 -> 174; 154 -> 180; 157 -> 176; 158 -> 194
        else -> id
    }

    fun fighterById(id: String): StudioFighterBase = fighters.firstOrNull { it.canonicalId == id } ?: fighters.first()
    fun fighterByBt3Id(bt3Id: Int): StudioFighterBase? = fighters.firstOrNull { !it.bt4Only && it.bt3Id == bt3Id }
    fun fighterByGameId(id: Int, game: Game): StudioFighterBase? =
        fightersFor(game).firstOrNull { it.idFor(game) == id } ?: fighterByBt3Id(id)
    fun powerById(id: String): StudioPowerOption = powers.firstOrNull { it.canonicalId == id } ?: powers.first()
    fun stageBaseById(id: String): StudioStageBase = stageBases.firstOrNull { it.canonicalId == id } ?: stageBases.first()

    /** Structural compatibility guard: prevents equipping Giant-only moves on non-giant fighters (zero crash guarantee). */
    fun isPowerCompatible(fighter: StudioFighterBase, power: StudioPowerOption): Boolean {
        if (power.requiresGiant && !fighter.isGiant) return false
        return true
    }

    fun parseColor(hex: String, fallback: Color = Color(0xFFFACC15)): Color = runCatching {
        Color(android.graphics.Color.parseColor(hex))
    }.getOrDefault(fallback)
}

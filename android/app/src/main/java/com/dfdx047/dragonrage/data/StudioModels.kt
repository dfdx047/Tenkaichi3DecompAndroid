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
)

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
)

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

data class StudioCharacterSpec(
    val id: String = "",
    val name: String = "Guerreiro Custom",
    val baseFighterId: String = "goku_mid",
    val bodyFighterId: String = "goku_mid",
    val importedBodyPak: String = "",      // "" = disc fighter body, else "imported_body.pak" inside Addon folder
    val hairFighterId: String = "",        // "" = original hair of bodyFighterId
    val hairColorHex: String = "",         // "" = original hair color, else #RRGGBB live texture paint
    val outfitColorHex: String = "",       // "" = original gi/armor color, else #RRGGBB live texture paint
    val accentColorHex: String = "",       // "" = original secondary/boots/belt color
    val previewPose: Int = 0,              // 0=Combate, 1=Carregar Ki, 2=Ataque, 3=Especial, 4=Vitória
    val portraitPath: String = "",
    val battleDamaged: Boolean = false,
    val damageLevel: Int = 0, // 0 normal, 1 leve, 2 médio, 3 severo
    val bodyScale: Int = 100, // 50..200 %
    val extraCostumeSlots: Int = 1,
    val transformForms: List<String> = emptyList(),
    // Combos & Defense
    val stanceId: String = "goku_mid",
    val combatStyleId: String = "goku_mid",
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
    // Power customization
    val blast2AColorHex: String = "#38BDF8",
    val blast2BColorHex: String = "#F59E0B",
    val ultimateColorHex: String = "#A855F7",
    val effectScalePct: Int = 115, // 60..200 %
    val blast1Stocks: Int = 2,     // 1..5
    val blast2AKiBars: Int = 3,    // 1..5
    val blast2BKiBars: Int = 3,    // 1..5
    val ultimateKiBars: Int = 4,   // 1..5
    val damageMultiplierPct: Int = 120, // 50..300 %
    // Aura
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
) {
    fun toJson(): JSONObject = JSONObject().apply {
        put("schema", "dragonrage_studio_char_v1")
        put("id", id)
        put("name", name)
        put("baseFighterId", baseFighterId)
        put("bodyFighterId", bodyFighterId)
        put("importedBodyPak", importedBodyPak)
        put("hairFighterId", hairFighterId)
        put("hairColorHex", hairColorHex)
        put("outfitColorHex", outfitColorHex)
        put("accentColorHex", accentColorHex)
        put("previewPose", previewPose)
        put("portraitPath", portraitPath)
        put("battleDamaged", battleDamaged)
        put("damageLevel", damageLevel)
        put("bodyScale", bodyScale)
        put("extraCostumeSlots", extraCostumeSlots)
        put("transformForms", JSONArray(transformForms))
        put("stanceId", stanceId)
        put("combatStyleId", combatStyleId)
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
        put("blast2AColorHex", blast2AColorHex)
        put("blast2BColorHex", blast2BColorHex)
        put("ultimateColorHex", ultimateColorHex)
        put("effectScalePct", effectScalePct)
        put("blast1Stocks", blast1Stocks)
        put("blast2AKiBars", blast2AKiBars)
        put("blast2BKiBars", blast2BKiBars)
        put("ultimateKiBars", ultimateKiBars)
        put("damageMultiplierPct", damageMultiplierPct)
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
                baseFighterId = o.optString("baseFighterId", "goku_mid"),
                bodyFighterId = o.optString("bodyFighterId", o.optString("baseFighterId", "goku_mid")),
                importedBodyPak = o.optString("importedBodyPak", ""),
                hairFighterId = o.optString("hairFighterId", ""),
                hairColorHex = o.optString("hairColorHex", ""),
                outfitColorHex = o.optString("outfitColorHex", ""),
                accentColorHex = o.optString("accentColorHex", ""),
                previewPose = o.optInt("previewPose", 0),
                portraitPath = o.optString("portraitPath", ""),
                battleDamaged = o.optBoolean("battleDamaged", false),
                damageLevel = o.optInt("damageLevel", 0),
                bodyScale = o.optInt("bodyScale", 100),
                extraCostumeSlots = o.optInt("extraCostumeSlots", 1),
                transformForms = forms,
                stanceId = o.optString("stanceId", "goku_mid"),
                combatStyleId = o.optString("combatStyleId", "goku_mid"),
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
                blast2AColorHex = o.optString("blast2AColorHex", "#38BDF8"),
                blast2BColorHex = o.optString("blast2BColorHex", "#F59E0B"),
                ultimateColorHex = o.optString("ultimateColorHex", "#A855F7"),
                effectScalePct = o.optInt("effectScalePct", 115),
                blast1Stocks = o.optInt("blast1Stocks", 2),
                blast2AKiBars = o.optInt("blast2AKiBars", 3),
                blast2BKiBars = o.optInt("blast2BKiBars", 3),
                ultimateKiBars = o.optInt("ultimateKiBars", 4),
                damageMultiplierPct = o.optInt("damageMultiplierPct", 120),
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
    )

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
    )

    val skyPresets = listOf("Dia Claro", "Pôr do Sol", "Noite Estrelada", "Tempestade Vermelha", "Namek Esmeralda", "Vazio Cósmico")
    val weatherPresets = listOf("Limpo", "Vento e Poeira", "Raios / Trovoada", "Brasas / Fogo", "Neve / Neblina")
    val bgmTracks = listOf(
        "Batalha Clássica (Padrão)",
        "Confronto Saiyajin (Intenso)",
        "Torneio Mundial (Ritmo Rápido)",
        "Batalha em Namek (Épico)",
        "Clímax Final (Boss Theme)",
    )

    fun fighterById(id: String): StudioFighterBase = fighters.firstOrNull { it.canonicalId == id } ?: fighters.first()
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

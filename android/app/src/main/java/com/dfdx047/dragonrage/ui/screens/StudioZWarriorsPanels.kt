// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Bolt
import androidx.compose.material.icons.rounded.CameraAlt
import androidx.compose.material.icons.rounded.ContentCopy
import androidx.compose.material.icons.rounded.Delete
import androidx.compose.material.icons.rounded.Download
import androidx.compose.material.icons.rounded.Image
import androidx.compose.material.icons.rounded.Person
import androidx.compose.material.icons.rounded.Shuffle
import androidx.compose.material.icons.rounded.SportsMartialArts
import androidx.compose.material.icons.rounded.Tune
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
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.PowerSlotType
import com.dfdx047.dragonrage.data.StudioCatalog
import com.dfdx047.dragonrage.data.StudioCharacterSpec
import com.dfdx047.dragonrage.data.StudioExtraLayer
import com.dfdx047.dragonrage.data.StudioFighterBase
import com.dfdx047.dragonrage.data.StudioFusionSlot
import com.dfdx047.dragonrage.data.StudioSkillLab
import com.dfdx047.dragonrage.data.StudioTechLab
import com.dfdx047.dragonrage.data.StudioTransformSlot
import com.dfdx047.dragonrage.ui.components.AntiTrapSlider
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.theme.Dbz

@Composable
private fun ParityCard(
    title: String,
    icon: ImageVector,
    accent: Color = Dbz.SaiyanGold,
    content: @Composable () -> Unit,
) {
    Card(
        colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainer),
        shape = RoundedCornerShape(14.dp),
        border = BorderStroke(1.dp, accent.copy(alpha = 0.25f)),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Column(Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                Icon(icon, null, tint = accent, modifier = Modifier.size(18.dp))
                Text(title, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Black, color = accent)
            }
            content()
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun CompactFighterRow(
    label: String,
    selectedId: String,
    allowDefaultLabel: String? = null,
    limit: Int = 10,
    gameName: String = "BT3",
    onSelect: (String) -> Unit,
) {
    val gameEnum = when (gameName.uppercase()) {
        "BT4" -> com.dfdx047.dragonrage.data.Game.BT4
        "BTBR" -> com.dfdx047.dragonrage.data.Game.BTBR
        else -> com.dfdx047.dragonrage.data.Game.BT3
    }
    Text(label, style = MaterialTheme.typography.labelLarge, fontWeight = FontWeight.Bold)
    FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
        if (allowDefaultLabel != null) {
            FilterChip(
                selected = selectedId.isBlank(),
                onClick = { onSelect("") },
                label = { Text(allowDefaultLabel, style = MaterialTheme.typography.labelSmall) },
                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
            )
        }
        StudioCatalog.fightersFor(gameEnum).take(limit).forEach { f ->
            FilterChip(
                selected = selectedId == f.canonicalId,
                onClick = { onSelect(f.canonicalId) },
                label = { Text(f.displayName, style = MaterialTheme.typography.labelSmall) },
                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
            )
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun CompactColorRow(
    label: String,
    selectedHex: String,
    allowOriginal: Boolean = true,
    onSelect: (String) -> Unit,
) {
    Text(label, style = MaterialTheme.typography.labelLarge, fontWeight = FontWeight.Bold)
    val palette = if (allowOriginal) StudioCatalog.appearanceColors else StudioCatalog.colors
    FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
        palette.forEach { c ->
            FilterChip(
                selected = selectedHex.equals(c.hex, ignoreCase = true),
                onClick = { onSelect(c.hex) },
                label = { Text(c.label, style = MaterialTheme.typography.labelSmall) },
                leadingIcon = { Box(Modifier.size(10.dp).clip(CircleShape).background(c.color)) },
                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
            )
        }
    }
}

/**
 * TAB 0 — 100% Z Warriors Base, Identity, 12 Body Parts + 4 Extra Layers, 8 Proportions & Colors/Glow.
 * Organized into 4 clean sub-chips so there is zero endless scroll and zero truncated text.
 */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun StudioBaseBodyParityPanel(
    gameName: String,
    charSpec: StudioCharacterSpec,
    savedChars: List<StudioCharacterSpec>,
    onCharChange: (StudioCharacterSpec) -> Unit,
    onNewChar: () -> Unit,
    onDeleteChar: (String) -> Unit,
    onPickPortrait: () -> Unit,
    onCapture3DPortrait: () -> Unit,
    onOpenPakImporter: () -> Unit,
) {
    var subTab by rememberSaveable { mutableIntStateOf(0) }
    val subTabs = listOf(
        R.string.zw_sub_identity,
        R.string.zw_sub_parts,
        R.string.zw_sub_sizes,
        R.string.zw_sub_colors,
    )

    // Sub-chip bar
    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
        subTabs.forEachIndexed { idx, resId ->
            FilterChip(
                selected = subTab == idx,
                onClick = { subTab = idx },
                label = { Text(stringResource(resId), fontWeight = FontWeight.Bold, style = MaterialTheme.typography.labelMedium) },
                colors = FilterChipDefaults.filterChipColors(
                    selectedContainerColor = Dbz.SaiyanGold,
                    selectedLabelColor = Color.Black,
                ),
                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
            )
        }
    }

    when (subTab) {
        0 -> {
            // === SUB 0: IDENTITY, IMPORT, PORTRAITS, COSTUME & BATTLE DAMAGE ===
            ParityCard("Addons ($gameName)", Icons.Rounded.Person, Dbz.SaiyanGold) {
                Button(
                    onClick = onOpenPakImporter,
                    colors = ButtonDefaults.buttonColors(containerColor = Dbz.SaiyanGold, contentColor = Color.Black),
                    modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(10.dp)),
                ) {
                    Icon(Icons.Rounded.Download, null, Modifier.size(18.dp))
                    Spacer(Modifier.width(6.dp))
                    Text(stringResource(R.string.studio_import_pak_btn), fontWeight = FontWeight.Black)
                }
                if (charSpec.importedBodyPak.isNotBlank()) {
                    Surface(
                        color = Dbz.ShenronGreen.copy(alpha = 0.16f),
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(1.dp, Dbz.ShenronGreen.copy(alpha = 0.6f)),
                        modifier = Modifier.fillMaxWidth(),
                    ) {
                        Row(
                            Modifier.fillMaxWidth().padding(horizontal = 10.dp, vertical = 6.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            Text(
                                stringResource(R.string.studio_import_active_badge, charSpec.importedBodyPak),
                                style = MaterialTheme.typography.labelSmall,
                                fontWeight = FontWeight.Bold,
                                color = Dbz.ShenronGreen,
                                modifier = Modifier.weight(1f),
                            )
                            OutlinedButton(
                                onClick = { onCharChange(charSpec.copy(importedBodyPak = "")) },
                                contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                            ) {
                                Text(stringResource(R.string.studio_import_clear_body), style = MaterialTheme.typography.labelSmall)
                            }
                        }
                    }
                }
                if (charSpec.preservedWarriorLines.isNotEmpty()) {
                    Text(
                        stringResource(R.string.zw_preserved_badge, charSpec.preservedWarriorLines.size),
                        style = MaterialTheme.typography.labelSmall,
                        color = Dbz.KiBlue,
                    )
                }
                FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    OutlinedButton(onClick = onNewChar, modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp))) {
                        Text("+ Addon")
                    }
                    savedChars.forEach { c ->
                        FilterChip(
                            selected = c.id == charSpec.id,
                            onClick = { onCharChange(c) },
                            label = { Text(c.name, style = MaterialTheme.typography.labelSmall) },
                            trailingIcon = {
                                Icon(
                                    Icons.Rounded.Delete,
                                    contentDescription = c.name,
                                    modifier = Modifier.size(15.dp).clickable { onDeleteChar(c.id) },
                                )
                            },
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                        )
                    }
                }
            }

            ParityCard(stringResource(R.string.zw_sub_identity), Icons.Rounded.Image, Dbz.KiBlue) {
                OutlinedTextField(
                    value = charSpec.name,
                    onValueChange = { onCharChange(charSpec.copy(name = it)) },
                    label = { Text("Name") },
                    singleLine = true,
                    modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(10.dp)),
                )
                OutlinedTextField(
                    value = charSpec.title,
                    onValueChange = { onCharChange(charSpec.copy(title = it)) },
                    label = { Text(stringResource(R.string.zw_title_label)) },
                    singleLine = true,
                    modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(10.dp)),
                )
                CompactFighterRow("Body & Skeleton (ISO)", charSpec.bodyFighterId, limit = 20, gameName = gameName) { fId ->
                    onCharChange(charSpec.copy(baseFighterId = fId, bodyFighterId = fId))
                }
                Text(stringResource(R.string.zw_body_costume), style = MaterialTheme.typography.labelLarge, fontWeight = FontWeight.Bold)
                val maxCostume = if (gameName.equals("BTBR", ignoreCase = true)) 10 else 4
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    (0..maxCostume).forEach { cIdx ->
                        FilterChip(
                            selected = charSpec.bodyCostume == cIdx,
                            onClick = { onCharChange(charSpec.copy(bodyCostume = cIdx)) },
                            label = {
                                Text(
                                    if (cIdx == 0) stringResource(R.string.zw_costume_default)
                                    else "${cIdx}P",
                                    style = MaterialTheme.typography.labelSmall,
                                )
                            },
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
                        )
                    }
                }
                Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    OutlinedButton(
                        onClick = onPickPortrait,
                        modifier = Modifier.weight(1f).gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Icon(Icons.Rounded.Image, null, Modifier.size(16.dp))
                        Spacer(Modifier.width(4.dp))
                        Text(if (charSpec.portraitPath.isNotBlank()) "PNG/JPG ✓" else "PNG/JPG", style = MaterialTheme.typography.labelSmall)
                    }
                    Button(
                        onClick = onCapture3DPortrait,
                        colors = ButtonDefaults.buttonColors(containerColor = Dbz.KiBlue, contentColor = Color.Black),
                        modifier = Modifier.weight(1f).gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Icon(Icons.Rounded.CameraAlt, null, Modifier.size(16.dp))
                        Spacer(Modifier.width(4.dp))
                        Text(stringResource(R.string.studio_capture_3d_portrait), style = MaterialTheme.typography.labelSmall, fontWeight = FontWeight.Bold)
                    }
                }
                CompactFighterRow(
                    label = stringResource(R.string.zw_portrait_fighter),
                    selectedId = charSpec.portraitFighterId,
                    allowDefaultLabel = stringResource(R.string.zw_same_as_body),
                    limit = 10,
                ) { onCharChange(charSpec.copy(portraitFighterId = it)) }
                CompactFighterRow(
                    label = stringResource(R.string.zw_hud_fighter),
                    selectedId = charSpec.hudFighterId,
                    allowDefaultLabel = stringResource(R.string.zw_same_as_body),
                    limit = 10,
                ) { onCharChange(charSpec.copy(hudFighterId = it)) }
                HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.35f))
                Text(stringResource(R.string.zw_damage_mode), style = MaterialTheme.typography.labelLarge, fontWeight = FontWeight.Bold)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp)) {
                    listOf(
                        0 to R.string.zw_dmg_own,
                        1 to R.string.zw_dmg_scuffed,
                        2 to R.string.zw_dmg_torn,
                        3 to R.string.zw_dmg_clean,
                    ).forEach { (lvl, lbl) ->
                        FilterChip(
                            selected = charSpec.damageLevel == lvl,
                            onClick = { onCharChange(charSpec.copy(damageLevel = lvl, battleDamaged = lvl in 1..2)) },
                            label = { Text(stringResource(lbl), style = MaterialTheme.typography.labelSmall) },
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
                        )
                    }
                }
                if (savedChars.size > 1) {
                    Text(stringResource(R.string.zw_alt_looks_title), style = MaterialTheme.typography.labelLarge, fontWeight = FontWeight.Bold)
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                        FilterChip(
                            selected = charSpec.damagedLookSlug.isBlank(),
                            onClick = { onCharChange(charSpec.copy(damagedLookSlug = "")) },
                            label = { Text("Damaged: ${stringResource(R.string.zw_dmg_own)}", style = MaterialTheme.typography.labelSmall) },
                        )
                        savedChars.filter { it.id != charSpec.id }.take(6).forEach { other ->
                            FilterChip(
                                selected = charSpec.damagedLookSlug == other.id,
                                onClick = { onCharChange(charSpec.copy(damagedLookSlug = other.id)) },
                                label = { Text("Damaged: ${other.name}", style = MaterialTheme.typography.labelSmall) },
                            )
                        }
                    }
                }
            }
        }
        1 -> {
            // === SUB 1: ALL 12 BODY PARTS + QUICK MACROS + 4 EXTRA LAYERS (INCL. TAIL) ===
            var activePartSlot by rememberSaveable { mutableStateOf("hair") }
            ParityCard(stringResource(R.string.zw_parts_12_title), Icons.Rounded.Tune, Dbz.SaiyanGold) {
                // Quick Macros (Whole Head, Whole Outfit, Randomize, Reset)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    OutlinedButton(
                        onClick = {
                            val src = charSpec.parts[activePartSlot]?.takeIf { it.isNotBlank() } ?: charSpec.bodyFighterId
                            val next = charSpec.parts.toMutableMap().apply {
                                put("hair", src); put("head", src); put("face", src)
                            }
                            onCharChange(charSpec.copy(parts = next, hairFighterId = src))
                        },
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
                    ) { Text(stringResource(R.string.zw_macro_whole_head), style = MaterialTheme.typography.labelSmall) }
                    OutlinedButton(
                        onClick = {
                            val src = charSpec.parts[activePartSlot]?.takeIf { it.isNotBlank() } ?: charSpec.bodyFighterId
                            val next = charSpec.parts.toMutableMap().apply {
                                listOf("chest", "waist", "upperarms", "forearms", "hands", "hips", "shins", "feet").forEach { put(it, src) }
                            }
                            onCharChange(charSpec.copy(parts = next))
                        },
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
                    ) { Text(stringResource(R.string.zw_macro_whole_outfit), style = MaterialTheme.typography.labelSmall) }
                    OutlinedButton(
                        onClick = {
                            val pool = StudioCatalog.fighters.filter { !it.isGiant }
                            val next = StudioCatalog.partSlots12.associate { (k, _) -> k to pool.random().canonicalId }
                            onCharChange(charSpec.copy(parts = next, hairFighterId = next["hair"].orEmpty()))
                        },
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
                    ) {
                        Icon(Icons.Rounded.Shuffle, null, Modifier.size(14.dp))
                        Spacer(Modifier.width(4.dp))
                        Text(stringResource(R.string.zw_macro_randomize), style = MaterialTheme.typography.labelSmall)
                    }
                    OutlinedButton(
                        onClick = { onCharChange(charSpec.copy(parts = emptyMap(), hairFighterId = "", extraLayers = emptyList())) },
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
                    ) { Text(stringResource(R.string.zw_macro_reset_parts), style = MaterialTheme.typography.labelSmall) }
                }

                // 12 Part Slot Selector
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(5.dp)) {
                    StudioCatalog.partSlots12.forEach { (key, label) ->
                        val assigned = charSpec.parts[key].orEmpty()
                        val display = if (assigned.isNotBlank()) "$label ✓" else label
                        FilterChip(
                            selected = activePartSlot == key,
                            onClick = { activePartSlot = key },
                            label = { Text(display, style = MaterialTheme.typography.labelSmall) },
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
                        )
                    }
                }
                CompactFighterRow(
                    label = "${StudioCatalog.partSlots12.firstOrNull { it.first == activePartSlot }?.second ?: activePartSlot}:",
                    selectedId = charSpec.parts[activePartSlot].orEmpty(),
                    allowDefaultLabel = stringResource(R.string.zw_same_as_body),
                    limit = 14,
                ) { fId ->
                    val next = charSpec.parts.toMutableMap()
                    if (fId.isBlank()) next.remove(activePartSlot) else next[activePartSlot] = fId
                    onCharChange(
                        charSpec.copy(
                            parts = next,
                            hairFighterId = if (activePartSlot == "hair") fId else charSpec.hairFighterId,
                        ),
                    )
                }
            }

            // 4 Extra Layers (extra1..extra4, including Tail!)
            ParityCard(stringResource(R.string.zw_extra_layers_title), Icons.Rounded.AutoAwesome, Dbz.KiBlue) {
                var activeExtraIdx by rememberSaveable { mutableIntStateOf(0) }
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp)) {
                    (0..3).forEach { i ->
                        val layer = charSpec.extraLayers.getOrNull(i)
                        val lbl = if (layer != null && layer.fighterId.isNotBlank()) "#${i + 1} (${layer.slot})" else "#${i + 1}"
                        FilterChip(
                            selected = activeExtraIdx == i,
                            onClick = { activeExtraIdx = i },
                            label = { Text(lbl, style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
                val curLayer = charSpec.extraLayers.getOrNull(activeExtraIdx) ?: StudioExtraLayer("tail", "")
                fun updateLayer(nextLayer: StudioExtraLayer) {
                    val list = MutableList(4) { i -> charSpec.extraLayers.getOrNull(i) ?: StudioExtraLayer("accessories", "") }
                    list[activeExtraIdx] = nextLayer
                    onCharChange(charSpec.copy(extraLayers = list))
                }
                FlowRow(horizontalArrangement = Arrangement.spacedBy(4.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    StudioCatalog.extraLayerSlots13.forEach { slot ->
                        FilterChip(
                            selected = curLayer.slot == slot,
                            onClick = { updateLayer(curLayer.copy(slot = slot)) },
                            label = { Text(slot, style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
                CompactFighterRow(
                    label = stringResource(R.string.zw_extra_layer_n, activeExtraIdx + 1),
                    selectedId = curLayer.fighterId,
                    allowDefaultLabel = stringResource(R.string.zw_none),
                    limit = 10,
                ) { fId -> updateLayer(curLayer.copy(fighterId = fId)) }
            }
        }
        2 -> {
            // === SUB 2: BODY SCALE + ALL 7 PROPORTION SLIDERS ===
            ParityCard(stringResource(R.string.zw_sizes_title), Icons.Rounded.Tune, Dbz.KiBlue) {
                AntiTrapSlider(
                    label = stringResource(R.string.zw_size_body, charSpec.bodyScale),
                    format = { "$it%" },
                    value = charSpec.bodyScale.coerceIn(50, 250),
                    range = 50..250,
                    step = 5,
                    accent = Dbz.SaiyanGold,
                    onChange = { onCharChange(charSpec.copy(bodyScale = it)) },
                )
                val sizeDefs = listOf(
                    "headsize" to R.string.zw_size_head,
                    "hairsize" to R.string.zw_size_hair,
                    "torsobuild" to R.string.zw_size_torso,
                    "armbuild" to R.string.zw_size_arms,
                    "legbuild" to R.string.zw_size_legs,
                    "handsize" to R.string.zw_size_hands,
                    "footsize" to R.string.zw_size_feet,
                )
                sizeDefs.forEach { (key, resId) ->
                    val cur = charSpec.bodySizes[key] ?: 100
                    AntiTrapSlider(
                        label = stringResource(resId, cur),
                        format = { "$it%" },
                        value = cur.coerceIn(50, 180),
                        range = 50..180,
                        step = 5,
                        accent = Dbz.KiBlue,
                        onChange = { v ->
                            val next = charSpec.bodySizes.toMutableMap().apply { put(key, v) }
                            onCharChange(charSpec.copy(bodySizes = next))
                        },
                    )
                }
            }
        }
        else -> {
            // === SUB 3: COLORS, AURA, BORROWED SHADING & SUPER SAIYAN GLOW ===
            ParityCard(stringResource(R.string.zw_sub_colors), Icons.Rounded.AutoAwesome, Dbz.SaiyanGold) {
                CompactColorRow("Hair", charSpec.hairColorHex) { onCharChange(charSpec.copy(hairColorHex = it)) }
                CompactColorRow("Outfit / Gi", charSpec.outfitColorHex) { onCharChange(charSpec.copy(outfitColorHex = it)) }
                CompactColorRow("Accent / Boots", charSpec.accentColorHex) { onCharChange(charSpec.copy(accentColorHex = it)) }
                HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.35f))
                CompactFighterRow(
                    label = stringResource(R.string.zw_aura_from),
                    selectedId = charSpec.auraFromId,
                    allowDefaultLabel = stringResource(R.string.zw_same_as_body),
                    limit = 10,
                ) { onCharChange(charSpec.copy(auraFromId = it)) }
                Text("Estilo da Aura (Tempo Real)", style = MaterialTheme.typography.labelLarge, fontWeight = FontWeight.Bold)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    listOf(
                        "Clássica",
                        "Super Saiyajin",
                        "SSJ2 / Raios",
                        "Deus / Chamas",
                        "Instinto Superior",
                        "Lendário / Bio",
                        "Sombria / Rosé",
                        "Desligada",
                    ).forEach { st ->
                        FilterChip(
                            selected = charSpec.auraStyle.equals(st, ignoreCase = true),
                            onClick = { onCharChange(charSpec.copy(auraStyle = st)) },
                            label = { Text(st, style = MaterialTheme.typography.labelSmall) },
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp)),
                        )
                    }
                }
                CompactColorRow("Aura Color", charSpec.auraColorHex, allowOriginal = false) {
                    onCharChange(charSpec.copy(auraColorHex = it))
                }
                AntiTrapSlider(
                    label = "Aura",
                    format = { "$it%" },
                    value = charSpec.auraIntensityPct.coerceIn(0, 200),
                    range = 0..200,
                    step = 10,
                    accent = Dbz.SaiyanGold,
                    onChange = { onCharChange(charSpec.copy(auraIntensityPct = it)) },
                )
                HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.35f))
                CompactFighterRow(
                    label = stringResource(R.string.zw_shade_from),
                    selectedId = charSpec.shadeFromId,
                    allowDefaultLabel = stringResource(R.string.zw_same_as_body),
                    limit = 10,
                ) { onCharChange(charSpec.copy(shadeFromId = it)) }
                Text(stringResource(R.string.zw_ssj_glow), style = MaterialTheme.typography.labelLarge, fontWeight = FontWeight.Bold)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp)) {
                    listOf(0 to R.string.zw_glow_auto, 1 to R.string.zw_glow_on, 2 to R.string.zw_glow_off).forEach { (mode, lbl) ->
                        FilterChip(
                            selected = charSpec.superSaiyanGlow == mode,
                            onClick = { onCharChange(charSpec.copy(superSaiyanGlow = mode)) },
                            label = { Text(stringResource(lbl), style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
            }
        }
    }
}

/**
 * TAB 1 — 100% Z Warriors Combat Style, Stats/Z-Items, 8 Animation Categories, 4 Transformations & 3 Fusions.
 */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun StudioCombatStatsParityPanel(
    charSpec: StudioCharacterSpec,
    onCharChange: (StudioCharacterSpec) -> Unit,
) {
    var subTab by rememberSaveable { mutableIntStateOf(0) }
    val subTabs = listOf(R.string.zw_sub_style, R.string.zw_sub_anims, R.string.zw_sub_forms)

    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
        subTabs.forEachIndexed { idx, resId ->
            FilterChip(
                selected = subTab == idx,
                onClick = { subTab = idx },
                label = { Text(stringResource(resId), fontWeight = FontWeight.Bold, style = MaterialTheme.typography.labelMedium) },
                colors = FilterChipDefaults.filterChipColors(
                    selectedContainerColor = Dbz.SaiyanGold,
                    selectedLabelColor = Color.Black,
                ),
                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
            )
        }
    }

    when (subTab) {
        0 -> {
            ParityCard(stringResource(R.string.zw_sub_style), Icons.Rounded.SportsMartialArts, Dbz.SaiyanGold) {
                CompactFighterRow("Stance", charSpec.stanceId, limit = 10) {
                    onCharChange(charSpec.copy(stanceId = it))
                }
                CompactFighterRow("Melee Moves", charSpec.baseFighterId, limit = 12) {
                    onCharChange(charSpec.copy(baseFighterId = it))
                }
                CompactFighterRow("Finishers", charSpec.finishersId, limit = 10) {
                    onCharChange(charSpec.copy(finishersId = it))
                }
                CompactFighterRow("Stats (HP / Atk / Def / Ki / DP)", charSpec.combatStyleId, limit = 12) {
                    onCharChange(charSpec.copy(combatStyleId = it))
                }
                CompactFighterRow(
                    label = stringResource(R.string.zw_ki_blasts),
                    selectedId = charSpec.kiBlastEffectsId,
                    allowDefaultLabel = stringResource(R.string.zw_same_as_body),
                    limit = 10,
                ) { onCharChange(charSpec.copy(kiBlastEffectsId = it)) }
            }

            // 4 Permanent Z-Items / Potara Stat Slots (mod.txt items=a,b,c,d)
            ParityCard(stringResource(R.string.zw_zitems_title), Icons.Rounded.AutoAwesome, Dbz.KiBlue) {
                var activeSlot by rememberSaveable { mutableIntStateOf(0) }
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp)) {
                    (0..3).forEach { idx ->
                        val itemId = charSpec.zItems.getOrElse(idx) { 0 }
                        val presetName = StudioCatalog.zItemPresets.firstOrNull { it.id == itemId }?.label ?: "#$itemId"
                        FilterChip(
                            selected = activeSlot == idx,
                            onClick = { activeSlot = idx },
                            label = { Text("${stringResource(R.string.zw_zitem_slot, idx + 1)}: $presetName", style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
                val curId = charSpec.zItems.getOrElse(activeSlot) { 0 }
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    StudioCatalog.zItemPresets.forEach { preset ->
                        FilterChip(
                            selected = curId == preset.id,
                            onClick = {
                                val next = MutableList(4) { i -> charSpec.zItems.getOrElse(i) { 0 } }
                                next[activeSlot] = preset.id
                                onCharChange(charSpec.copy(zItems = next))
                            },
                            label = { Text(preset.label, style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
            }
        }
        1 -> {
            // === ALL 8 ANIMATION CATEGORY OVERRIDES ===
            var activeCat by rememberSaveable { mutableStateOf("anim_move") }
            ParityCard(stringResource(R.string.zw_anims_title), Icons.Rounded.SportsMartialArts, Dbz.KiBlue) {
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(5.dp)) {
                    StudioCatalog.animCategories8.forEach { (key, label) ->
                        val assigned = charSpec.animOverrides[key].orEmpty()
                        FilterChip(
                            selected = activeCat == key,
                            onClick = { activeCat = key },
                            label = { Text(if (assigned.isNotBlank()) "$label ✓" else label, style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
                CompactFighterRow(
                    label = StudioCatalog.animCategories8.firstOrNull { it.first == activeCat }?.second ?: activeCat,
                    selectedId = charSpec.animOverrides[activeCat].orEmpty(),
                    allowDefaultLabel = stringResource(R.string.zw_same_as_body),
                    limit = 12,
                ) { fId ->
                    val next = charSpec.animOverrides.toMutableMap()
                    if (fId.isBlank()) next.remove(activeCat) else next[activeCat] = fId
                    onCharChange(charSpec.copy(animOverrides = next))
                }
            }
        }
        else -> {
            // === 4 TRANSFORMATIONS (form1..4) + 3 FUSIONS (fusion1..3) ===
            var activeFormIdx by rememberSaveable { mutableIntStateOf(0) }
            ParityCard(stringResource(R.string.zw_forms_title), Icons.Rounded.AutoAwesome, Dbz.SaiyanGold) {
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp)) {
                    (0..3).forEach { i ->
                        val slot = charSpec.transformEntries.getOrNull(i)
                        val lbl = if (slot != null && slot.targetId.isNotBlank()) {
                            "${stringResource(R.string.zw_form_slot, i + 1)} ✓"
                        } else {
                            stringResource(R.string.zw_form_slot, i + 1)
                        }
                        FilterChip(
                            selected = activeFormIdx == i,
                            onClick = { activeFormIdx = i },
                            label = { Text(lbl, style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
                val curForm = charSpec.transformEntries.getOrNull(activeFormIdx) ?: StudioTransformSlot()
                fun updateForm(nextSlot: StudioTransformSlot) {
                    val list = MutableList(4) { i -> charSpec.transformEntries.getOrNull(i) ?: StudioTransformSlot() }
                    list[activeFormIdx] = nextSlot
                    onCharChange(
                        charSpec.copy(
                            transformEntries = list,
                            transformForms = list.map { it.targetId }.filter { it.isNotBlank() },
                        ),
                    )
                }
                CompactFighterRow(
                    label = stringResource(R.string.zw_form_slot, activeFormIdx + 1),
                    selectedId = curForm.targetId,
                    allowDefaultLabel = stringResource(R.string.zw_none),
                    limit = 12,
                ) { fId -> updateForm(curForm.copy(targetId = fId)) }
                AntiTrapSlider(
                    label = stringResource(R.string.zw_lab_stocks, curForm.kiCost),
                    format = { "$it" },
                    value = curForm.kiCost.coerceIn(0, 5),
                    range = 0..5,
                    accent = Dbz.SaiyanGold,
                    onChange = { updateForm(curForm.copy(kiCost = it)) },
                )
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp)) {
                    listOf(
                        0 to R.string.zw_kind_powerup,
                        1 to R.string.zw_kind_base,
                        2 to R.string.zw_kind_ape,
                        3 to R.string.zw_kind_absorb,
                        4 to R.string.zw_kind_merge,
                    ).forEach { (kind, lbl) ->
                        FilterChip(
                            selected = curForm.kind == kind,
                            onClick = { updateForm(curForm.copy(kind = kind)) },
                            label = { Text(stringResource(lbl), style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
            }

            var activeFuseIdx by rememberSaveable { mutableIntStateOf(0) }
            ParityCard(stringResource(R.string.zw_fusions_title), Icons.Rounded.Bolt, Dbz.KiBlue) {
                FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp)) {
                    (0..2).forEach { i ->
                        val slot = charSpec.fusionEntries.getOrNull(i)
                        val lbl = if (slot != null && slot.resultId.isNotBlank()) {
                            "${stringResource(R.string.zw_fusion_slot, i + 1)} ✓"
                        } else {
                            stringResource(R.string.zw_fusion_slot, i + 1)
                        }
                        FilterChip(
                            selected = activeFuseIdx == i,
                            onClick = { activeFuseIdx = i },
                            label = { Text(lbl, style = MaterialTheme.typography.labelSmall) },
                        )
                    }
                }
                val curFuse = charSpec.fusionEntries.getOrNull(activeFuseIdx) ?: StudioFusionSlot()
                fun updateFuse(nextSlot: StudioFusionSlot) {
                    val list = MutableList(3) { i -> charSpec.fusionEntries.getOrNull(i) ?: StudioFusionSlot() }
                    list[activeFuseIdx] = nextSlot
                    onCharChange(charSpec.copy(fusionEntries = list))
                }
                CompactFighterRow(
                    label = stringResource(R.string.zw_fusion_slot, activeFuseIdx + 1),
                    selectedId = curFuse.resultId,
                    allowDefaultLabel = stringResource(R.string.zw_none),
                    limit = 10,
                ) { fId -> updateFuse(curFuse.copy(resultId = fId)) }
                CompactFighterRow(
                    label = stringResource(R.string.zw_partner),
                    selectedId = curFuse.partnerId,
                    allowDefaultLabel = stringResource(R.string.zw_none),
                    limit = 10,
                ) { fId -> updateFuse(curFuse.copy(partnerId = fId)) }
                FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    FilterChip(
                        selected = curFuse.type == 1,
                        onClick = { updateFuse(curFuse.copy(type = 1)) },
                        label = { Text(stringResource(R.string.zw_fusion_dance), style = MaterialTheme.typography.labelSmall) },
                    )
                    FilterChip(
                        selected = curFuse.type == 2,
                        onClick = { updateFuse(curFuse.copy(type = 2)) },
                        label = { Text(stringResource(R.string.zw_fusion_potara), style = MaterialTheme.typography.labelSmall) },
                    )
                }
                AntiTrapSlider(
                    label = stringResource(R.string.zw_lab_stocks, curFuse.kiCost),
                    format = { "$it" },
                    value = curFuse.kiCost.coerceIn(1, 5),
                    range = 1..5,
                    accent = Dbz.KiBlue,
                    onChange = { updateFuse(curFuse.copy(kiCost = it)) },
                )
            }
        }
    }
}

/**
 * TAB 2 — 100% Z Warriors Special Powers & FULL Technique Lab (B1-1, B1-2, B2-1, B2-2, ULT).
 * Covers all 10 Blast 1 Lab params + all 12 Blast 2/Ultimate Lab params + FX + Colors + Custom Names + Cameras.
 */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun StudioPowersTechLabParityPanel(
    charSpec: StudioCharacterSpec,
    baseFighter: StudioFighterBase,
    onCharChange: (StudioCharacterSpec) -> Unit,
) {
    var slotIdx by rememberSaveable { mutableIntStateOf(2) } // default B2-1 (Kamehameha)
    val slots = listOf("B1-1", "B1-2", "B2-1", "B2-2", "ULT")

    FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(5.dp)) {
        slots.forEachIndexed { idx, lbl ->
            FilterChip(
                selected = slotIdx == idx,
                onClick = { slotIdx = idx },
                label = { Text(lbl, fontWeight = FontWeight.Black, style = MaterialTheme.typography.labelMedium) },
                colors = FilterChipDefaults.filterChipColors(
                    selectedContainerColor = if (idx == 4) Color(0xFFA855F7) else Dbz.KiBlue,
                    selectedLabelColor = Color.Black,
                ),
                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
            )
        }
    }

    val isSkill = slotIdx < 2
    val slotType = when {
        slotIdx < 2 -> PowerSlotType.BLAST1
        slotIdx < 4 -> PowerSlotType.BLAST2
        else -> PowerSlotType.ULTIMATE
    }
    val selectedPowerId = when (slotIdx) {
        0 -> charSpec.blast1AId; 1 -> charSpec.blast1BId
        2 -> charSpec.blast2AId; 3 -> charSpec.blast2BId
        else -> charSpec.ultimateId
    }
    val customName = when (slotIdx) {
        0 -> charSpec.blast1AName; 1 -> charSpec.blast1BName
        2 -> charSpec.blast2AName; 3 -> charSpec.blast2BName
        else -> charSpec.ultimateName
    }
    val fxId = when (slotIdx) {
        0 -> charSpec.blast1AFxId; 1 -> charSpec.blast1BFxId
        2 -> charSpec.blast2AFxId; 3 -> charSpec.blast2BFxId
        else -> charSpec.ultimateFxId
    }
    val colorHex = when (slotIdx) {
        0 -> charSpec.blast1AColorHex; 1 -> charSpec.blast1BColorHex
        2 -> charSpec.blast2AColorHex; 3 -> charSpec.blast2BColorHex
        else -> charSpec.ultimateColorHex
    }

    ParityCard("${slots[slotIdx]} · ${StudioCatalog.powerById(selectedPowerId).name}", Icons.Rounded.Bolt, Dbz.KiBlue) {
        // Power picker with automatic Giant compatibility guard
        FlowRow(horizontalArrangement = Arrangement.spacedBy(5.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
            StudioCatalog.powers.filter { it.slotType == slotType }.forEach { opt ->
                val ok = StudioCatalog.isPowerCompatible(baseFighter, opt)
                FilterChip(
                    selected = selectedPowerId == opt.canonicalId,
                    enabled = ok,
                    onClick = {
                        onCharChange(
                            when (slotIdx) {
                                0 -> charSpec.copy(blast1AId = opt.canonicalId)
                                1 -> charSpec.copy(blast1BId = opt.canonicalId)
                                2 -> charSpec.copy(blast2AId = opt.canonicalId)
                                3 -> charSpec.copy(blast2BId = opt.canonicalId)
                                else -> charSpec.copy(ultimateId = opt.canonicalId)
                            },
                        )
                    },
                    label = { Text(if (ok) opt.name else "${opt.name} (Gigante)", style = MaterialTheme.typography.labelSmall) },
                )
            }
        }
        OutlinedTextField(
            value = customName,
            onValueChange = { v ->
                onCharChange(
                    when (slotIdx) {
                        0 -> charSpec.copy(blast1AName = v)
                        1 -> charSpec.copy(blast1BName = v)
                        2 -> charSpec.copy(blast2AName = v)
                        3 -> charSpec.copy(blast2BName = v)
                        else -> charSpec.copy(ultimateName = v)
                    },
                )
            },
            label = { Text(stringResource(R.string.zw_tech_name)) },
            singleLine = true,
            modifier = Modifier.fillMaxWidth().gamepadFocusRing(RoundedCornerShape(10.dp)),
        )
        CompactColorRow("Color", colorHex, allowOriginal = isSkill) { hex ->
            onCharChange(
                when (slotIdx) {
                    0 -> charSpec.copy(blast1AColorHex = hex)
                    1 -> charSpec.copy(blast1BColorHex = hex)
                    2 -> charSpec.copy(blast2AColorHex = hex)
                    3 -> charSpec.copy(blast2BColorHex = hex)
                    else -> charSpec.copy(ultimateColorHex = hex)
                },
            )
        }
        CompactFighterRow(
            label = stringResource(R.string.zw_tech_fx),
            selectedId = fxId,
            allowDefaultLabel = stringResource(R.string.zw_dmg_own),
            limit = 8,
        ) { fId ->
            onCharChange(
                when (slotIdx) {
                    0 -> charSpec.copy(blast1AFxId = fId)
                    1 -> charSpec.copy(blast1BFxId = fId)
                    2 -> charSpec.copy(blast2AFxId = fId)
                    3 -> charSpec.copy(blast2BFxId = fId)
                    else -> charSpec.copy(ultimateFxId = fId)
                },
            )
        }
        if (!isSkill) {
            if (slotIdx == 2 || slotIdx == 3) {
                CompactFighterRow(
                    label = stringResource(R.string.zw_tech_cam),
                    selectedId = if (slotIdx == 2) charSpec.camBlast2AId else charSpec.camBlast2BId,
                    allowDefaultLabel = stringResource(R.string.zw_dmg_own),
                    limit = 8,
                ) { fId ->
                    onCharChange(if (slotIdx == 2) charSpec.copy(camBlast2AId = fId) else charSpec.copy(camBlast2BId = fId))
                }
            } else {
                CompactFighterRow(
                    label = stringResource(R.string.zw_tech_cam_in),
                    selectedId = charSpec.camUltimateInId,
                    allowDefaultLabel = stringResource(R.string.zw_dmg_own),
                    limit = 8,
                ) { onCharChange(charSpec.copy(camUltimateInId = it)) }
                CompactFighterRow(
                    label = stringResource(R.string.zw_tech_cam_loop),
                    selectedId = charSpec.camUltimateLoopId,
                    allowDefaultLabel = stringResource(R.string.zw_dmg_own),
                    limit = 8,
                ) { onCharChange(charSpec.copy(camUltimateLoopId = it)) }
            }
        }
    }

    // === FULL TECHNIQUE LAB CARD ===
    ParityCard(stringResource(R.string.zw_lab_title), Icons.Rounded.Tune, Dbz.SaiyanGold) {
        if (isSkill) {
            val lab = if (slotIdx == 0) charSpec.blast1ALab else charSpec.blast1BLab
            fun setLab(n: StudioSkillLab) = onCharChange(
                if (slotIdx == 0) charSpec.copy(blast1ALab = n.copy(enabled = true), blast1Stocks = n.costStocks)
                else charSpec.copy(blast1BLab = n.copy(enabled = true), blast1Stocks = n.costStocks),
            )
            AntiTrapSlider(stringResource(R.string.zw_lab_stocks, lab.costStocks), { "$it" }, lab.costStocks.coerceIn(1, 5), 1..5, accent = Dbz.KiBlue) {
                setLab(lab.copy(costStocks = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_damage, lab.damage), { "$it" }, lab.damage.coerceIn(0, 15000), 0..15000, step = 500, accent = Color(0xFFEF4444)) {
                setLab(lab.copy(damage = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_atk_buff, lab.attackBuffPct), { "$it%" }, lab.attackBuffPct.coerceIn(50, 200), 50..200, step = 10) {
                setLab(lab.copy(attackBuffPct = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_def_buff, lab.defenseBuffPct), { "$it%" }, lab.defenseBuffPct.coerceIn(50, 200), 50..200, step = 10) {
                setLab(lab.copy(defenseBuffPct = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_ki_buff, lab.kiSpeedBuffPct), { "$it%" }, lab.kiSpeedBuffPct.coerceIn(50, 200), 50..200, step = 10) {
                setLab(lab.copy(kiSpeedBuffPct = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_blast_buff, lab.blastBuffPct), { "$it%" }, lab.blastBuffPct.coerceIn(50, 200), 50..200, step = 10) {
                setLab(lab.copy(blastBuffPct = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_duration, lab.durationPct), { "$it%" }, lab.durationPct.coerceIn(50, 250), 50..250, step = 10) {
                setLab(lab.copy(durationPct = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_heal, lab.healHp), { "$it" }, lab.healHp.coerceIn(0, 20000), 0..20000, step = 1000, accent = Dbz.ShenronGreen) {
                setLab(lab.copy(healHp = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_ki_delta, lab.kiDelta), { "$it" }, lab.kiDelta.coerceIn(-40000, 60000), -40000..60000, step = 5000, accent = Dbz.SaiyanGold) {
                setLab(lab.copy(kiDelta = it))
            }
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Text(stringResource(R.string.zw_lab_maxpower), style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
                Switch(checked = lab.maxPowerMode, onCheckedChange = { setLab(lab.copy(maxPowerMode = it)) })
            }
        } else {
            val baseOpt = StudioCatalog.powerById(selectedPowerId)
            val lab = when (slotIdx) {
                2 -> charSpec.blast2ALab; 3 -> charSpec.blast2BLab; else -> charSpec.ultimateLab
            }
            val effDmg = if (lab.damage > 0) lab.damage else (baseOpt.defaultDamage * charSpec.damageMultiplierPct / 100)
            val effKi = if (lab.kiBars > 0) lab.kiBars else when (slotIdx) {
                2 -> charSpec.blast2AKiBars; 3 -> charSpec.blast2BKiBars; else -> charSpec.ultimateKiBars
            }
            val effSize = if (lab.sizePct > 0) lab.sizePct else charSpec.effectScalePct

            fun setLab(n: StudioTechLab) {
                val enabledLab = n.copy(enabled = true)
                onCharChange(
                    when (slotIdx) {
                        2 -> charSpec.copy(blast2ALab = enabledLab, blast2AKiBars = if (n.kiBars > 0) n.kiBars else charSpec.blast2AKiBars)
                        3 -> charSpec.copy(blast2BLab = enabledLab, blast2BKiBars = if (n.kiBars > 0) n.kiBars else charSpec.blast2BKiBars)
                        else -> charSpec.copy(ultimateLab = enabledLab, ultimateKiBars = if (n.kiBars > 0) n.kiBars else charSpec.ultimateKiBars)
                    },
                )
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_damage, effDmg), { "$it" }, effDmg.coerceIn(1000, 40000), 1000..40000, step = 500, accent = Color(0xFFEF4444)) {
                setLab(lab.copy(damage = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_ki_bars, effKi), { "$it" }, effKi.coerceIn(1, 5), 1..5, accent = Dbz.SaiyanGold) {
                setLab(lab.copy(kiBars = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_size, effSize), { "$it%" }, effSize.coerceIn(50, 250), 50..250, step = 10, accent = Dbz.KiBlue) {
                setLab(lab.copy(sizePct = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_hits, lab.hits), { if (it == 0) "Auto" else "$it" }, lab.hits.coerceIn(0, 30), 0..30) {
                setLab(lab.copy(hits = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_shots, lab.shots), { if (it == 0) "Auto" else "$it" }, lab.shots.coerceIn(0, 20), 0..20) {
                setLab(lab.copy(shots = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_speed, lab.speed), { if (it == 0) "Auto" else "$it" }, lab.speed.coerceIn(0, 100), 0..100, step = 5) {
                setLab(lab.copy(speed = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_homing, lab.homing), { if (it == 0) "Auto" else "$it" }, lab.homing.coerceIn(0, 100), 0..100, step = 5) {
                setLab(lab.copy(homing = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_duration, lab.durationPct), { if (it == 0) "Auto" else "$it%" }, lab.durationPct.coerceIn(0, 250), 0..250, step = 10) {
                setLab(lab.copy(durationPct = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_push, lab.push), { if (it == 0) "Auto" else "$it" }, lab.push.coerceIn(0, 100), 0..100, step = 5) {
                setLab(lab.copy(push = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_charge, lab.chargePct), { if (it == 0) "Auto" else "$it%" }, lab.chargePct.coerceIn(0, 200), 0..200, step = 10) {
                setLab(lab.copy(chargePct = it))
            }
            AntiTrapSlider(stringResource(R.string.zw_lab_recoil, lab.recoil), { if (it == 0) "Auto" else "$it" }, lab.recoil.coerceIn(0, 5000), 0..5000, step = 250) {
                setLab(lab.copy(recoil = it))
            }
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Text(stringResource(R.string.zw_lab_unblockable), style = MaterialTheme.typography.bodySmall, modifier = Modifier.weight(1f))
                Switch(checked = lab.unblockable, onCheckedChange = { setLab(lab.copy(unblockable = it)) })
            }
        }
    }
}

/**
 * TAB 6 — 1-Tap Mod Manager (Enable/Disable, Edit in 3D, Duplicate, Delete) for Studio & Z Warriors mods.
 */
@Composable
fun StudioModManagerCard(
    gameName: String,
    savedChars: List<StudioCharacterSpec>,
    activeCharId: String,
    isEnabled: (String) -> Boolean,
    onSelect: (StudioCharacterSpec) -> Unit,
    onToggleEnabled: (String, Boolean) -> Unit,
    onDuplicate: (StudioCharacterSpec) -> Unit,
    onDelete: (String) -> Unit,
) {
    ParityCard("Mods & Z Warriors ($gameName · ${savedChars.size})", Icons.Rounded.Person, Dbz.KiBlue) {
        if (savedChars.isEmpty()) {
            Text(stringResource(R.string.studio_import_empty, gameName), style = MaterialTheme.typography.bodySmall)
        } else {
            savedChars.forEach { c ->
                val enabled = isEnabled(c.id)
                val selected = c.id == activeCharId
                Surface(
                    color = if (selected) Dbz.SaiyanGold.copy(alpha = 0.14f) else MaterialTheme.colorScheme.surfaceContainerLow,
                    shape = RoundedCornerShape(10.dp),
                    border = BorderStroke(1.dp, if (selected) Dbz.SaiyanGold else Color.White.copy(alpha = 0.12f)),
                    modifier = Modifier.fillMaxWidth().clickable { onSelect(c) },
                ) {
                    Row(
                        Modifier.fillMaxWidth().padding(horizontal = 10.dp, vertical = 6.dp),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(6.dp),
                    ) {
                        Column(Modifier.weight(1f)) {
                            Text(c.name, style = MaterialTheme.typography.labelLarge, fontWeight = FontWeight.Bold)
                            Text(
                                "${c.title} · ${if (enabled) stringResource(R.string.zw_mod_active) else stringResource(R.string.zw_mod_off)}",
                                style = MaterialTheme.typography.labelSmall,
                                color = if (enabled) Dbz.ShenronGreen else MaterialTheme.colorScheme.onSurfaceVariant,
                            )
                        }
                        Switch(
                            checked = enabled,
                            onCheckedChange = { onToggleEnabled(c.id, it) },
                        )
                        IconButton(onClick = { onDuplicate(c) }, modifier = Modifier.size(32.dp)) {
                            Icon(Icons.Rounded.ContentCopy, stringResource(R.string.zw_mod_duplicate), tint = Dbz.KiBlue, modifier = Modifier.size(17.dp))
                        }
                        IconButton(onClick = { onDelete(c.id) }, modifier = Modifier.size(32.dp)) {
                            Icon(Icons.Rounded.Delete, "Delete", tint = Color(0xFFEF4444), modifier = Modifier.size(17.dp))
                        }
                    }
                }
            }
        }
    }
}

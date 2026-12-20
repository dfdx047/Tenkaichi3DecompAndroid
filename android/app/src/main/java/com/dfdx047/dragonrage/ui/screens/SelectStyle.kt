package com.dfdx047.dragonrage.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.People
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedCard
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.platform.LocalInputModeManager
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.dfdx047.dragonrage.AppViewModel
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.ui.theme.Dbz
import kotlinx.coroutines.delay

/*
 * The character select's look, chosen with two cards: "New" (port_charsel.c: the roster grid, the 3D fighter and the
 * split screen, in blue and red) and "Classic" (the game's own screen). Each card has a drawing of its screen, made
 * here: never a picture of the game (no game data in the app or the repository). The setting is select_classic (0 the
 * new one, 1 the game's); the engine reads it when the game opens. BT3 and its Tag Team mode, and BT4 (its own new select, [bt4]: the Instinto Prateado look, read from bt4/'s settings);
 * not BT2.
 */

/** The three character select cards side by side: 0 New (DragonRage), 1 Classic, 2 BT3 Rebuild. */
@Composable
fun SelectStylePicker(style: Int, onPick: (style: Int) -> Unit, modifier: Modifier = Modifier, focus: FocusRequester? = null, bt4: Boolean = false) {
    val cur = style.coerceIn(0, 2)
    Row(modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        SelectStyleCard(
            title = stringResource(R.string.select_new), text = stringResource(if (bt4) R.string.select_new_text_bt4 else R.string.select_new_text),
            chosen = cur == 0, onClick = { onPick(0) }, modifier = Modifier.weight(1f).let { if (focus != null) it.focusRequester(focus) else it },
        ) { if (bt4) drawNewSelectBt4() else drawNewSelect() }
        SelectStyleCard(
            title = stringResource(R.string.select_rebuild), text = stringResource(R.string.select_rebuild_text),
            chosen = cur == 2, onClick = { onPick(2) }, modifier = Modifier.weight(1f),
        ) { drawRebuildSelect() }
        SelectStyleCard(
            title = stringResource(R.string.select_classic), text = stringResource(R.string.select_classic_text),
            chosen = cur == 1, onClick = { onPick(1) }, modifier = Modifier.weight(1f),
        ) { drawClassicSelect() }
    }
}

/** The three battle Health Bar style cards: 0 Original PS2, 1 Sparking! ZERO, 2 BT3 Rebuild. */
@Composable
fun HudStylePicker(style: Int, onPick: (style: Int) -> Unit, modifier: Modifier = Modifier) {
    val cur = style.coerceIn(0, 2)
    Row(modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        SelectStyleCard(
            title = stringResource(R.string.hud_style_original), text = stringResource(R.string.hud_style_original_text),
            chosen = cur == 0, onClick = { onPick(0) }, modifier = Modifier.weight(1f),
        ) { drawHudOriginal() }
        SelectStyleCard(
            title = stringResource(R.string.hud_style_sz), text = stringResource(R.string.hud_style_sz_text),
            chosen = cur == 1, onClick = { onPick(1) }, modifier = Modifier.weight(1f),
        ) { drawHudSparkingZero() }
        SelectStyleCard(
            title = stringResource(R.string.hud_style_rebuild), text = stringResource(R.string.hud_style_rebuild_text),
            chosen = cur == 2, onClick = { onPick(2) }, modifier = Modifier.weight(1f),
        ) { drawHudRebuild() }
    }
}

@Composable
private fun SelectStyleCard(title: String, text: String, chosen: Boolean, onClick: () -> Unit, modifier: Modifier, draw: DrawScope.() -> Unit) {
    val accent = MaterialTheme.colorScheme.primary
    OutlinedCard(
        modifier = modifier.clip(RoundedCornerShape(14.dp)).selectable(selected = chosen, role = Role.RadioButton, onClick = onClick),
        shape = RoundedCornerShape(14.dp),
        border = BorderStroke(if (chosen) 3.dp else 1.dp, if (chosen) accent else MaterialTheme.colorScheme.outlineVariant),
    ) {
        Box {
            Canvas(Modifier.fillMaxWidth().aspectRatio(16f / 9f).clip(RoundedCornerShape(topStart = 12.dp, topEnd = 12.dp)), onDraw = draw)
            if (chosen) {
                Icon(Icons.Rounded.CheckCircle, null, tint = accent, modifier = Modifier.align(Alignment.TopEnd).padding(4.dp).size(22.dp))
            }
        }
        Column(Modifier.padding(horizontal = 10.dp, vertical = 8.dp)) {
            Text(title, style = MaterialTheme.typography.titleSmall, color = if (chosen) accent else MaterialTheme.colorScheme.onSurface)
            Text(text, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
}

// ---- the drawings (fractions of the card's picture, so they scale with it)

private val NewBlue = Color(0xFF1F5FD6)
private val NewBlueDeep = Color(0xFF0A1E5C)
private val NewRed = Color(0xFFD63A2F)
private val NewRedDeep = Color(0xFF5C0E0A)

/** New: the screen split in two, 1P blue on the left and 2P red on the right; each half with its roster grid, the
 *  fighter on a pedestal and the details panel. */
private fun DrawScope.drawNewSelect() {
    val w = size.width
    val h = size.height
    drawRect(Brush.horizontalGradient(listOf(NewBlueDeep, NewBlue, Color(0xFF3A1640), NewRed, NewRedDeep)))
    for (side in 0..1) {
        val x0 = if (side == 0) 0f else w / 2f
        val light = if (side == 0) Color(0xFF9DC2FF) else Color(0xFFFFB0A8)
        val gridLeft = side == 0
        // the roster: a grid of chips, one marked
        val cols = 3
        val rows = 5
        val cell = h * 0.13f
        val gap = cell * 0.18f
        val gx = if (gridLeft) x0 + w * 0.025f else x0 + w / 2f - w * 0.025f - cols * cell - (cols - 1) * gap
        val gy = h * 0.14f
        for (r in 0 until rows) for (c in 0 until cols) {
            val marked = r == 1 && c == (if (gridLeft) 1 else 0)
            drawRoundRect(
                if (marked) Dbz.SaiyanGold else light.copy(alpha = 0.55f),
                Offset(gx + c * (cell + gap), gy + r * (cell + gap)), Size(cell, cell), CornerRadius(cell * 0.18f),
            )
        }
        // the fighter on its pedestal, between the grid and the middle of the screen
        val fx = if (gridLeft) x0 + w * 0.36f else x0 + w * 0.14f
        drawOval(Color.White.copy(alpha = 0.35f), Offset(fx - w * 0.07f, h * 0.80f), Size(w * 0.14f, h * 0.08f))
        drawFighter(Offset(fx, h * 0.84f), h * 0.58f, Color.White.copy(alpha = 0.92f))
        // the details: a few lines under the fighter's name
        val dx = if (gridLeft) x0 + w * 0.27f else x0 + w * 0.06f
        drawRoundRect(light, Offset(dx, h * 0.06f), Size(w * 0.17f, h * 0.06f), CornerRadius(h * 0.02f))
    }
    // the split
    drawRect(Color.White.copy(alpha = 0.85f), Offset(w / 2f - w * 0.004f, 0f), Size(w * 0.008f, h))
}

/** Classic: the game's own screen, in its warm colours: the two players' pictures on the sides and the list of
 *  fighters in the middle, one marked. */
/** New, BT4: one screen, graphite and silver: the slanted roster on the left (the chosen card silver going to lilac),
 *  the fighter standing large on the right, the buttons in pills under the roster. */
private fun DrawScope.drawNewSelectBt4() {
    val w = size.width
    val h = size.height
    val panel = Color(0xFF16161E)
    val card = Color(0xFF3A3C4A)
    val edge = Color(0xFFDCE1F0)
    drawRect(Brush.verticalGradient(listOf(Color(0xFF1E1C32), Color(0xFF8282AA), Color(0xFF2A3A30))))
    // the fighter: a silhouette with a soft light under it
    drawOval(Color(0x55C8C8FF), Offset(w * 0.56f, h * 0.84f), Size(w * 0.2f, h * 0.06f))
    drawOval(Color(0xFF0E0E16), Offset(w * 0.615f, h * 0.2f), Size(w * 0.09f, h * 0.15f))
    drawRoundRect(Color(0xFF0E0E16), Offset(w * 0.585f, h * 0.34f), Size(w * 0.15f, h * 0.36f), CornerRadius(w * 0.03f))
    drawRoundRect(Color(0xFF0E0E16), Offset(w * 0.6f, h * 0.66f), Size(w * 0.12f, h * 0.2f), CornerRadius(w * 0.02f))
    // the name card and the roster
    drawRoundRect(panel, Offset(w * 0.04f, h * 0.05f), Size(w * 0.4f, h * 0.13f), CornerRadius(w * 0.015f))
    drawRoundRect(Brush.verticalGradient(listOf(Color(0xFFF0F4FF), Color(0xFF968CDC)), startY = h * 0.07f, endY = h * 0.16f),
        Offset(w * 0.055f, h * 0.07f), Size(w * 0.05f, h * 0.09f), CornerRadius(w * 0.008f))
    drawRoundRect(Color(0xFFF5F7FF), Offset(w * 0.12f, h * 0.085f), Size(w * 0.2f, h * 0.025f), CornerRadius(w * 0.004f))
    drawRoundRect(panel, Offset(w * 0.04f, h * 0.21f), Size(w * 0.4f, h * 0.58f), CornerRadius(w * 0.01f))
    val cw = w * 0.046f
    val ch = h * 0.098f
    for (r in 0 until 5) for (c in 0 until 7) {
        val x = w * 0.052f + c * (cw + w * 0.007f)
        val y = h * 0.23f + r * (ch + h * 0.012f)
        if (r == 1 && c == 2) {
            drawRoundRect(Brush.verticalGradient(listOf(Color(0xFFF0F4FF), Color(0xFF968CDC)), startY = y, endY = y + ch), Offset(x, y), Size(cw, ch), CornerRadius(w * 0.006f))
        } else {
            drawRoundRect(card, Offset(x, y), Size(cw, ch), CornerRadius(w * 0.006f))
        }
    }
    // the pills under it
    for (i in 0..2) {
        val x = w * 0.04f + i * w * 0.135f
        drawRoundRect(if (i == 2) Color(0xFFDCDCF8) else panel, Offset(x, h * 0.84f), Size(w * 0.125f, h * 0.08f), CornerRadius(h * 0.04f))
        drawRoundRect(edge.copy(alpha = 0.4f), Offset(x, h * 0.84f), Size(w * 0.125f, h * 0.08f), CornerRadius(h * 0.04f),
            style = androidx.compose.ui.graphics.drawscope.Stroke(width = 1f))
    }
}

private fun DrawScope.drawClassicSelect() {
    val w = size.width
    val h = size.height
    drawRect(Brush.verticalGradient(listOf(Color(0xFF3B1A05), Dbz.GiOrangeDeep, Dbz.BallAmber)))
    // 1P and 2P: a framed picture each, the fighter in it
    for (side in 0..1) {
        val px = if (side == 0) w * 0.04f else w * 0.72f
        drawRoundRect(Color.Black.copy(alpha = 0.35f), Offset(px, h * 0.12f), Size(w * 0.24f, h * 0.72f), CornerRadius(h * 0.03f))
        drawRoundRect(Dbz.BallLight, Offset(px, h * 0.12f), Size(w * 0.24f, h * 0.72f), CornerRadius(h * 0.03f), style = androidx.compose.ui.graphics.drawscope.Stroke(h * 0.012f))
        drawFighter(Offset(px + w * 0.12f, h * 0.80f), h * 0.56f, Dbz.BallLight.copy(alpha = 0.9f))
        drawRoundRect(if (side == 0) Dbz.GiBlue else Dbz.StarRed, Offset(px, h * 0.86f), Size(w * 0.24f, h * 0.07f), CornerRadius(h * 0.02f))
    }
    // the list in the middle: name bars, one marked
    val lx = w * 0.32f
    val lw = w * 0.36f
    val bar = h * 0.085f
    for (i in 0 until 8) {
        val y = h * 0.10f + i * bar * 1.25f
        val marked = i == 2
        drawRoundRect(
            if (marked) Dbz.SaiyanGold else Color.Black.copy(alpha = 0.30f),
            Offset(lx, y), Size(lw, bar), CornerRadius(bar * 0.3f),
        )
        drawRoundRect(
            if (marked) Dbz.GiOrangeDeep else Dbz.BallLight.copy(alpha = 0.7f),
            Offset(lx + bar * 0.25f, y + bar * 0.2f), Size(bar * 0.6f, bar * 0.6f), CornerRadius(bar * 0.15f),
        )
        drawRoundRect(
            (if (marked) Color(0xFF3B1A05) else Dbz.BallLight).copy(alpha = 0.75f),
            Offset(lx + bar * 1.1f, y + bar * 0.38f), Size(lw * (0.45f + (i * 37 % 30) / 100f), bar * 0.24f), CornerRadius(bar * 0.12f),
        )
    }
}

/** BT3 Rebuild: split deep navy/crimson backdrop, centered 7-col portrait grid with orange scrollbar,
 *  3D fighters on left & right, top Select Color box and bottom name+form gradient banners. */
private fun DrawScope.drawRebuildSelect() {
    val w = size.width
    val h = size.height
    drawRect(Brush.horizontalGradient(listOf(Color(0xFF0A1434), Color(0xFF162856), Color(0xFF3E121C), Color(0xFF521622))))
    drawRect(Color.White.copy(alpha = 0.25f), Offset(w * 0.497f, 0f), Size(w * 0.006f, h))
    // 3D fighters on left and right
    drawFighter(Offset(w * 0.16f, h * 0.86f), h * 0.56f, Color(0xFFD8EAFF))
    drawFighter(Offset(w * 0.84f, h * 0.86f), h * 0.56f, Color(0xFFFFD8D0))
    // Top-left Select Color box
    drawRoundRect(Color(0xFF0E224A), Offset(w * 0.03f, h * 0.05f), Size(w * 0.24f, h * 0.18f), CornerRadius(h * 0.04f))
    drawRoundRect(Color(0xFF48BAFF), Offset(w * 0.03f, h * 0.05f), Size(w * 0.24f, h * 0.18f), CornerRadius(h * 0.04f),
        style = androidx.compose.ui.graphics.drawscope.Stroke(1.2f))
    // Centered portrait grid + orange scrollbar
    val cols = 5
    val rows = 6
    val cell = h * 0.105f
    val gap = cell * 0.18f
    val gw = cols * cell + (cols - 1) * gap
    val gx = (w - gw) * 0.5f
    val gy = h * 0.13f
    for (r in 0 until rows) for (c in 0 until cols) {
        val col = when {
            r == 0 && c == 0 -> Color(0xFF60C8FF)
            r == 1 && c == 3 -> Color(0xFFFF5848)
            else -> Color(0xFF8AA0C8).copy(alpha = 0.58f)
        }
        drawRoundRect(col, Offset(gx + c * (cell + gap), gy + r * (cell + gap)), Size(cell, cell), CornerRadius(cell * 0.15f))
    }
    drawRect(Color(0xFFF59828), Offset(gx + gw + gap * 1.2f, gy), Size(w * 0.012f, rows * (cell + gap) * 0.65f))
    // Bottom name+form gradient banners
    drawRect(Brush.horizontalGradient(listOf(Color(0xFF2866E0), Color.Transparent), startX = w * 0.02f, endX = w * 0.30f),
        Offset(w * 0.02f, h * 0.78f), Size(w * 0.28f, h * 0.13f))
    drawRect(Brush.horizontalGradient(listOf(Color.Transparent, Color(0xFFD6362C)), startX = w * 0.70f, endX = w * 0.98f),
        Offset(w * 0.70f, h * 0.78f), Size(w * 0.28f, h * 0.13f))
}

/** Original PS2 HUD preview. */
private fun DrawScope.drawHudOriginal() {
    val w = size.width; val h = size.height
    drawRect(Brush.verticalGradient(listOf(Color(0xFF1A3A6E), Color(0xFF3E7BC4), Color(0xFF4B8E4A))))
    // Classic chunky bars + center timer
    drawCircle(Color(0xFF1C2434), h * 0.14f, Offset(w * 0.12f, h * 0.34f))
    drawCircle(Dbz.SaiyanGold, h * 0.14f, Offset(w * 0.12f, h * 0.34f), style = androidx.compose.ui.graphics.drawscope.Stroke(2f))
    drawRoundRect(Color(0xFF46E046), Offset(w * 0.22f, h * 0.24f), Size(w * 0.22f, h * 0.10f), CornerRadius(2f))
    drawRoundRect(Color(0xFFF6C62A), Offset(w * 0.22f, h * 0.38f), Size(w * 0.16f, h * 0.07f), CornerRadius(2f))
    drawCircle(Color(0xFF1C2434), h * 0.14f, Offset(w * 0.88f, h * 0.34f))
    drawCircle(Dbz.SaiyanGold, h * 0.14f, Offset(w * 0.88f, h * 0.34f), style = androidx.compose.ui.graphics.drawscope.Stroke(2f))
    drawRoundRect(Color(0xFF46E046), Offset(w * 0.56f, h * 0.24f), Size(w * 0.22f, h * 0.10f), CornerRadius(2f))
    drawRoundRect(Color(0xFFF6C62A), Offset(w * 0.62f, h * 0.38f), Size(w * 0.16f, h * 0.07f), CornerRadius(2f))
    drawRoundRect(Color(0xFF182030), Offset(w * 0.45f, h * 0.20f), Size(w * 0.10f, h * 0.16f), CornerRadius(4f))
}

/** Sparking! ZERO / Aura Saiyajin V3 HUD preview. */
private fun DrawScope.drawHudSparkingZero() {
    val w = size.width; val h = size.height
    drawRect(Brush.verticalGradient(listOf(Color(0xFF0C1830), Color(0xFF1C3C6C), Color(0xFF18362C))))
    for (side in 0..1) {
        val left = side == 0
        val px = if (left) w * 0.04f else w * 0.80f
        drawRoundRect(Color(0xFF121C30), Offset(px, h * 0.18f), Size(w * 0.16f, h * 0.36f), CornerRadius(h * 0.04f))
        drawRoundRect(Dbz.SaiyanGold, Offset(px, h * 0.18f), Size(w * 0.16f, h * 0.36f), CornerRadius(h * 0.04f),
            style = androidx.compose.ui.graphics.drawscope.Stroke(1.8f))
        val bx = if (left) w * 0.22f else w * 0.55f
        drawRoundRect(Brush.horizontalGradient(listOf(Color(0xFF34D654), Color(0xFF98FF78))),
            Offset(bx, h * 0.22f), Size(w * 0.23f, h * 0.11f), CornerRadius(h * 0.02f))
        drawRoundRect(Brush.horizontalGradient(listOf(Color(0xFFF8B824), Color(0xFF32C8FF))),
            Offset(if (left) bx else bx + w * 0.04f, h * 0.38f), Size(w * 0.19f, h * 0.08f), CornerRadius(h * 0.02f))
        drawCircle(Dbz.SaiyanGold, h * 0.09f, Offset(if (left) w * 0.19f else w * 0.81f, h * 0.50f))
    }
    drawRoundRect(Color(0xFF101828), Offset(w * 0.455f, h * 0.16f), Size(w * 0.09f, h * 0.18f), CornerRadius(4f))
    drawRoundRect(Dbz.SaiyanGold, Offset(w * 0.455f, h * 0.16f), Size(w * 0.09f, h * 0.18f), CornerRadius(4f),
        style = androidx.compose.ui.graphics.drawscope.Stroke(1.4f))
}

/** BT3 Rebuild HUD preview: metallic hex timer with yellow bar, slim HP bar with extra-bar pips above, 5 slanted Ki bars. */
private fun DrawScope.drawHudRebuild() {
    val w = size.width; val h = size.height
    drawRect(Brush.verticalGradient(listOf(Color(0xFF10243C), Color(0xFF225078), Color(0xFF38744C))))
    for (side in 0..1) {
        val left = side == 0
        val px = if (left) w * 0.04f else w * 0.84f
        drawRoundRect(Color(0xFF182436), Offset(px, h * 0.16f), Size(w * 0.12f, h * 0.34f), CornerRadius(3f))
        drawCircle(Color(0xFF0A101C), h * 0.08f, Offset(if (left) px + w * 0.04f else px + w * 0.08f, h * 0.52f))
        drawCircle(Dbz.SaiyanGold, h * 0.08f, Offset(if (left) px + w * 0.04f else px + w * 0.08f, h * 0.52f),
            style = androidx.compose.ui.graphics.drawscope.Stroke(1.5f))
        val bx = if (left) w * 0.18f else w * 0.56f
        // Extra HP pips above bar
        for (p in 0..2) {
            drawRect(Color(0xFF56E856), Offset(bx + p * w * 0.032f, h * 0.16f), Size(w * 0.024f, h * 0.045f))
        }
        // Slim HP bar + metallic border
        drawRect(Color(0xFF4CE64A), Offset(bx, h * 0.24f), Size(w * 0.26f, h * 0.08f))
        drawRect(Color(0xFF94A8C4), Offset(bx, h * 0.24f), Size(w * 0.26f, h * 0.08f),
            style = androidx.compose.ui.graphics.drawscope.Stroke(1.2f))
        // 5 slanted metallic Ki blocks
        val kx = if (left) bx else bx + w * 0.10f
        for (k in 0..4) {
            drawRect(if (k < 3) Color(0xFFDCE8F8) else Color(0xFFF6C83A),
                Offset(kx + k * w * 0.031f, h * 0.36f), Size(w * 0.024f, h * 0.12f))
        }
    }
    // Metallic hex timer + yellow underline
    drawRoundRect(Color(0xFF121C2C), Offset(w * 0.45f, h * 0.17f), Size(w * 0.10f, h * 0.17f), CornerRadius(5f))
    drawRoundRect(Color(0xFF96A8C4), Offset(w * 0.45f, h * 0.17f), Size(w * 0.10f, h * 0.17f), CornerRadius(5f),
        style = androidx.compose.ui.graphics.drawscope.Stroke(1.3f))
    drawRect(Color(0xFFF6C62A), Offset(w * 0.468f, h * 0.31f), Size(w * 0.064f, h * 0.022f))
}

/** A fighter's outline standing on [feet], [tall] high: head, body and legs. */
private fun DrawScope.drawFighter(feet: Offset, tall: Float, color: Color) {
    val head = tall * 0.10f
    drawCircle(color, head, Offset(feet.x, feet.y - tall + head))
    val body = Path().apply {
        moveTo(feet.x - tall * 0.17f, feet.y - tall * 0.76f) // shoulders
        lineTo(feet.x + tall * 0.17f, feet.y - tall * 0.76f)
        lineTo(feet.x + tall * 0.10f, feet.y - tall * 0.40f) // waist
        lineTo(feet.x + tall * 0.14f, feet.y) // legs
        lineTo(feet.x + tall * 0.03f, feet.y)
        lineTo(feet.x, feet.y - tall * 0.28f)
        lineTo(feet.x - tall * 0.03f, feet.y)
        lineTo(feet.x - tall * 0.14f, feet.y)
        lineTo(feet.x - tall * 0.10f, feet.y - tall * 0.40f)
        close()
    }
    drawPath(body, color)
}

/**
 * Once, at the first opening of a version that has the new select (BT3's launcher, after the GPU and light graphics
 * offers, never with them): the two cards, the new one marked. "OK" keeps the one marked; going back keeps it too.
 */
@Composable
fun SelectStyleDialog(vm: AppViewModel) {
    val ask by vm.selectStyleOffer.collectAsStateWithLifecycle()
    val gpuOffer by vm.gpuOffer.collectAsStateWithLifecycle()
    val tagLite by vm.tagLiteOffer.collectAsStateWithLifecycle()
    if (!ask || gpuOffer != null || tagLite) return
    val now by vm.engineSettings.collectAsStateWithLifecycle()
    var style by remember { mutableStateOf((now[com.dfdx047.dragonrage.data.EngineSettings.SELECT_CLASSIC] ?: 0).coerceIn(0, 2)) }
    val first = remember { FocusRequester() }
    AlertDialog(
        onDismissRequest = { vm.answerSelectStyle(style) },
        icon = { Icon(Icons.Rounded.People, null, tint = Dbz.SaiyanGold) },
        title = { Text(stringResource(R.string.select_style_ask), textAlign = TextAlign.Center) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                // (focus on the first card, again when a gamepad key leaves touch mode, as TagLiteDialog does)
                val mode = LocalInputModeManager.current.inputMode
                LaunchedEffect(mode) { delay(80); runCatching { first.requestFocus() } }
                SelectStylePicker(style, { style = it }, focus = first)
                Text(stringResource(R.string.select_style_text), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        },
        confirmButton = { Button(onClick = { vm.answerSelectStyle(style) }) { Text(stringResource(R.string.select_style_ok)) } },
    )
}

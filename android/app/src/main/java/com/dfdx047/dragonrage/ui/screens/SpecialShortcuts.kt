// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.screens

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.runtime.State
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.HelpOutline
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.TextMeasurer
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.touch.SpecialMove
import com.dfdx047.dragonrage.touch.SpecialTiming
import com.dfdx047.dragonrage.touch.TouchConfig
import com.dfdx047.dragonrage.touch.TouchLayout
import com.dfdx047.dragonrage.ui.components.SectionCard
import com.dfdx047.dragonrage.ui.theme.Dbz
import kotlin.math.cos
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin

/*
 * "Special shortcuts" (1.1): the card in BT3/BT4's and BT2's Controls pages that turns on the smart special button and
 * the hold-to-choose ring (TouchPadView, SpecialMoves.kt), each with a looping drawn demo so a player sees how it works
 * before switching it on. Both are off by default; the existing buttons are never changed.
 */

@Composable
fun SpecialShortcutsSection(c: TouchConfig, onChange: (TouchConfig) -> Unit) {
    SectionCard(stringResource(R.string.sp11_title), Icons.Rounded.AutoAwesome, accent = Dbz.GiOrange) {
        Caption(stringResource(R.string.sp11_intro))
        if (c.layout == TouchLayout.CLASSIC) Caption(stringResource(R.string.sp11_classic_note), MaterialTheme.colorScheme.tertiary)

        DemoBox { SmartDemo(c.smartHoldMs) }
        ShortcutToggle(
            stringResource(R.string.sp11_smart_title), stringResource(R.string.sp11_smart_caption),
            stringResource(R.string.sp11_smart_help), c.smartSpecial,
        ) { onChange(c.copy(smartSpecial = it)) }
        if (c.smartSpecial) {
            StepSlider(
                stringResource(R.string.sp11_hold_time), { "%.1f s".format(it / 10f) }, c.smartHoldMs / 100,
                SpecialTiming.HOLD_MIN_MS / 100..SpecialTiming.HOLD_MAX_MS / 100,
            ) { onChange(c.copy(smartHoldMs = it * 100)) }
            StepSlider(
                stringResource(R.string.sp11_tap_window), { "${it * 25} ms" }, c.smartTapMs / 25,
                SpecialTiming.DOUBLE_TAP_MIN_MS / 25..SpecialTiming.DOUBLE_TAP_MAX_MS / 25,
            ) { onChange(c.copy(smartTapMs = it * 25)) }
        }

        HorizontalDivider()
        DemoBox(170) { RingDemo() }
        ShortcutToggle(
            stringResource(R.string.sp11_ring_title), stringResource(R.string.sp11_ring_caption),
            stringResource(R.string.sp11_ring_help), c.specialRing,
        ) { onChange(c.copy(specialRing = it)) }

        if (c.smartSpecial || c.specialRing) Caption(stringResource(R.string.sp11_place_note))
    }
}

@Composable
private fun Caption(text: String, color: Color = MaterialTheme.colorScheme.onSurfaceVariant) {
    Text(text, style = MaterialTheme.typography.bodySmall, color = color)
}

/** Title, a "?" with the whole explanation, the switch; the one-line caption under it. */
@Composable
private fun ShortcutToggle(title: String, caption: String, help: String, checked: Boolean, onChange: (Boolean) -> Unit) {
    Column {
        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
            Text(title, style = MaterialTheme.typography.bodyLarge)
            HelpDot(title, help)
            Spacer(Modifier.weight(1f))
            Switch(checked = checked, onCheckedChange = onChange)
        }
        Caption(caption)
    }
}

/** A small "?" that opens the whole explanation (as GameStyle's HelpButton). */
@Composable
private fun HelpDot(title: String, text: String) {
    var open by remember { mutableStateOf(false) }
    IconButton(onClick = { open = true }, modifier = Modifier.size(32.dp)) {
        Icon(
            Icons.AutoMirrored.Rounded.HelpOutline, stringResource(R.string.sp11_help),
            tint = MaterialTheme.colorScheme.primary, modifier = Modifier.size(20.dp),
        )
    }
    if (open) {
        AlertDialog(
            onDismissRequest = { open = false },
            title = { Text(title) },
            text = { Column(Modifier.verticalScroll(rememberScrollState())) { Text(text, style = MaterialTheme.typography.bodyMedium) } },
            confirmButton = { TextButton(onClick = { open = false }) { Text(stringResource(R.string.close)) } },
        )
    }
}

@Composable
private fun DemoBox(height: Int = 132, content: @Composable () -> Unit) {
    Column(
        Modifier.fillMaxWidth().height(height.dp).clip(MaterialTheme.shapes.medium).background(Color(0xFF0B1020)).padding(6.dp),
    ) { content() }
}

// ---- the drawn demos (the overlay's Dragon look: dark lit disc, gold icon)

private val Gold = Color(0xFFFFC75C)
private val GoldHot = Color(0xFFFFE28C)
private val Rim = Color(0xFFC4BCD6)
private val Finger = Color(0x66FFFFFF)

@Composable
private fun loop(ms: Int, label: String): State<Float> =
    rememberInfiniteTransition(label = label).animateFloat(
        0f, ms.toFloat(), infiniteRepeatable(tween(ms, easing = LinearEasing), RepeatMode.Restart), label = label,
    )

private fun DrawScope.orb(center: Offset, r: Float, pressed: Boolean) {
    drawCircle(
        Brush.radialGradient(
            if (pressed) listOf(Color(0xFF6C5C46), Color(0xFF281E16)) else listOf(Color(0xFF4E4866), Color(0xFF141120)),
            center = Offset(center.x - r * 0.28f, center.y - r * 0.38f), radius = r * 1.25f,
        ),
        r, center,
    )
    drawCircle(if (pressed) GoldHot else Rim, r, center, style = Stroke(max(1.6f * density, r * 0.06f)))
}

private fun DrawScope.burst(center: Offset, r: Float, color: Color) {
    val p = Path()
    for (i in 0 until 16) {
        val a = -Math.PI / 2 + i * Math.PI / 8
        val rr = if (i % 2 == 0) r else r * 0.48f
        val x = center.x + (cos(a) * rr).toFloat()
        val y = center.y + (sin(a) * rr).toFloat()
        if (i == 0) p.moveTo(x, y) else p.lineTo(x, y)
    }
    p.close()
    drawPath(p, color)
}

private fun DrawScope.centredText(tm: TextMeasurer, s: String, at: Offset, style: TextStyle) {
    val l = tm.measure(s, style)
    drawText(l, topLeft = Offset(at.x - l.size.width / 2f, at.y - l.size.height / 2f))
}

/**
 * The smart button, on a loop: a tap (its Blast 2 only after the double-tap window), a double tap (the other Blast 2
 * at the second tap), a hold with the ring filling (the Ultimate when it is full, nothing before).
 */
@Composable
private fun SmartDemo(holdMs: Int) {
    val tm = rememberTextMeasurer()
    val badge = stringResource(R.string.sp11_smart_badge)
    val phases = listOf(stringResource(R.string.sp11_demo_tap), stringResource(R.string.sp11_demo_double), stringResource(R.string.sp11_demo_hold))
    val results = listOf(SpecialMove.BLAST2, SpecialMove.BLAST2_ALT, SpecialMove.ULTIMATE).map { stringResource(it.label) }
    val win = SpecialTiming.DOUBLE_TAP_DEFAULT_MS
    // [start of the phase, fingers down (from, to), when the move goes out]
    val tapEnd = 2200
    val dblEnd = 4400
    val holdStart = dblEnd + 300
    val holdFire = holdStart + holdMs
    val cycle = holdFire + 1500
    val clock = loop(cycle, "smart")
    Canvas(Modifier.fillMaxSize()) {
        val t = clock.value.toInt()
        val c = Offset(size.width / 2f, size.height * 0.52f)
        val r = min(size.height * 0.27f, 30.dp.toPx())
        val (phase, downs, fire) = when {
            t < tapEnd -> Triple(0, listOf(300 to 420), 420 + win)
            t < dblEnd -> Triple(1, listOf(2500 to 2600, 2720 to 2820), 2720)
            else -> Triple(2, listOf(holdStart to holdFire + 250), holdFire)
        }
        val down = downs.firstOrNull { t in it.first until it.second }
        val pressed = down != null
        orb(c, r * (if (pressed) 0.93f else 1f), pressed)
        burst(Offset(c.x, c.y - r * 0.14f), r * 0.42f, if (pressed) GoldHot else Gold)
        centredText(tm, badge, Offset(c.x, c.y + r * 0.52f), TextStyle(color = Color.White, fontSize = 9.sp, fontWeight = FontWeight.Bold))
        // the hold ring, filling while held (not on a quick tap)
        if (phase == 2 && down != null && t < holdFire) {
            val f = ((t - holdStart).toFloat() / holdMs).coerceIn(0f, 1f)
            val rr = r + 5.dp.toPx()
            drawCircle(Color(0x5AFFFFFF), rr, c, style = Stroke(4.dp.toPx()))
            drawArc(GoldHot, -90f, 360f * f, false, Offset(c.x - rr, c.y - rr), Size(rr * 2, rr * 2), style = Stroke(4.dp.toPx(), cap = StrokeCap.Round))
        }
        // after the first tap: the wait for a second one
        if (phase == 0 && t in 420 until fire) drawCircle(Color(0xFF6FD3FF), r + 5.dp.toPx(), c, style = Stroke(2.dp.toPx()))
        if (down != null) drawCircle(Finger, r * 0.42f, Offset(c.x + r * 0.25f, c.y + r * 0.3f))
        // what the player does (top) and what goes out (bottom)
        centredText(tm, phases[phase], Offset(c.x, 11.dp.toPx()), TextStyle(color = Color(0xCCFFFFFF), fontSize = 12.sp, fontWeight = FontWeight.Medium))
        val phaseEnd = if (phase == 0) tapEnd else if (phase == 1) dblEnd else cycle
        if (t in fire until phaseEnd - 150) {
            centredText(tm, "→ " + results[phase], Offset(c.x, size.height - 10.dp.toPx()), TextStyle(color = GoldHot, fontSize = 13.sp, fontWeight = FontWeight.Bold))
        }
    }
}

/**
 * The ring, on a loop: the finger goes down, the ring opens, the finger slides to one choice and lets go (that one goes
 * out), each choice in turn, then once back to the centre (cancelled, nothing goes out).
 */
@Composable
private fun RingDemo() {
    val tm = rememberTextMeasurer()
    val names = SpecialMove.RING.map { stringResource(it.label) }
    val cancel = stringResource(R.string.sp11_demo_cancel)
    val choose = stringResource(R.string.sp11_demo_choose)
    val seg = 2400
    val n = SpecialMove.RING.size
    val clock = loop(seg * (n + 1), "ring")
    Canvas(Modifier.fillMaxSize()) {
        val all = clock.value.toInt()
        val pick = all / seg       // 0..n-1 a choice, n the cancel
        val t = all % seg
        val c = Offset(size.width / 2f, size.height / 2f - 4.dp.toPx())
        val btn = min(size.height * 0.12f, 18.dp.toPx())
        val chip = min(size.height * 0.10f, 15.dp.toPx())
        val ringR = min(size.height * 0.30f, 48.dp.toPx())
        val open = t in 250 until 1600
        fun at(i: Int): Offset {
            val a = -Math.PI / 2 + i * 2 * Math.PI / n
            return Offset(c.x + (cos(a) * ringR).toFloat(), c.y + (sin(a) * ringR).toFloat())
        }
        // the finger: down on the button, out to the choice (or out and back for the cancel), up at 1600
        val target = if (pick < n) at(pick) else at(1)
        val finger: Offset? = when {
            t < 250 -> c
            t < 1000 -> lerp(c, target, ((t - 250) / 750f).coerceIn(0f, 1f))
            t < 1600 -> if (pick < n) target else lerp(target, c, ((t - 1000) / 450f).coerceIn(0f, 1f))
            else -> null
        }
        val sel = if (open && pick < n && t >= 850) pick else -1
        orb(c, btn, finger != null)
        // the button's ring icon
        drawCircle(Gold, btn * 0.44f, c, style = Stroke(max(1.4f * density, btn * 0.08f)))
        if (open) {
            drawCircle(Color(0xA8080A16), ringR + chip + 5.dp.toPx(), c)
            drawCircle(Color(0x5AFFC75C), ringR, c, style = Stroke(1.5.dp.toPx()))
            drawCircle(Color(0x8CEEF5FF), ringR * 0.45f, c, style = Stroke(1.2.dp.toPx()))
            val x = ringR * 0.10f
            drawLine(Color(0x8CEEF5FF), Offset(c.x - x, c.y - x), Offset(c.x + x, c.y + x), 2.dp.toPx())
            drawLine(Color(0x8CEEF5FF), Offset(c.x - x, c.y + x), Offset(c.x + x, c.y - x), 2.dp.toPx())
            for (i in 0 until n) {
                val p = at(i)
                val on = i == sel
                if (on) drawLine(GoldHot, c, p, 3.dp.toPx())
                orb(p, chip * (if (on) 1.14f else 1f), on)
                centredText(tm, names[i], Offset(p.x, p.y + chip + 8.dp.toPx()),
                    TextStyle(color = if (on) GoldHot else Color(0xFFEEF5FF), fontSize = 9.sp, fontWeight = FontWeight.Bold))
            }
            // (the demo's chips carry only the names: the overlay draws each move's icon)
        } else {
            for (i in 0 until n) {
                val a = -Math.PI / 2 + i * 2 * Math.PI / n
                drawCircle(Gold, btn * 0.11f, Offset(c.x + (cos(a) * btn * 0.44f).toFloat(), c.y + (sin(a) * btn * 0.44f).toFloat()))
            }
        }
        if (finger != null) drawCircle(Finger, btn * 0.6f, finger)
        // what the player does (top) and what goes out (bottom)
        // (top left, clear of the ring's top choice)
        drawText(tm.measure(choose, TextStyle(color = Color(0xCCFFFFFF), fontSize = 11.sp, fontWeight = FontWeight.Medium)), topLeft = Offset(4.dp.toPx(), 2.dp.toPx()))
        if (t in 1600 until seg - 150) {
            val s = if (pick < n) "→ " + names[pick] else cancel
            centredText(tm, s, Offset(size.width / 2f, size.height - 9.dp.toPx()),
                TextStyle(color = if (pick < n) GoldHot else Color(0xCCFFFFFF), fontSize = 13.sp, fontWeight = FontWeight.Bold))
        }
    }
}

private fun lerp(a: Offset, b: Offset, f: Float) = Offset(a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f)

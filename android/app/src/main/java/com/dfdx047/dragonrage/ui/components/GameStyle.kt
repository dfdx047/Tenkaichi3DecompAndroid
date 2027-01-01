// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.components

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.CutCornerShape
import androidx.compose.foundation.shape.GenericShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.HelpOutline
import androidx.compose.material.icons.automirrored.rounded.KeyboardArrowRight
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.draw.scale
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.Shape
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.ui.theme.Dbz
import com.dfdx047.dragonrage.ui.theme.LocalGame
import kotlinx.coroutines.launch
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.sin

// ---- Each game's colours for the drawn parts (backdrop, Play button, the import scene)

/** The colours one game's drawings use: [hot] the main energy, [warm] its second tone, [cold] the contrast, [deep] the
 *  night behind them. BT3 takes its menus' fire over a blue night; BT4 the cyan and violet of god ki; BT2 the green of
 *  a scouter's glass. */
data class GamePalette(val hot: Color, val warm: Color, val cold: Color, val deep: Color, val ink: Color)

fun paletteOf(game: Game): GamePalette = when (game) {
    Game.BT4 -> GamePalette(Color(0xFF5CD6FF), Color(0xFFB27CF0), Color(0xFFE8F8FF), Color(0xFF070A1C), Color(0xFF02101A))
    Game.BT2 -> GamePalette(Color(0xFF5FE08A), Color(0xFFB6F25E), Color(0xFFE6FFF0), Color(0xFF06130C), Color(0xFF00210F))
    Game.BTBR -> GamePalette(Color(0xFF2CE68E), Color(0xFFFFD84D), Color(0xFF4CA8FF), Color(0xFF061116), Color(0xFF042214))
    else -> GamePalette(Dbz.GiOrange, Dbz.SaiyanGold, Color(0xFF6FA8FF), Color(0xFF0B0D1E), Color(0xFF2A1300))
}

/** A fixed pseudo-random number in 0..1 for (i, salt): the backdrop's particles stay the same from frame to frame. */
internal fun rnd(i: Int, salt: Int = 0): Float {
    var x = i * 374761393 + salt * 668265263
    x = (x xor (x ushr 13)) * 1274126177
    x = x xor (x ushr 16)
    return (x and 0xFFFFFF) / 16777215f
}

/** When true (weak GPUs or user battery-saver choice), decorative launcher loops stay on a still frame. */
val LocalLiteUi = compositionLocalOf { false }

/** Whether decorative launcher animations should run (respects LocalLiteUi and Android's animator scale). */
@Composable
fun rememberUiAnimate(): Boolean {
    if (LocalLiteUi.current) return false
    val ctx = LocalContext.current
    return remember(ctx) {
        android.provider.Settings.Global.getFloat(
            ctx.contentResolver, android.provider.Settings.Global.ANIMATOR_DURATION_SCALE, 1f,
        ) > 0f
    }
}

/**
 * The animated backdrop behind every page: the game's night, a slow sunburst of light from the top corner, a glow of
 * energy from the bottom, embers (BT3), sparks (BT4) or motes (BT2) rising. Drawn in
 * the draw phase only (the clock is read there), so it never recomposes the page above it.
 */
@Composable
fun GameBackdrop(modifier: Modifier = Modifier, animate: Boolean = true) {
    val game = LocalGame.current
    val p = paletteOf(game)
    val dark = MaterialTheme.colorScheme.background.luminance() < 0.4f
    val runAnim = animate && rememberUiAnimate()
    val clock by if (runAnim) {
        rememberInfiniteTransition(label = "backdrop").animateFloat(
            0f, 1f, infiniteRepeatable(tween(30000, easing = LinearEasing)), label = "clock",
        )
    } else {
        remember { mutableFloatStateOf(0.23f) }
    }
    val primary = MaterialTheme.colorScheme.primary
    val secondary = MaterialTheme.colorScheme.secondary
    val scratchPath = remember { Path() }
    Canvas(modifier.kiBackground(primary, secondary)) {
        val time = clock * 30f // seconds, 0..30
        val w = size.width
        val h = size.height
        val strength = if (dark) 1f else 0.45f
        // the sunburst: long thin rays turning slowly around a point above the top-right corner
        val origin = Offset(w * 0.92f, -h * 0.08f)
        val reach = size.maxDimension * 1.25f
        val rays = if (runAnim) 8 else 6
        for (i in 0 until rays) {
            val a = (i.toFloat() / rays) * 2f * PI.toFloat() + time * 0.035f
            val spread = 0.045f + 0.03f * rnd(i, 3)
            scratchPath.reset()
            scratchPath.moveTo(origin.x, origin.y)
            scratchPath.lineTo(origin.x + cos(a - spread) * reach, origin.y + sin(a - spread) * reach)
            scratchPath.lineTo(origin.x + cos(a + spread) * reach, origin.y + sin(a + spread) * reach)
            scratchPath.close()
            val pulse = 0.5f + 0.5f * sin(time * 0.6f + i * 1.3f)
            drawPath(
                scratchPath,
                Brush.radialGradient(
                    0f to p.warm.copy(alpha = (0.07f + 0.04f * pulse) * strength),
                    1f to Color.Transparent,
                    center = origin, radius = reach,
                ),
            )
        }
        // the energy rising from the bottom: a broad glow that breathes
        val breath = 0.5f + 0.5f * sin(time * 0.9f)
        drawRect(
            Brush.radialGradient(
                0f to p.hot.copy(alpha = (0.16f + 0.06f * breath) * strength),
                1f to Color.Transparent,
                center = Offset(w * 0.5f, h * 1.08f),
                radius = size.maxDimension * 0.7f,
            ),
        )
        when (game) {
            Game.BT2 -> scouterRings(p, time, strength)
            Game.BT4 -> hexGrid(p, time, strength, scratchPath)
            Game.BTBR -> {
                speedLines(p, time, strength)
                hexGrid(p, time * 0.7f, strength * 0.6f, scratchPath)
            }
            else -> speedLines(p, time, strength)
        }
        // the particles
        val count = if (runAnim) 22 else 14
        for (i in 0 until count) {
            val speed = 0.018f + 0.035f * rnd(i, 1)
            val phase = rnd(i, 2)
            val life = ((time * speed + phase) % 1f)
            val y = h * (1.05f - 1.15f * life)
            val sway = sin(time * (0.4f + rnd(i, 4)) + i) * w * 0.02f
            val x = w * rnd(i, 5) + sway
            val r = (1.2f + 2.8f * rnd(i, 6)).dp.toPx() * (if (game == Game.BT4) 0.8f else 1f)
            val fade = (if (life < 0.15f) life / 0.15f else if (life > 0.75f) (1f - life) / 0.25f else 1f).coerceIn(0f, 1f)
            val c = if (i % 3 == 0) p.warm else p.hot
            drawCircle(c.copy(alpha = 0.20f * fade * strength), r * 2.4f, Offset(x, y))
            drawCircle(c.copy(alpha = 0.72f * fade * strength), r, Offset(x, y))
        }
    }
}

/** BT3: faint diagonal speed lines sweeping across, like the menus' streaks of energy. */
private fun DrawScope.speedLines(p: GamePalette, time: Float, strength: Float) {
    val w = size.width
    val h = size.height
    for (i in 0 until 5) {
        val life = ((time * (0.05f + 0.04f * rnd(i, 7)) + rnd(i, 8)) % 1f)
        val y = h * (0.15f + 0.75f * rnd(i, 9))
        val x = -w * 0.4f + life * w * 1.8f
        val len = w * (0.18f + 0.2f * rnd(i, 10))
        val a = (sin(life * PI.toFloat())) * 0.11f * strength
        drawLine(
            Brush.horizontalGradient(listOf(Color.Transparent, p.warm.copy(alpha = a), Color.Transparent), startX = x, endX = x + len),
            Offset(x, y), Offset(x + len, y - len * 0.18f), strokeWidth = 1.6.dp.toPx(), cap = StrokeCap.Round,
        )
    }
}

/** BT4: a faint hexagon grid with a slow wave of light passing over it. */
private fun DrawScope.hexGrid(p: GamePalette, time: Float, strength: Float, hex: Path) {
    val r = 38.dp.toPx()
    val dx = r * 1.732f
    val dy = r * 1.5f
    val wave = (time * 0.08f) % 1f
    val stroke = Stroke(1.dp.toPx())
    var row = 0
    var y = 0f
    while (y < size.height + r) {
        var x = if (row % 2 == 0) 0f else dx / 2f
        while (x < size.width + r) {
            val d = abs((x + y) / (size.width + size.height) - wave)
            val a = (0.025f + 0.09f * (1f - (d * 8f).coerceAtMost(1f))) * strength
            if (a > 0.03f * strength) {
                hex.reset()
                for (k in 0 until 6) {
                    val ang = PI.toFloat() / 3f * k + PI.toFloat() / 6f
                    val px = x + cos(ang) * r * 0.92f
                    val py = y + sin(ang) * r * 0.92f
                    if (k == 0) hex.moveTo(px, py) else hex.lineTo(px, py)
                }
                hex.close()
                drawPath(hex, p.hot.copy(alpha = a), style = stroke)
            }
            x += dx
        }
        y += dy
        row++
    }
}

/** BT2: a scouter's rings and its sweeping line in a corner. */
private fun DrawScope.scouterRings(p: GamePalette, time: Float, strength: Float) {
    val c = Offset(size.width * 0.9f, size.height * 0.12f)
    for (k in 1..4) {
        drawCircle(p.hot.copy(alpha = 0.06f * strength), radius = k * 46.dp.toPx(), center = c, style = Stroke(1.dp.toPx()))
    }
    val a = time * 0.9f
    val len = 4 * 46.dp.toPx()
    drawLine(p.hot.copy(alpha = 0.14f * strength), c, Offset(c.x + cos(a) * len, c.y + sin(a) * len), strokeWidth = 1.5.dp.toPx())
}

private fun Color.luminance(): Float = 0.299f * red + 0.587f * green + 0.114f * blue

// ---- The Play button, one design per game

/** BT3's slanted bar: the left and right sides lean like the menus' bars. */
private val SlantShape = GenericShape { size, _ ->
    val s = size.height * 0.32f
    moveTo(s, 0f); lineTo(size.width, 0f); lineTo(size.width - s, size.height); lineTo(0f, size.height); close()
}

/**
 * The big Play button. BT3: a slanted bar of fire with flames licking its top edge; BT4: a cut-cornered glass with
 * lightning running round it; BT2: a capsule with a scouter's scan passing over it. A press sends out a shockwave and
 * a flash before the game starts, and the button gives a little.
 */
@Composable
fun GamePlayButton(enabled: Boolean, label: String, onClick: () -> Unit, modifier: Modifier = Modifier) {
    val game = LocalGame.current
    val ctx = androidx.compose.ui.platform.LocalContext.current
    val p = paletteOf(game)
    val runAnim = enabled && rememberUiAnimate()
    val clock by if (runAnim) {
        rememberInfiniteTransition(label = "play").animateFloat(
            0f, 1f, infiniteRepeatable(tween(6000, easing = LinearEasing)), label = "clock",
        )
    } else {
        remember { mutableFloatStateOf(0.25f) }
    }
    val breath by if (runAnim) {
        rememberInfiniteTransition(label = "play_b").animateFloat(
            0f, 1f, infiniteRepeatable(tween(1400, easing = FastOutSlowInEasing), RepeatMode.Reverse), label = "breath",
        )
    } else {
        remember { mutableFloatStateOf(0.5f) }
    }
    val scratchPath = remember { Path() }
    val burst = remember { Animatable(0f) }
    val press = remember { Animatable(1f) }
    val scope = rememberCoroutineScope()
    val shape: Shape = when (game) {
        Game.BT4 -> CutCornerShape(topStart = 22.dp, bottomEnd = 22.dp, topEnd = 6.dp, bottomStart = 6.dp)
        Game.BT2 -> RoundedCornerShape(50)
        Game.BTBR -> CutCornerShape(topStart = 24.dp, bottomEnd = 24.dp, topEnd = 4.dp, bottomStart = 4.dp)
        else -> SlantShape
    }
    val fill = when (game) {
        Game.BT4 -> listOf(Color(0xFF0D5C8A), Color(0xFF2FB8F0), Color(0xFF7A3FC4))
        Game.BT2 -> listOf(Color(0xFF0B6B3A), Color(0xFF2FB85A), Color(0xFF9BE05A))
        Game.BTBR -> listOf(Color(0xFF0A7D46), Color(0xFF1CC978), Color(0xFFFFCA28))
        else -> listOf(Dbz.GiOrangeDeep, Dbz.GiOrange, Dbz.BallAmber)
    }
    val textColor = when (game) { Game.BT4, Game.BT2 -> Color.White; Game.BTBR -> Color(0xFF041D12); else -> p.ink }
    Box(
        modifier.fillMaxWidth().height(88.dp).scale(press.value)
            .drawBehind {
                if (!enabled) return@drawBehind
                val time = clock * 6f
                // the aura: soft layers, larger as it breathes
                for (i in 3 downTo 1) {
                    val grow = (5f + 6f * i * (0.6f + 0.4f * breath)).dp.toPx()
                    drawRoundRect(
                        color = (if (i == 1) p.warm else p.hot).copy(alpha = 0.08f + 0.05f * breath / i),
                        topLeft = Offset(-grow, -grow * 0.55f),
                        size = Size(size.width + grow * 2, size.height + grow * 1.1f),
                        cornerRadius = CornerRadius(28.dp.toPx() + grow),
                    )
                }
                when (game) {
                    Game.BT4, Game.BTBR -> if (runAnim) lightningAround(p, time, scratchPath)
                    Game.BT2 -> {}
                    else -> if (runAnim) flames(p, time, breath, scratchPath)
                }
                // the press: a ring of ki that leaves the button
                val b = burst.value
                if (b > 0f) {
                    val grow = b * 70.dp.toPx()
                    drawRoundRect(
                        color = p.warm.copy(alpha = (1f - b) * 0.8f),
                        topLeft = Offset(-grow, -grow * 0.6f),
                        size = Size(size.width + grow * 2, size.height + grow * 1.2f),
                        cornerRadius = CornerRadius(30.dp.toPx() + grow),
                        style = Stroke((6f * (1f - b) + 1f).dp.toPx()),
                    )
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Box(
            Modifier.fillMaxSize().clip(shape)
                .background(
                    if (enabled) Brush.horizontalGradient(fill)
                    else Brush.horizontalGradient(listOf(Color(0xFF3A3D52), Color(0xFF2E3144))),
                )
                .border(2.dp, if (enabled) Color.White.copy(alpha = 0.5f) else Color(0x33FFFFFF), shape)
                .drawBehind {
                    if (!enabled) return@drawBehind
                    val time = clock * 6f
                    when (game) {
                        Game.BT2 -> { // the scouter's scan line and its grid
                            val x = size.width * ((time / 2.2f) % 1f)
                            drawRect(
                                Brush.horizontalGradient(
                                    listOf(Color.Transparent, Color.White.copy(alpha = 0.32f), Color.Transparent),
                                    startX = x - 40.dp.toPx(), endX = x + 6.dp.toPx(),
                                ),
                            )
                            var gx = 0f
                            while (gx < size.width) {
                                drawLine(Color.White.copy(alpha = 0.06f), Offset(gx, 0f), Offset(gx, size.height), 1.dp.toPx())
                                gx += 18.dp.toPx()
                            }
                        }
                        else -> { // a gleam passing over
                            val x = size.width * (((time / 2.6f) % 1f) * 1.8f - 0.4f)
                            drawRect(
                                Brush.linearGradient(
                                    0f to Color.Transparent, 0.5f to Color.White.copy(alpha = 0.3f), 1f to Color.Transparent,
                                    start = Offset(x - size.height, 0f), end = Offset(x + size.height, size.height),
                                ),
                            )
                        }
                    }
                    // the flash of the press
                    val b = burst.value
                    if (b > 0f) drawRect(Color.White.copy(alpha = (1f - b) * 0.55f))
                }
                .gamepadFocusRing(shape)
                .clickable(
                    enabled = enabled,
                    interactionSource = remember { MutableInteractionSource() },
                    indication = androidx.compose.material3.ripple(),
                ) {
                    com.dfdx047.dragonrage.audio.LauncherAudio.get(ctx).playSfx(com.dfdx047.dragonrage.audio.LauncherAudio.Sfx.LAUNCH)
                    scope.launch {
                        launch { press.animateTo(0.94f, tween(90)); press.animateTo(1f, tween(260)) }
                        burst.snapTo(0f)
                        burst.animateTo(1f, tween(420))
                        burst.snapTo(0f)
                        onClick()
                    }
                },
            contentAlignment = Alignment.Center,
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Box(
                    Modifier.size(48.dp).clip(if (game == Game.BT4) CutCornerShape(10.dp) else CircleShape).background(Color(0x33000000)),
                    contentAlignment = Alignment.Center,
                ) { Icon(Icons.Rounded.PlayArrow, null, Modifier.size(34.dp), tint = Color.White) }
                Spacer(Modifier.width(14.dp))
                Text(
                    label.uppercase(),
                    style = MaterialTheme.typography.headlineMedium.copy(
                        fontWeight = FontWeight.Black,
                        fontStyle = if (game == Game.BT2) FontStyle.Normal else FontStyle.Italic,
                    ),
                    color = if (enabled) textColor else Color(0xFF9A9CB0),
                )
            }
        }
    }
}

/** BT3: flame tongues along the top edge of the button, flickering. */
private fun DrawScope.flames(p: GamePalette, time: Float, breath: Float, tongue: Path) {
    val n = 9
    val fw = size.width / n * 0.55f
    for (i in 0 until n) {
        val x = size.width * (i + 0.5f) / n
        val flicker = 0.5f + 0.5f * sin(time * 7f + i * 1.9f) * sin(time * 3.1f + i)
        val fh = size.height * (0.18f + 0.28f * flicker) * (0.75f + 0.25f * breath)
        val top = 2.dp.toPx()
        tongue.reset()
        tongue.moveTo(x - fw, top)
        tongue.cubicTo(x - fw * 0.6f, top - fh * 0.45f, x - fw * 0.1f, top - fh * 0.7f, x + fw * 0.15f * sin(time * 5f + i), top - fh)
        tongue.cubicTo(x + fw * 0.2f, top - fh * 0.6f, x + fw * 0.6f, top - fh * 0.4f, x + fw, top)
        tongue.close()
        drawPath(
            tongue,
            Brush.verticalGradient(
                listOf(p.warm.copy(alpha = 0.0f), p.warm.copy(alpha = 0.55f), p.hot.copy(alpha = 0.8f)),
                startY = top - fh, endY = top,
            ),
        )
    }
}

/** BT4: short jagged bolts crawling round the border, a new shape every tenth of a second. */
private fun DrawScope.lightningAround(p: GamePalette, time: Float, path: Path) {
    val step = (time * 10f).toInt()
    val perimeter = 2f * (size.width + size.height)
    for (k in 0 until 3) {
        val seed = step * 7 + k * 131
        val start = rnd(seed, 11) * perimeter
        val len = perimeter * (0.06f + 0.06f * rnd(seed, 12))
        path.reset()
        val segs = 7
        for (s in 0..segs) {
            val d = (start + len * s / segs) % perimeter
            val (bx, by) = when {
                d < size.width -> d to 0f
                d < size.width + size.height -> size.width to (d - size.width)
                d < 2 * size.width + size.height -> (size.width - (d - size.width - size.height)) to size.height
                else -> 0f to (size.height - (d - 2 * size.width - size.height))
            }
            val jitter = (rnd(seed + s, 13) - 0.5f) * 14.dp.toPx()
            if (s == 0) path.moveTo(bx, by + jitter) else path.lineTo(bx + jitter * 0.5f, by + jitter)
        }
        drawPath(path, p.cold.copy(alpha = 0.35f), style = Stroke(4.dp.toPx(), cap = StrokeCap.Round))
        drawPath(path, Color.White.copy(alpha = 0.85f), style = Stroke(1.4.dp.toPx(), cap = StrokeCap.Round))
    }
}

// ---- Short captions with the rest behind a "?"

/** The first sentence of a long explanation, for a one-line caption (the whole text goes behind the "?"). */
fun shortCaption(text: String, max: Int = 90): String {
    val t = text.trim()
    if (t.length <= max) return t
    val ends = listOf(". ", "! ", "? ", "\n", ": ", "; ")
    val cut = ends.map { t.indexOf(it, 20) }.filter { it in 20..max }.minOrNull()
    if (cut != null) return t.substring(0, cut + 1).trim().trimEnd(':', ';')
    val space = t.lastIndexOf(' ', max - 1).takeIf { it > 30 } ?: max
    return t.substring(0, space).trimEnd(',', ' ') + "…"
}

/** A small "?" that opens the whole explanation. */
@Composable
fun HelpButton(title: String, text: String, modifier: Modifier = Modifier) {
    var open by remember { mutableStateOf(false) }
    IconButton(onClick = { open = true }, modifier = modifier.size(32.dp)) {
        Icon(
            Icons.AutoMirrored.Rounded.HelpOutline, stringResource(R.string.help),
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

/** A caption: short, one line or two; when the text is longer, the rest is behind a "?" (with [title] on top). */
@Composable
fun Hint(text: String, title: String = "", color: Color = MaterialTheme.colorScheme.onSurfaceVariant) {
    val short = shortCaption(text)
    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(4.dp)) {
        Text(short, style = MaterialTheme.typography.bodySmall, color = color, modifier = Modifier.weight(1f, fill = false))
        if (short != text.trim()) HelpButton(title.ifEmpty { stringResource(R.string.help) }, text)
    }
}

/** One line of a page whose items open other pages (the "More" page): an icon, a name, a one-line text and an arrow. */
@Composable
fun PageTile(
    icon: androidx.compose.ui.graphics.vector.ImageVector, title: String, text: String, accent: Color,
    modifier: Modifier = Modifier, onClick: () -> Unit,
) {
    val shape = MaterialTheme.shapes.medium
    val ctx = androidx.compose.ui.platform.LocalContext.current
    Row(
        modifier.clip(shape).background(MaterialTheme.colorScheme.surfaceContainer.copy(alpha = 0.92f))
            .border(1.dp, accent.copy(alpha = 0.35f), shape)
            .gamepadFocusRing(shape, accent)
            .clickable {
                com.dfdx047.dragonrage.audio.LauncherAudio.get(ctx).playSfx(com.dfdx047.dragonrage.audio.LauncherAudio.Sfx.CONFIRM)
                onClick()
            }.padding(horizontal = 14.dp, vertical = 12.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        Box(Modifier.size(42.dp).clip(CircleShape).background(accent.copy(alpha = 0.18f)), contentAlignment = Alignment.Center) {
            Icon(icon, null, tint = accent, modifier = Modifier.size(22.dp))
        }
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
            Text(title, style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.onSurface, maxLines = 1)
            if (text.isNotEmpty()) Text(text, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 2)
        }
        Icon(Icons.AutoMirrored.Rounded.KeyboardArrowRight, null, tint = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

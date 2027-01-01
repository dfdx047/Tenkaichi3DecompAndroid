// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.components

import android.provider.Settings
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.State
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawWithCache
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.rotate
import androidx.compose.ui.graphics.drawscope.translate
import androidx.compose.ui.platform.LocalContext
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.floor
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.sin
import kotlin.math.sqrt
import kotlin.random.Random

/**
 * The stage behind the Play button: a rocky wasteland under a storm, seen from far away, no characters.
 *
 *  - choosing the disc ([charge] 0, not [ready]): dark sky, clouds rolling, lightning falling on the plain, wind
 *    blowing dust, rocks lifting off the cracked ground;
 *  - reading the disc ([charge] 0..1): a Kamehameha (blue, from the left) and a Galick Gun (purple, from the right)
 *    grow towards the middle with the progress, the cracks lighting in their colours;
 *  - [ready] after a read: the two waves meet with an impact (flash, shockwave, shake, the floating rocks broken);
 *  - [ready]: the beam struggle goes on, the meeting point pushed back and forth, a shockwave every few seconds.
 *
 * What only depends on the size (mountains, cracks, rock shapes) is built once in drawWithCache and the clock is read
 * in the draw phase only, so it never recomposes. With the system's animations off it is one still frame.
 */
@Composable
fun RageStage(charge: Float, reading: Boolean, ready: Boolean, modifier: Modifier = Modifier, content: @Composable BoxScope.() -> Unit = {}) {
    val animate = rememberUiAnimate()
    val time: State<Float> = if (animate) {
        rememberInfiniteTransition(label = "stage").animateFloat(
            0f, LOOP_S, infiniteRepeatable(tween((LOOP_S * 1000).toInt(), easing = LinearEasing), RepeatMode.Restart), label = "t",
        )
    } else {
        remember { mutableFloatStateOf(STILL_T) }
    }
    // how far the waves have come (follows the read, never backwards while it lasts), the clash (0..1) and the
    // impact (0 at the meeting, 1 once it is over)
    val shown = remember { Animatable(0f) }
    val clash = remember { Animatable(if (ready) 1f else 0f) }
    val impact = remember { Animatable(1f) }
    var sawReading by remember { mutableStateOf(false) }
    var wasReady by remember { mutableStateOf(ready) }
    if (reading) sawReading = true
    // ready that came while the page was open: a read just ended, even one too quick to be seen (BT2 reads in place)
    if (ready && !wasReady) sawReading = true
    wasReady = ready
    LaunchedEffect(reading, charge) {
        if (reading) shown.animateTo(max(shown.value, charge.coerceIn(0f, 0.97f)), tween(700))
    }
    LaunchedEffect(ready, reading) {
        when {
            ready && sawReading && animate -> {
                // a read that ended (however fast): the waves finish their way, meet, and the struggle starts
                clash.snapTo(0f)
                shown.animateTo(1f, tween((MIN_TRAVEL_MS * (1f - shown.value)).toInt() + 250, easing = LinearEasing))
                sawReading = false
                impact.snapTo(0f)
                clash.animateTo(1f, tween(450))
                impact.animateTo(1f, tween(IMPACT_MS, easing = LinearEasing))
            }
            ready -> { clash.snapTo(1f); shown.snapTo(1f) }
            !reading -> { sawReading = false; clash.animateTo(0f, tween(600)); shown.animateTo(0f, tween(600)) }
        }
    }

    Box(modifier) {
        Spacer(
            Modifier.fillMaxSize().drawWithCache {
                val scene = Stage(size)
                onDrawBehind { scene.draw(this, time.value, shown.value, clash.value, impact.value) }
            },
        )
        content()
    }
}

private const val LOOP_S = 60f        // every period below divides it: no seam
private const val STILL_T = 13.7f
private const val IMPACT_MS = 1800
private const val MIN_TRAVEL_MS = 2600f   // the waves' whole way when a read is quicker than that
private const val SHOCK_PERIOD = 5f
private const val BOLT_PERIOD = 2f
private const val TAU = (2 * PI).toFloat()

private val SkyTop = Color(0xFF080914)
private val SkyMid = Color(0xFF191B33)
private val SkyLow = Color(0xFF342C48)
private val Cloud = Color(0xFF272A44)
private val CloudLit = Color(0xFF6A6894)
private val Ridge1 = Color(0xFF23253C)
private val Ridge2 = Color(0xFF141626)
private val GroundTop = Color(0xFF221F2B)
private val GroundBottom = Color(0xFF060609)
private val RockLight = Color(0xFF6E6B80)
private val RockDark = Color(0xFF09090C)
private val Dust = Color(0xFF8E8496)
private val Bolt = Color(0xFFE4E8FF)
private val Kame = Color(0xFF3FB4FF)          // Kamehameha
private val KameCore = Color(0xFFE6F8FF)
private val Galick = Color(0xFFB04DFF)        // Galick Gun
private val GalickCore = Color(0xFFF7E8FF)

private class Rock(
    val shape: Path, val radius: Float, val baseX: Float, val groundY: Float,
    val period: Float, val phase: Float, val spin: Float, val lift: Float, val shards: List<Shard>,
)

private class Shard(val shape: Path, val dx: Float, val dy: Float, val spin: Float)

private class Mote(val x: Float, val y: Float, val speed: Float, val size: Float, val phase: Float)

private class Stage(size: Size) {
    val w = size.width
    val h = size.height
    val horizon = h * 0.62f
    val cx = w * 0.5f
    val cy = h * 0.36f
    val unit = min(w, h)

    private val farRidge = ridge(Random(7), horizon - h * 0.06f, h * 0.20f)
    private val nearRidge = ridge(Random(19), horizon - h * 0.01f, h * 0.10f)
    private val cracks = buildCracks(Random(3))
    private val rocks = buildRocks(Random(21))
    private val clouds = List(9) { val r = Random(40 + it); Mote(r.nextFloat(), r.nextFloat() * 0.35f, 0.3f + r.nextFloat() * 0.7f, 0.5f + r.nextFloat(), r.nextFloat()) }
    private val wind = List(28) { val r = Random(200 + it); Mote(r.nextFloat(), r.nextFloat(), 0.7f + r.nextFloat() * 1.3f, 0.5f + r.nextFloat(), r.nextFloat()) }
    private val motes = List(40) { val r = Random(100 + it); Mote(r.nextFloat(), r.nextFloat(), 0.4f + r.nextFloat() * 1.2f, 0.6f + r.nextFloat() * 1.8f, r.nextFloat()) }
    private val sparks = List(30) { val r = Random(300 + it); Mote(r.nextFloat() * TAU, r.nextFloat(), 0.6f + r.nextFloat() * 1.4f, 0.8f + r.nextFloat() * 1.6f, r.nextFloat()) }
    private val path = Path()

    private fun noise(r: Random, n: Int): (Float) -> Float {
        val k = FloatArray(n + 2) { r.nextFloat() }
        return { x ->
            val f = x.coerceIn(0f, 1f) * n
            val i = f.toInt()
            val t = (1 - cos((f - i) * PI.toFloat())) / 2
            k[i] * (1 - t) + k[i + 1] * t
        }
    }

    /** A jagged mountain line, sharper than a mesa: rocky peaks. */
    private fun ridge(r: Random, base: Float, height: Float): Path {
        val n1 = noise(r, 6); val n2 = noise(r, 17); val n3 = noise(r, 41)
        val p = Path()
        p.moveTo(0f, horizon + 2f)
        for (i in 0..110) {
            val f = i / 110f
            val v = 0.55f * n1(f) + 0.30f * n2(f) + 0.15f * n3(f)
            // a little lower in the middle, where the waves meet
            val dip = 1f - 0.45f * (1f - abs(f - 0.5f) * 2f).coerceIn(0f, 1f).pow(2)
            p.lineTo(f * w, base - height * v * dip)
        }
        p.lineTo(w, horizon + 2f)
        p.close()
        return p
    }

    private fun buildCracks(r: Random): List<Path> = List(11) { i ->
        val p = Path()
        val ang = PI.toFloat() * (0.04f + 0.92f * i / 10f) + (r.nextFloat() - 0.5f) * 0.15f
        var x = cx + (r.nextFloat() - 0.5f) * unit * 0.05f
        var y = horizon + h * 0.04f
        p.moveTo(x, y)
        val len = unit * (0.05f + r.nextFloat() * 0.04f)
        for (s in 0 until 4 + r.nextInt(4)) {
            val a = ang + (r.nextFloat() - 0.5f) * 0.8f
            val grow = 1f + s * 0.3f
            x += cos(a) * len * grow
            y += abs(sin(a)) * len * 0.5f * grow
            p.lineTo(x, y)
        }
        p
    }

    private fun rockShape(r: Random, radius: Float, verts: Int): Path {
        val p = Path()
        for (i in 0 until verts) {
            val a = i / verts.toFloat() * TAU
            val rr = radius * (0.62f + r.nextFloat() * 0.48f)
            if (i == 0) p.moveTo(cos(a) * rr, sin(a) * rr * 0.8f) else p.lineTo(cos(a) * rr, sin(a) * rr * 0.8f)
        }
        p.close()
        return p
    }

    private fun buildRocks(r: Random): List<Rock> = List(14) { i ->
        val side = if (i % 2 == 0) -1f else 1f
        val spread = 0.08f + (i / 14f) * 0.38f + r.nextFloat() * 0.05f
        val radius = unit * (0.022f + r.nextFloat() * 0.035f) * (if (i < 4) 1.3f else 1f)
        Rock(
            shape = rockShape(r, radius, 7 + r.nextInt(3)),
            radius = radius,
            baseX = cx + side * w * spread,
            groundY = horizon + h * (0.04f + r.nextFloat() * 0.22f),
            period = listOf(6f, 7.5f, 10f, 12f)[r.nextInt(4)],
            phase = r.nextFloat(),
            spin = (r.nextFloat() - 0.5f) * 1.4f,
            lift = h * (0.18f + r.nextFloat() * 0.30f),
            shards = List(5) {
                val a = it / 5f * TAU + r.nextFloat()
                Shard(rockShape(r, radius * (0.3f + r.nextFloat() * 0.2f), 5), cos(a), sin(a) - 0.6f, (r.nextFloat() - 0.5f) * 8f)
            },
        )
    }

    fun draw(d: DrawScope, t: Float, charge: Float, k: Float, impact: Float) = with(d) {
        val hit = 1f - impact                                   // 1 at the moment the waves meet, then 0
        val shockT = (t % SHOCK_PERIOD) / SHOCK_PERIOD
        var shake = if (k > 0.05f && shockT < 0.1f) (1f - shockT / 0.1f) * k * unit * 0.005f else 0f
        shake += hit.pow(2) * unit * 0.03f
        shake += charge * (1f - k) * unit * 0.0025f              // the ground trembles while they charge
        val sx = sin(t * 91f) * shake
        val sy = cos(t * 77f) * shake
        // the meeting point: in the middle at the impact, then pushed back and forth
        val push = sin(t * TAU / 6f) * 0.6f + sin(t * TAU / 2.5f) * 0.25f + sin(t * TAU / 1.2f) * 0.15f
        val clashX = cx + push * w * 0.07f * k * impact
        val clashY = cy + sin(t * TAU / 3f) * h * 0.01f
        val energy = max(charge, k)

        translate(sx, sy) {
            sky(t, energy, k, clashX, clashY)
            lightning(t, k)
            ground(t, charge, k, clashX)
            wind(t, k)
            motes(t, energy)
            rocks(t, energy, k, clashX, clashY)
            if (energy > 0.005f) {
                if (k > 0.01f) shockwave(shockT, k * impact, clashX)
                if (hit > 0f) impactWave(hit)
                beams(t, charge, k, clashX, clashY)
                if (k > 0.01f) {
                    core(t, k, clashX, clashY, hit)
                    sparks(t, k, clashX, clashY)
                }
            }
        }
        // the flash of the impact over everything
        if (hit > 0.8f) drawRect(Color.White.copy(alpha = ((hit - 0.8f) / 0.2f) * 0.85f))
        vignette()
    }

    private fun DrawScope.sky(t: Float, energy: Float, k: Float, clashX: Float, clashY: Float) {
        drawRect(Brush.verticalGradient(0f to SkyTop, 0.5f to SkyMid, 1f to SkyLow, endY = horizon))
        // storm clouds rolling slowly; their bellies lit by the lightning and by the waves
        val flash = boltFlash(t) * (1f - 0.4f * k)
        for (c in clouds) {
            val x = ((c.x + t * 0.006f * c.speed) % 1.3f) * w * 1.0f - w * 0.15f
            val y = h * (0.02f + c.y)
            val rx = w * (0.16f + 0.10f * c.size)
            val ry = h * (0.10f + 0.05f * c.size)
            val lit = lerp(Cloud, CloudLit, (flash * 0.8f + energy * 0.25f).coerceIn(0f, 1f))
            drawOval(
                Brush.radialGradient(listOf(lit.copy(alpha = 0.85f), lit.copy(alpha = 0f)), Offset(x, y), max(rx, ry)),
                topLeft = Offset(x - rx, y - ry), size = Size(rx * 2, ry * 2),
            )
        }
        if (flash > 0.01f) drawRect(Color(0xFF9AA4FF).copy(alpha = 0.18f * flash), size = Size(w, horizon), blendMode = BlendMode.Plus)
        // the waves' light on the sky: blue on the left, purple on the right
        if (energy > 0.01f) {
            val r = unit * 1.1f
            drawCircle(Brush.radialGradient(listOf(Kame.copy(alpha = 0.16f * energy), Color.Transparent), Offset(0f, cy), r), r, Offset(0f, cy))
            drawCircle(Brush.radialGradient(listOf(Galick.copy(alpha = 0.16f * energy), Color.Transparent), Offset(w, cy), r), r, Offset(w, cy))
        }
        if (k > 0.01f) {
            val r = unit * 0.9f
            drawCircle(Brush.radialGradient(listOf(Color(0xFFE9DDFF).copy(alpha = 0.18f * k), Color.Transparent), Offset(clashX, clashY), r), r, Offset(clashX, clashY))
        }
        drawPath(farRidge, Brush.verticalGradient(listOf(Ridge1, Color(0xFF2A2638)), startY = horizon - h * 0.28f, endY = horizon))
        // the peaks' edge lit by the storm (and by the lightning)
        val rim = (0.10f + 0.45f * flash + 0.15f * energy).coerceIn(0f, 1f)
        drawPath(farRidge, Color(0xFF9C98C8).copy(alpha = rim), style = Stroke(unit * 0.004f))
        drawPath(nearRidge, Brush.verticalGradient(listOf(Ridge2, Color(0xFF1A1823)), startY = horizon - h * 0.12f, endY = horizon))
        drawPath(nearRidge, Color(0xFF7C78A8).copy(alpha = rim * 0.7f), style = Stroke(unit * 0.003f))
    }

    /** How bright the current lightning is (0..1): one bolt in each BOLT_PERIOD, at a random moment of it. */
    private fun boltFlash(t: Float): Float {
        val slot = floor(t / BOLT_PERIOD).toInt()
        val r = Random(slot * 977 + 13)
        val at = r.nextFloat() * (BOLT_PERIOD - 0.5f)
        val local = t - slot * BOLT_PERIOD - at
        if (local < 0f || local > 0.35f) return 0f
        // two strokes: a flash, a short dark, a second flash
        return when {
            local < 0.08f -> 1f
            local < 0.14f -> 0.25f
            local < 0.22f -> 0.8f
            else -> (0.35f - local) / 0.13f * 0.5f
        }
    }

    private fun DrawScope.lightning(t: Float, k: Float) {
        val f = boltFlash(t)
        if (f <= 0f) return
        val slot = floor(t / BOLT_PERIOD).toInt()
        val r = Random(slot * 977 + 13)
        r.nextFloat() // (the moment, read in boltFlash)
        // away from the middle, where the waves are
        val side = if (r.nextBoolean()) -1f else 1f
        var x = cx + side * w * (0.18f + r.nextFloat() * 0.30f)
        var y = 0f
        val groundY = horizon + h * (0.02f + r.nextFloat() * 0.08f)
        path.reset()
        path.moveTo(x, y)
        val forks = ArrayList<Pair<Offset, Float>>()
        val steps = 10
        for (i in 1..steps) {
            x += (r.nextFloat() - 0.5f) * unit * 0.09f
            y = groundY * i / steps
            path.lineTo(x, y)
            if (i in 3..7 && r.nextFloat() < 0.35f) forks += Offset(x, y) to (if (r.nextBoolean()) 1f else -1f)
        }
        val a = f * (1f - 0.3f * k)
        drawPath(path, Color(0xFF8C96FF).copy(alpha = 0.35f * a), style = Stroke(unit * 0.022f, cap = StrokeCap.Round, join = StrokeJoin.Round), blendMode = BlendMode.Plus)
        drawPath(path, Bolt.copy(alpha = a), style = Stroke(unit * 0.005f, cap = StrokeCap.Round, join = StrokeJoin.Round), blendMode = BlendMode.Plus)
        for ((o, dir) in forks) {
            path.reset()
            path.moveTo(o.x, o.y)
            var fx = o.x; var fy = o.y
            for (j in 0 until 4) {
                fx += dir * unit * (0.02f + r.nextFloat() * 0.03f)
                fy += unit * (0.02f + r.nextFloat() * 0.025f)
                path.lineTo(fx, fy)
            }
            drawPath(path, Bolt.copy(alpha = 0.6f * a), style = Stroke(unit * 0.0025f, cap = StrokeCap.Round), blendMode = BlendMode.Plus)
        }
        // where it strikes: a light on the ground
        drawOval(
            Brush.radialGradient(listOf(Bolt.copy(alpha = 0.45f * a), Color.Transparent), Offset(x, groundY), unit * 0.12f),
            topLeft = Offset(x - unit * 0.12f, groundY - unit * 0.03f), size = Size(unit * 0.24f, unit * 0.06f), blendMode = BlendMode.Plus,
        )
    }

    private fun DrawScope.ground(t: Float, charge: Float, k: Float, clashX: Float) {
        drawRect(Brush.verticalGradient(listOf(GroundTop, GroundBottom), startY = horizon, endY = h), topLeft = Offset(0f, horizon), size = Size(w, h - horizon))
        val energy = max(charge, k)
        if (k > 0.01f) {
            val gy = horizon + h * 0.06f
            drawOval(
                Brush.radialGradient(listOf(Color(0xFFD9C8FF).copy(alpha = 0.22f * k), Color.Transparent), Offset(clashX, gy), unit * 0.5f),
                topLeft = Offset(clashX - unit * 0.55f, gy - unit * 0.1f), size = Size(unit * 1.1f, unit * 0.2f),
            )
        }
        // the cracks glow in the colour of the wave on their side, more as the waves grow
        val glow = 0.06f + 0.04f * sin(t * TAU / 5f) + energy * (0.35f + 0.12f * sin(t * 23f))
        for ((i, c) in cracks.withIndex()) {
            drawPath(c, Color(0xFF040405), style = Stroke(unit * 0.006f, cap = StrokeCap.Round))
            val col = if (i < cracks.size / 2) Galick else Kame
            drawPath(c, col.copy(alpha = glow.coerceIn(0f, 1f)), style = Stroke(unit * 0.0028f, cap = StrokeCap.Round), blendMode = BlendMode.Plus)
        }
    }

    /** Wind: fast thin streaks blowing across, stronger in the storm before the clash. */
    private fun DrawScope.wind(t: Float, k: Float) {
        val dir = if (k > 0.5f) 0f else 1f
        for (s in wind) {
            val life = (t * 0.35f * s.speed + s.phase) % 1f
            val x = -w * 0.2f + life * w * 1.4f
            val y = h * (0.1f + s.y * 0.75f) + sin(life * TAU + s.phase * 9f) * h * 0.015f
            val len = unit * (0.06f + 0.08f * s.size)
            val a = sin(life * PI.toFloat()) * (0.10f + 0.06f * s.size) * (0.5f + 0.5f * dir)
            drawLine(Color(0xFFB8B4D0).copy(alpha = a), Offset(x - len, y + len * 0.04f), Offset(x, y), strokeWidth = unit * 0.002f, cap = StrokeCap.Round)
        }
    }

    private fun DrawScope.motes(t: Float, energy: Float) {
        for (m in motes) {
            val life = (t * 0.08f * m.speed + m.phase) % 1f
            val x = ((m.x + life * 0.35f) % 1f) * w
            val y = horizon + h * (0.02f + m.y * 0.30f) - life * h * (0.18f + 0.10f * energy)
            val a = sin(life * PI.toFloat()) * (0.2f + 0.15f * energy)
            drawCircle(Dust.copy(alpha = a), m.size * unit * 0.0028f, Offset(x, y))
        }
    }

    private fun DrawScope.rocks(t: Float, energy: Float, k: Float, clashX: Float, clashY: Float) {
        for (r in rocks) {
            val life = ((t / r.period) + r.phase) % 1f
            val bob = sin((t / r.period + r.phase) * TAU * 2f) * h * 0.01f
            // calm: lift off the ground, hang, settle back; charging: higher; clash: rise and break at 0.72
            val riseCalm = r.lift * (0.45f + 0.35f * energy) * smooth(min(1f, life * 2.5f)) * (1f - smooth(max(0f, (life - 0.85f) / 0.15f)))
            val riseClash = r.lift * smooth(min(1f, life / 0.25f))
            val rise = riseCalm * (1f - k) + riseClash * k
            val x = r.baseX + (if (r.baseX < cx) -1f else 1f) * w * 0.04f * life * k
            val y = r.groundY - rise + bob
            val angle = (t * r.spin * 30f + r.phase * 360f) % 360f
            val light = if (x < clashX) Kame else Galick
            val lightA = 0.28f + 0.4f * energy + 0.3f * boltFlash(t)
            drawOval(Color.Black.copy(alpha = 0.35f * (1f - min(1f, rise / (r.lift + 1f)) * 0.7f)), Offset(x - r.radius * 1.1f, r.groundY + r.radius * 0.35f), Size(r.radius * 2.2f, r.radius * 0.5f))
            if (k > 0.5f && life > 0.72f) {
                val s = (life - 0.72f) / 0.28f
                val fade = (1f - s).coerceIn(0f, 1f) * k
                if (s < 0.15f) {
                    drawCircle(Brush.radialGradient(listOf(light.copy(alpha = 0.6f * (1f - s / 0.15f) * k), Color.Transparent), Offset(x, y), r.radius * 3f), r.radius * 3f, Offset(x, y), blendMode = BlendMode.Plus)
                }
                for (sh in r.shards) {
                    val px = x + sh.dx * unit * 0.22f * s
                    val py = min(r.groundY + r.radius * 0.3f, y + sh.dy * unit * 0.22f * s + 0.45f * unit * s * s)
                    translate(px, py) {
                        rotate(angle + sh.spin * s * 120f, Offset.Zero) {
                            drawPath(sh.shape, Color(0xFF17161C).copy(alpha = fade))
                            drawPath(sh.shape, light.copy(alpha = lightA * fade), style = Stroke(unit * 0.0016f))
                        }
                    }
                }
            } else {
                val lx = if (energy > 0.2f) clashX - x else 0f
                val ly = if (energy > 0.2f) clashY - y else -1f
                val len = sqrt(lx * lx + ly * ly).coerceAtLeast(0.001f)
                val rad = -angle * PI.toFloat() / 180f
                val dx = (lx * cos(rad) - ly * sin(rad)) / len * r.radius
                val dy = (lx * sin(rad) + ly * cos(rad)) / len * r.radius
                translate(x, y) {
                    rotate(angle, Offset.Zero) {
                        drawPath(r.shape, Brush.linearGradient(listOf(RockDark, Color(0xFF1E1D25), RockLight), Offset(-dx, -dy), Offset(dx, dy)))
                        drawPath(r.shape, Brush.linearGradient(listOf(Color.Transparent, Color.Transparent, light.copy(alpha = lightA * 1.6f)), Offset(-dx, -dy), Offset(dx, dy)), style = Stroke(unit * 0.003f))
                    }
                }
                // small stones falling off a rock as it lifts
                if (rise > r.lift * 0.15f && life < 0.5f) {
                    for (j in 0 until 3) {
                        val fall = ((life * 4f + j * 0.33f) % 1f)
                        drawCircle(Color(0xFF2A2932).copy(alpha = 0.8f * (1f - fall)), r.radius * 0.12f, Offset(x + (j - 1) * r.radius * 0.5f, y + r.radius * 0.6f + fall * rise * 0.6f))
                    }
                }
            }
        }
    }

    private fun DrawScope.shockwave(s: Float, k: Float, clashX: Float) {
        if (s > 0.5f || k < 0.01f) return
        val p = s / 0.5f
        val ease = 1f - (1f - p).pow(3)
        val a = (1f - p) * 0.4f * k
        val gy = horizon + h * 0.06f
        val rx = unit * (0.05f + ease * 1.1f)
        drawOval(Color(0xFFEDE4FF).copy(alpha = a), topLeft = Offset(clashX - rx, gy - rx * 0.16f), size = Size(rx * 2f, rx * 0.32f), style = Stroke(unit * (0.012f * (1f - p) + 0.002f)), blendMode = BlendMode.Plus)
        drawOval(Dust.copy(alpha = a * 0.5f), topLeft = Offset(clashX - rx * 0.9f, gy - rx * 0.12f), size = Size(rx * 1.8f, rx * 0.24f), style = Stroke(unit * 0.03f * (1f - p)))
    }

    /** The meeting of the waves: a sphere of light and a ring over the ground, larger than the shockwaves after. */
    private fun DrawScope.impactWave(hit: Float) {
        val p = 1f - hit
        val ease = 1f - (1f - p).pow(3)
        val r = unit * (0.08f + ease * 1.6f)
        drawCircle(Color.White.copy(alpha = 0.5f * hit), r, Offset(cx, cy), style = Stroke(unit * 0.03f * hit + 1f), blendMode = BlendMode.Plus)
        drawCircle(Brush.radialGradient(listOf(Color(0xFFF2E9FF).copy(alpha = 0.7f * hit), Color.Transparent), Offset(cx, cy), r * 0.7f), r * 0.7f, Offset(cx, cy), blendMode = BlendMode.Plus)
        val gy = horizon + h * 0.06f
        drawOval(Color(0xFFEDE4FF).copy(alpha = 0.6f * hit), topLeft = Offset(cx - r * 1.3f, gy - r * 0.2f), size = Size(r * 2.6f, r * 0.4f), style = Stroke(unit * 0.02f * hit + 1f), blendMode = BlendMode.Plus)
    }

    /**
     * One wave: an uneven tube from off-screen to [tipX], glow layers then a white core, and a round head while it
     * is still on its way.
     */
    private fun DrawScope.beam(fromLeft: Boolean, t: Float, amount: Float, tipX: Float, tipY: Float, head: Float, color: Color, coreColor: Color) {
        val startX = if (fromLeft) -w * 0.08f else w * 1.08f
        val startY = cy + (if (fromLeft) h * 0.06f else -h * 0.04f)
        val thick = (0.55f + 0.45f * amount) * 1.5f
        for (layer in 0..3) {
            val width = unit * thick * when (layer) { 0 -> 0.17f; 1 -> 0.085f; 2 -> 0.04f; else -> 0.016f }
            val alpha = when (layer) { 0 -> 0.10f; 1 -> 0.2f; 2 -> 0.5f; else -> 0.95f }
            val col = when (layer) { 3 -> coreColor; 2 -> lerp(color, coreColor, 0.5f); else -> color }
            path.reset()
            for (i in 0..18) {
                val f = i / 18f
                val x = startX + (tipX - startX) * f
                val y = startY + (tipY - startY) * f * f * (3 - 2 * f)
                val wob = sin(f * 14f - t * (if (fromLeft) 22f else 19f)) * width * 0.12f
                if (i == 0) path.moveTo(x, y + wob) else path.lineTo(x, y + wob)
            }
            drawPath(path, col.copy(alpha = alpha), style = Stroke(width, cap = StrokeCap.Round), blendMode = BlendMode.Plus)
        }
        if (head > 0.01f) {
            val flick = 0.9f + 0.1f * sin(t * 40f + if (fromLeft) 0f else 2f)
            val r = unit * (0.06f + 0.05f * amount) * flick
            val c = Offset(tipX, tipY)
            drawCircle(Brush.radialGradient(listOf(coreColor.copy(alpha = 0.9f * head), color.copy(alpha = 0.45f * head), Color.Transparent), c, r * 1.8f), r * 1.8f, c, blendMode = BlendMode.Plus)
        }
    }

    private fun DrawScope.beams(t: Float, charge: Float, k: Float, clashX: Float, clashY: Float) {
        // while reading, each head goes from its edge to just short of the middle; ready, both are at the meeting point
        val gap = unit * 0.04f
        val leftTip = lerp(-w * 0.04f, cx - gap, smooth(charge))
        val rightTip = lerp(w * 1.04f, cx + gap, smooth(charge))
        val lx = lerp(leftTip, clashX, k)
        val rx = lerp(rightTip, clashX, k)
        val amount = max(charge, k)
        val head = 1f - k
        beam(true, t, amount, lx, lerp(cy, clashY, k), head, Kame, KameCore)
        beam(false, t, amount, rx, lerp(cy, clashY, k), head, Galick, GalickCore)
    }

    private fun DrawScope.core(t: Float, k: Float, clashX: Float, clashY: Float, hit: Float) {
        val flick = 0.85f + 0.15f * sin(t * 37f) * sin(t * 23f)
        val r = unit * (0.15f + 0.12f * hit) * flick
        val c = Offset(clashX, clashY)
        drawCircle(Brush.radialGradient(listOf(Color(0xFFFFF8FF).copy(alpha = 0.6f * k), Color(0xFFC9A8FF).copy(alpha = 0.2f * k), Color.Transparent), c, r * 1.8f), r * 1.8f, c, blendMode = BlendMode.Plus)
        drawCircle(Brush.radialGradient(listOf(Color.White.copy(alpha = k), Color.White.copy(alpha = 0.6f * k), Color.Transparent), c, r * 0.55f), r * 0.55f, c, blendMode = BlendMode.Plus)
        for (i in 0 until 8) {
            val rr = Random(floor(t * 12f + i * 3.7f).toInt() * 31 + i)
            val a0 = rr.nextFloat() * TAU
            val len = r * (0.8f + rr.nextFloat() * 1.3f)
            val mid = Offset(clashX + cos(a0) * len * 0.5f + (rr.nextFloat() - 0.5f) * r * 0.4f, clashY + sin(a0) * len * 0.5f + (rr.nextFloat() - 0.5f) * r * 0.4f)
            val end = Offset(clashX + cos(a0) * len, clashY + sin(a0) * len)
            val col = if (cos(a0) < 0) KameCore else GalickCore
            drawLine(col.copy(alpha = 0.6f * k), c, mid, strokeWidth = unit * 0.0035f, cap = StrokeCap.Round, blendMode = BlendMode.Plus)
            drawLine(col.copy(alpha = 0.4f * k), mid, end, strokeWidth = unit * 0.0025f, cap = StrokeCap.Round, blendMode = BlendMode.Plus)
        }
    }

    private fun DrawScope.sparks(t: Float, k: Float, clashX: Float, clashY: Float) {
        for (s in sparks) {
            val life = (t * 0.55f * s.speed + s.phase) % 1f
            val dist = unit * (0.05f + life * 0.45f * s.speed)
            val a = s.x
            val px = clashX + cos(a) * dist
            val py = clashY + sin(a) * dist * 0.6f + life * life * unit * 0.25f
            val tail = Offset(px - cos(a) * unit * 0.02f, py - sin(a) * unit * 0.012f - unit * 0.01f * life)
            val col = if (cos(a) < 0) KameCore else GalickCore
            drawLine(col.copy(alpha = (1f - life) * 0.8f * k), tail, Offset(px, py), strokeWidth = s.size * unit * 0.0022f, cap = StrokeCap.Round, blendMode = BlendMode.Plus)
        }
    }

    private fun DrawScope.vignette() {
        drawRect(Brush.radialGradient(0.55f to Color.Transparent, 1f to Color.Black.copy(alpha = 0.65f), center = Offset(cx, h * 0.45f), radius = max(w, h) * 0.75f))
        // darker at the bottom, for the button over it
        drawRect(Brush.verticalGradient(0.55f to Color.Transparent, 1f to Color.Black.copy(alpha = 0.6f)))
    }

    private fun smooth(x: Float): Float { val c = x.coerceIn(0f, 1f); return c * c * (3 - 2 * c) }
    private fun lerp(a: Float, b: Float, f: Float) = a + (b - a) * f
    private fun lerp(a: Color, b: Color, f: Float) = Color(
        a.red + (b.red - a.red) * f, a.green + (b.green - a.green) * f, a.blue + (b.blue - a.blue) * f, a.alpha + (b.alpha - a.alpha) * f,
    )
}

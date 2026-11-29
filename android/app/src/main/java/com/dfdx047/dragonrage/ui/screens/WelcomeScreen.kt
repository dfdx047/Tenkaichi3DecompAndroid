package com.dfdx047.dragonrage.ui.screens

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.GenericShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.VolumeOff
import androidx.compose.material.icons.automirrored.rounded.VolumeUp
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.Gamepad
import androidx.compose.material.icons.rounded.TouchApp
import androidx.compose.material3.Icon
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.BiasAlignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.audio.LauncherAudio
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.LauncherInputMode
import com.dfdx047.dragonrage.data.UiPrefs
import com.dfdx047.dragonrage.data.WelcomeAnimMode
import com.dfdx047.dragonrage.ui.components.DragonBall
import com.dfdx047.dragonrage.ui.components.GamepadHintBar
import com.dfdx047.dragonrage.ui.components.LauncherAction
import com.dfdx047.dragonrage.ui.components.LocalLauncherController
import com.dfdx047.dragonrage.ui.components.LocalLauncherUi
import com.dfdx047.dragonrage.ui.components.glyphsFor
import com.dfdx047.dragonrage.ui.theme.Dbz
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlin.math.roundToInt
import kotlin.random.Random

private data class WelcomeEntry(
    val game: Game,
    val number: String,
    val badgeEn: String,
    val badgePt: String,
    val badgeEs: String,
    val code: String,
    val artRes: Int,
    val accent: Color,
    val glow: Color,
    val stars: Int,
    val biasX: Float,
    val biasY: Float,
)

private val ENTRIES = listOf(
    WelcomeEntry(
        game = Game.BT3,
        number = "3",
        badgeEn = "ORIGINAL", badgePt = "ORIGINAL", badgeEs = "ORIGINAL",
        code = "SLUS-21678",
        artRes = R.drawable.welcome_art_bt3,
        accent = Color(0xFFFFB22E),
        glow = Color(0xFFFF6E1A),
        stars = 4,
        biasX = -0.05f,
        biasY = -0.35f,
    ),
    WelcomeEntry(
        game = Game.BT4,
        number = "4",
        badgeEn = "MODDED", badgePt = "MODIFICADO", badgeEs = "MODIFICADO",
        code = "BETA 14 REV2",
        artRes = R.drawable.welcome_art_bt4,
        accent = Color(0xFF4FD5FF),
        glow = Color(0xFF6B42E8),
        stars = 4,
        biasX = 0.0f,
        biasY = -0.28f,
    ),
    WelcomeEntry(
        game = Game.BT2,
        number = "2",
        badgeEn = "CLASSIC", badgePt = "CLÁSSICO", badgeEs = "CLÁSICO",
        code = "SLUS-21441",
        artRes = R.drawable.welcome_art_bt2,
        accent = Color(0xFF42E67B),
        glow = Color(0xFF0E8F4B),
        stars = 2,
        biasX = -0.45f,
        biasY = -0.10f,
    ),
)

private enum class ActiveVariant { V3_INTERACTIVE, V1_ANIME_CASCADE, V2_CARDS_TO_SLASH }

/**
 * Redesigned Game Selector (horizontal & vertical):
 * - 4-Star Dragon Ball 360° intro sweep on dark cosmic backdrop
 * - Default: V3 (lightweight interactive diagonal cut that widens the focused game)
 * - Rare surprise events (~18%): V1 (staggered anime slash cascade) & V2 (compact cards morphing into diagonal cuts)
 * - Launch transition with themed Dragon Ball pulse into the chosen game's launcher
 * - Full physical gamepad support (D-Pad / Stick / L1-R1 / Confirm / Start) + subtle SFX & ambient BGM
 */
@Composable
fun WelcomeScreen(last: Game, onPick: (Game) -> Unit) {
    val ctx = LocalContext.current
    val prefs = remember { UiPrefs.get(ctx) }
    val audio = remember { LauncherAudio.get(ctx) }
    val ctl = LocalLauncherController.current
    val ui = LocalLauncherUi.current
    val scope = rememberCoroutineScope()

    val lang = ctx.resources.configuration.locales[0].language
    fun lt(en: String, pt: String, es: String) = when (lang) { "pt" -> pt; "es" -> es; else -> en }

    // Choose V3 as default; V1 (~9%) and V2 (~9%) appear as rare surprise events
    val (variant, isRareEvent) = remember(ui.welcomeAnim) {
        when (ui.welcomeAnim) {
            WelcomeAnimMode.ALWAYS_V3 -> ActiveVariant.V3_INTERACTIVE to false
            WelcomeAnimMode.ALWAYS_V1 -> ActiveVariant.V1_ANIME_CASCADE to false
            WelcomeAnimMode.ALWAYS_V2 -> ActiveVariant.V2_CARDS_TO_SLASH to false
            WelcomeAnimMode.DEFAULT_WITH_RARE -> {
                val roll = Random.nextInt(100)
                when {
                    roll < 82 -> ActiveVariant.V3_INTERACTIVE to false
                    roll < 91 -> ActiveVariant.V1_ANIME_CASCADE to true
                    else -> ActiveVariant.V2_CARDS_TO_SLASH to true
                }
            }
        }
    }

    var focusedIdx by remember { mutableIntStateOf(ENTRIES.indexOfFirst { it.game == last }.coerceAtLeast(0)) }
    var launching by remember { mutableStateOf<WelcomeEntry?>(null) }
    var showRareBadge by remember { mutableStateOf(false) }

    // Animation timelines (lightweight single-pass Animatables — zero ongoing idle GPU drain!)
    val ballIntro = remember { Animatable(0f) }        // 0..1: Dragon Ball 360° spin & sweep
    val panelsReveal = remember { Animatable(0f) }     // 0..1: panels appear
    val morphToSlash = remember { Animatable(if (variant == ActiveVariant.V2_CARDS_TO_SLASH) 0f else 1f) }
    val launchProgress = remember { Animatable(0f) }   // 0..1: click transition

    fun triggerPick(entry: WelcomeEntry) {
        if (launching != null) return
        focusedIdx = ENTRIES.indexOf(entry).coerceAtLeast(0)
        launching = entry
        audio.playSfx(LauncherAudio.Sfx.LAUNCH)
        scope.launch {
            launchProgress.snapTo(0f)
            launchProgress.animateTo(1f, tween(390, easing = FastOutSlowInEasing))
            onPick(entry.game)
        }
    }

    // Play intro sequence once on entry
    LaunchedEffect(variant) {
        audio.playSfx(LauncherAudio.Sfx.DRAGONBALL)
        ballIntro.animateTo(1f, tween(860, easing = FastOutSlowInEasing))
        if (variant == ActiveVariant.V2_CARDS_TO_SLASH) {
            panelsReveal.animateTo(1f, tween(420, easing = FastOutSlowInEasing))
            delay(360)
            morphToSlash.animateTo(1f, tween(520, easing = FastOutSlowInEasing))
        } else {
            val dur = if (variant == ActiveVariant.V1_ANIME_CASCADE) 560 else 440
            panelsReveal.animateTo(1f, tween(dur, easing = FastOutSlowInEasing))
        }
        if (isRareEvent) {
            showRareBadge = true
            delay(2600)
            showRareBadge = false
        }
    }

    // Full gamepad control on WelcomeScreen (D-Pad / Stick / L1-R1 / Confirm / Start)
    LaunchedEffect(ctl) {
        ctl.actions.collect { act ->
            if (launching != null) return@collect
            // Skip intro if user presses gamepad early
            if (ballIntro.value < 0.9f || panelsReveal.value < 0.8f) {
                ballIntro.snapTo(1f)
                panelsReveal.snapTo(1f)
                morphToSlash.snapTo(1f)
            }
            when (act) {
                LauncherAction.WELCOME_PREV, LauncherAction.PREV_TAB -> {
                    focusedIdx = (focusedIdx + ENTRIES.size - 1) % ENTRIES.size
                    audio.playSfx(LauncherAudio.Sfx.MOVE)
                }
                LauncherAction.WELCOME_NEXT, LauncherAction.NEXT_TAB -> {
                    focusedIdx = (focusedIdx + 1) % ENTRIES.size
                    audio.playSfx(LauncherAudio.Sfx.MOVE)
                }
                LauncherAction.WELCOME_CONFIRM, LauncherAction.QUICK_PLAY -> {
                    triggerPick(ENTRIES[focusedIdx])
                }
                else -> Unit
            }
        }
    }

    val reveal = panelsReveal.value
    val slashT = morphToSlash.value
    val lp = launchProgress.value
    val uiFade = (1f - lp * 2.4f).coerceIn(0f, 1f)

    // Smoothly animate interactive weights for the 3 panels (V3 interactive expansion!)
    val w0 by animateFloatAsState(
        targetValue = if (focusedIdx == 0) 0.42f else 0.29f,
        animationSpec = spring(dampingRatio = 0.82f, stiffness = Spring.StiffnessMediumLow),
        label = "w0",
    )
    val w1 by animateFloatAsState(
        targetValue = if (focusedIdx == 1) 0.42f else 0.29f,
        animationSpec = spring(dampingRatio = 0.82f, stiffness = Spring.StiffnessMediumLow),
        label = "w1",
    )
    val w2 by animateFloatAsState(
        targetValue = if (focusedIdx == 2) 0.42f else 0.29f,
        animationSpec = spring(dampingRatio = 0.82f, stiffness = Spring.StiffnessMediumLow),
        label = "w2",
    )
    val weights = listOf(w0, w1, w2)
    val glyphs = glyphsFor(ctl.resolvedIconStyle(ui.iconStyle), ui.buttonLayout)

    BoxWithConstraints(
        Modifier
            .fillMaxSize()
            .background(Color(0xFF070912)),
    ) {
        val density = LocalDensity.current
        val widthPx = with(density) { maxWidth.toPx() }
        val heightPx = with(density) { maxHeight.toPx() }
        val landscape = maxWidth >= maxHeight

        // 1. Diagonal / Transversal Game Panels
        if (reveal > 0.01f) {
            val slantFrac = (if (landscape) 0.068f else 0.044f) * slashT
            val padPx = with(density) { (16.dp * (1f - slashT)).toPx() }
            val gapPx = with(density) { (12.dp * (1f - slashT)).toPx() }
            val split1 = weights[0]
            val split2 = weights[0] + weights[1]

            Box(
                Modifier
                    .fillMaxSize()
                    .graphicsLayer {
                        alpha = (reveal * (1f - lp * 0.55f)).coerceIn(0f, 1f)
                        val zoom = 1f + lp * 0.07f
                        scaleX = zoom
                        scaleY = zoom
                    }
                    .pointerInput(landscape, split1, split2, slantFrac, widthPx, heightPx) {
                        detectTapGestures { pos ->
                            if (launching != null || widthPx <= 1f || heightPx <= 1f) return@detectTapGestures
                            ctl.onTouchInput()
                            val hitIdx = if (landscape) {
                                val sl = widthPx * slantFrac
                                val cut1 = widthPx * split1 + sl * (0.5f - pos.y / heightPx)
                                val cut2 = widthPx * split2 + sl * (0.5f - pos.y / heightPx)
                                when {
                                    pos.x < cut1 -> 0
                                    pos.x < cut2 -> 1
                                    else -> 2
                                }
                            } else {
                                val sl = heightPx * slantFrac
                                val cut1 = heightPx * split1 + sl * (0.5f - pos.x / widthPx)
                                val cut2 = heightPx * split2 + sl * (0.5f - pos.x / widthPx)
                                when {
                                    pos.y < cut1 -> 0
                                    pos.y < cut2 -> 1
                                    else -> 2
                                }
                            }
                            triggerPick(ENTRIES[hitIdx])
                        }
                    },
            ) {

                ENTRIES.forEachIndexed { idx, entry ->
                    val isFocused = focusedIdx == idx
                    val isLast = entry.game == last

                    // Per-panel cascade offset for V1 anime entrance
                    val stagger = if (variant == ActiveVariant.V1_ANIME_CASCADE) {
                        ((reveal - idx * 0.16f) / 0.68f).coerceIn(0f, 1f)
                    } else {
                        reveal
                    }
                    val slideOffset = (1f - stagger) * (if (landscape) heightPx * 0.14f else widthPx * 0.14f)
                    val dirSign = if (idx % 2 == 0) 1f else -1f

                    // Build exact diagonal / transversal clip shape, smoothly morphing from compact cards (slashT=0) to full-bleed diagonal cuts (slashT=1)
                    fun lerpF(a: Float, b: Float, t: Float) = a + (b - a) * t
                    val panelShape = remember(idx, split1, split2, slantFrac, landscape, padPx, gapPx, slashT) {
                        GenericShape { size, _ ->
                            val w = size.width
                            val h = size.height
                            if (landscape) {
                                val cw = (w - padPx * 2f - gapPx * 2f) / 3f
                                val cL = padPx + idx * (cw + gapPx)
                                val cR = cL + cw
                                val cT = h * 0.21f
                                val cB = h * 0.85f

                                val sl = w * slantFrac
                                val sLT = when (idx) { 0 -> 0f; 1 -> w * split1 + sl * 0.5f; else -> w * split2 + sl * 0.5f }
                                val sLB = when (idx) { 0 -> 0f; 1 -> w * split1 - sl * 0.5f; else -> w * split2 - sl * 0.5f }
                                val sRT = when (idx) { 0 -> w * split1 + sl * 0.5f; 1 -> w * split2 + sl * 0.5f; else -> w }
                                val sRB = when (idx) { 0 -> w * split1 - sl * 0.5f; 1 -> w * split2 - sl * 0.5f; else -> w }

                                val yT = lerpF(cT, 0f, slashT)
                                val yB = lerpF(cB, h, slashT)
                                moveTo(lerpF(cL, sLT, slashT), yT)
                                lineTo(lerpF(cR, sRT, slashT), yT)
                                lineTo(lerpF(cR, sRB, slashT), yB)
                                lineTo(lerpF(cL, sLB, slashT), yB)
                                close()
                            } else {
                                val cL = padPx
                                val cR = w - padPx
                                val ch = (h * 0.72f - gapPx * 2f) / 3f
                                val cT = h * 0.16f + idx * (ch + gapPx)
                                val cB = cT + ch

                                val sl = h * slantFrac
                                val sTL = when (idx) { 0 -> 0f; 1 -> h * split1 + sl * 0.5f; else -> h * split2 + sl * 0.5f }
                                val sTR = when (idx) { 0 -> 0f; 1 -> h * split1 - sl * 0.5f; else -> h * split2 - sl * 0.5f }
                                val sBL = when (idx) { 0 -> h * split1 + sl * 0.5f; 1 -> h * split2 + sl * 0.5f; else -> h }
                                val sBR = when (idx) { 0 -> h * split1 - sl * 0.5f; 1 -> h * split2 - sl * 0.5f; else -> h }

                                val xL = lerpF(cL, 0f, slashT)
                                val xR = lerpF(cR, w, slashT)
                                moveTo(xL, lerpF(cT, sTL, slashT))
                                lineTo(xR, lerpF(cT, sTR, slashT))
                                lineTo(xR, lerpF(cB, sBR, slashT))
                                lineTo(xL, lerpF(cB, sBL, slashT))
                                close()
                            }
                        }
                    }

                    Box(
                        Modifier
                            .fillMaxSize()
                            .graphicsLayer {
                                alpha = stagger
                                if (landscape) translationY = slideOffset * dirSign
                                else translationX = slideOffset * dirSign
                            }
                            .clip(panelShape),
                    ) {
                        // Artwork sized to slice bounds + custom character focal point (keeps faces & eyes dead-center without over-zooming)
                        val artScale by animateFloatAsState(
                            targetValue = if (isFocused) 1.07f else 1.01f,
                            animationSpec = tween(360, easing = FastOutSlowInEasing),
                            label = "artScale$idx",
                        )
                        val dimAlpha by animateFloatAsState(
                            targetValue = if (isFocused) 0.10f else 0.38f,
                            animationSpec = tween(260),
                            label = "dim$idx",
                        )

                        val sliceCenterX = when (idx) { 0 -> split1 * 0.5f; 1 -> split1 + weights[1] * 0.5f; else -> split2 + weights[2] * 0.5f }
                        val sliceCenterY = when (idx) { 0 -> split1 * 0.5f; 1 -> split1 + weights[1] * 0.5f; else -> split2 + weights[2] * 0.5f }

                        val artBoxMod = if (landscape) {
                            val boxFrac = (weights[idx] + slantFrac + 0.08f).coerceAtMost(0.65f)
                            val boxLeft = (sliceCenterX - boxFrac * 0.5f).coerceIn(0f, 1f - boxFrac)
                            Modifier
                                .fillMaxHeight()
                                .fillMaxWidth(boxFrac)
                                .offset { IntOffset((widthPx * boxLeft).roundToInt(), 0) }
                        } else {
                            val boxFrac = (weights[idx] + slantFrac + 0.08f).coerceAtMost(0.65f)
                            val boxTop = (sliceCenterY - boxFrac * 0.5f).coerceIn(0f, 1f - boxFrac)
                            Modifier
                                .fillMaxWidth()
                                .fillMaxHeight(boxFrac)
                                .offset { IntOffset(0, (heightPx * boxTop).roundToInt()) }
                        }

                        Image(
                            painter = painterResource(entry.artRes),
                            contentDescription = "Budokai Tenkaichi ${entry.number}",
                            contentScale = ContentScale.Crop,
                            alignment = BiasAlignment(entry.biasX, entry.biasY),
                            modifier = artBoxMod.graphicsLayer {
                                scaleX = artScale
                                scaleY = artScale
                            },
                        )

                        // Subtle dark tint + game-colored bottom scrim for crisp typography
                        Box(Modifier.fillMaxSize().background(Color.Black.copy(alpha = dimAlpha)))
                        Box(
                            Modifier
                                .fillMaxSize()
                                .background(
                                    Brush.verticalGradient(
                                        0.0f to Color.Black.copy(alpha = 0.25f),
                                        0.48f to Color.Transparent,
                                        0.78f to Color(0xFF070A14).copy(alpha = 0.72f),
                                        1.0f to Color(0xFF070A14).copy(alpha = 0.94f),
                                    ),
                                ),
                        )
                        // Subtle colored ki rim glow when focused
                        if (isFocused) {
                            Box(
                                Modifier
                                    .fillMaxSize()
                                    .background(
                                        Brush.radialGradient(
                                            0.0f to entry.glow.copy(alpha = 0.22f),
                                            1.0f to Color.Transparent,
                                            center = Offset(
                                                if (landscape) widthPx * sliceCenterX else widthPx * 0.5f,
                                                if (landscape) heightPx * 0.78f else heightPx * sliceCenterY,
                                            ),
                                            radius = maxOf(widthPx, heightPx) * 0.42f,
                                        ),
                                    ),
                            )
                        }

                        // Text label block anchored cleanly inside each slice (both during V2 card phase and full diagonal slash)
                        val labelModifier = if (landscape) {
                            val leftStart = when (idx) { 0 -> 0f; 1 -> split1; else -> split2 }
                            val sliceW = weights[idx]
                            val bottomPad = 68.dp + (52.dp * (1f - slashT))
                            Modifier
                                .align(Alignment.BottomStart)
                                .fillMaxWidth(sliceW)
                                .offset { IntOffset((widthPx * leftStart).roundToInt(), 0) }
                                .padding(start = 18.dp, end = 18.dp, bottom = bottomPad)
                        } else {
                            val topStart = when (idx) { 0 -> 0f; 1 -> split1; else -> split2 }
                            val sliceH = weights[idx]
                            val extraBot = if (idx == 2) 44.dp else 20.dp
                            Modifier
                                .align(Alignment.TopStart)
                                .fillMaxWidth()
                                .fillMaxHeight(sliceH)
                                .offset { IntOffset(0, (heightPx * topStart).roundToInt()) }
                                .padding(start = 24.dp, end = 24.dp, top = 20.dp, bottom = extraBot)
                        }

                        Box(labelModifier.alpha(uiFade)) {
                            Column(
                                modifier = Modifier.align(if (landscape) Alignment.BottomStart else Alignment.BottomStart),
                                verticalArrangement = Arrangement.spacedBy(4.dp),
                            ) {
                                Row(
                                    verticalAlignment = Alignment.CenterVertically,
                                    horizontalArrangement = Arrangement.spacedBy(6.dp),
                                ) {
                                    Box(
                                        Modifier
                                            .clip(RoundedCornerShape(6.dp))
                                            .background(entry.accent.copy(alpha = if (isFocused) 0.95f else 0.75f))
                                            .padding(horizontal = 7.dp, vertical = 2.dp),
                                    ) {
                                        Text(
                                            lt(entry.badgeEn, entry.badgePt, entry.badgeEs),
                                            color = Color(0xFF0A0D16),
                                            fontSize = 10.sp,
                                            fontWeight = FontWeight.Black,
                                            letterSpacing = 0.6.sp,
                                        )
                                    }
                                    if (isLast) {
                                        Box(
                                            Modifier
                                                .clip(RoundedCornerShape(6.dp))
                                                .background(Color.White.copy(alpha = 0.16f))
                                                .padding(horizontal = 6.dp, vertical = 2.dp),
                                        ) {
                                            Text(
                                                lt("Last played", "Último", "Último"),
                                                color = Color.White.copy(alpha = 0.92f),
                                                fontSize = 10.sp,
                                                fontWeight = FontWeight.SemiBold,
                                            )
                                        }
                                    }
                                }
                                Row(
                                    verticalAlignment = Alignment.Bottom,
                                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                                ) {
                                    Column(Modifier.weight(1f, fill = false)) {
                                        Text(
                                            "BUDOKAI",
                                            color = Color.White.copy(alpha = 0.86f),
                                            fontSize = if (landscape) 12.sp else 13.sp,
                                            fontWeight = FontWeight.Bold,
                                            fontStyle = FontStyle.Italic,
                                            letterSpacing = 1.sp,
                                            maxLines = 1,
                                            overflow = TextOverflow.Ellipsis,
                                        )
                                        Text(
                                            "TENKAICHI",
                                            color = Color.White,
                                            fontSize = if (landscape) 17.sp else 20.sp,
                                            fontWeight = FontWeight.Black,
                                            fontStyle = FontStyle.Italic,
                                            letterSpacing = 0.5.sp,
                                            maxLines = 1,
                                            overflow = TextOverflow.Ellipsis,
                                        )
                                    }
                                    Text(
                                        entry.number,
                                        color = entry.accent,
                                        fontSize = if (landscape) 40.sp else 44.sp,
                                        fontWeight = FontWeight.Black,
                                        fontStyle = FontStyle.Italic,
                                        lineHeight = 40.sp,
                                    )
                                }
                                if (isFocused) {
                                    Spacer(Modifier.height(2.dp))
                                    Row(
                                        Modifier
                                            .clip(RoundedCornerShape(50))
                                            .background(entry.accent)
                                            .padding(horizontal = 12.dp, vertical = 5.dp),
                                        verticalAlignment = Alignment.CenterVertically,
                                        horizontalArrangement = Arrangement.spacedBy(4.dp),
                                    ) {
                                        Text(
                                            lt("SELECT GAME >", "SELECIONAR >", "ELEGIR >"),
                                            color = Color(0xFF0A0D16),
                                            fontSize = 11.sp,
                                            fontWeight = FontWeight.Black,
                                            letterSpacing = 0.5.sp,
                                        )
                                    }
                                }
                            }
                        }
                    }
                }

                // Sleek glowing diagonal divider slashes drawn over the cuts
                if (slashT >= 0.05f) {
                    Canvas(Modifier.fillMaxSize().alpha(slashT * uiFade)) {
                        val w = size.width
                        val h = size.height
                        val sl = (if (landscape) w else h) * slantFrac
                        val cuts = listOf(split1, split2)
                        cuts.forEachIndexed { ci, sp ->
                            val lineColor = if (focusedIdx == ci || focusedIdx == ci + 1) {
                                ENTRIES[focusedIdx].accent
                            } else {
                                Color.White.copy(alpha = 0.55f)
                            }
                            val p1 = if (landscape) Offset(w * sp + sl * 0.5f, 0f) else Offset(0f, h * sp + sl * 0.5f)
                            val p2 = if (landscape) Offset(w * sp - sl * 0.5f, h) else Offset(w, h * sp - sl * 0.5f)
                            drawLine(lineColor.copy(alpha = 0.28f), p1, p2, strokeWidth = 8.dp.toPx())
                            drawLine(Color.White.copy(alpha = 0.85f), p1, p2, strokeWidth = 2.dp.toPx())
                        }
                    }
                }
            }
        }

        // 2. Minimalist Top Floating Header (Logo + Quick Audio & Input Mode pills)
        Row(
            Modifier
                .fillMaxWidth()
                .windowInsetsPadding(WindowInsets.safeDrawing)
                .padding(horizontal = 16.dp, vertical = 10.dp)
                .alpha(reveal * uiFade),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Row(
                Modifier
                    .clip(RoundedCornerShape(50))
                    .background(Color(0xFF0A0D18).copy(alpha = 0.72f))
                    .border(1.dp, Color.White.copy(alpha = 0.14f), RoundedCornerShape(50))
                    .padding(horizontal = 12.dp, vertical = 6.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                DragonBall(stars = 4, size = 26.dp)
                Column {
                    Text(
                        "DRAGON RAGE",
                        color = Dbz.SaiyanGold,
                        fontSize = 13.sp,
                        fontWeight = FontWeight.Black,
                        fontStyle = FontStyle.Italic,
                        letterSpacing = 0.8.sp,
                    )
                    Text(
                        stringResource(R.string.welcome_pick),
                        color = Color(0xFFC8C7DA),
                        fontSize = 10.sp,
                    )
                }
            }

            Spacer(Modifier.weight(1f))

            // Rare event subtle badge
            AnimatedVisibility(visible = showRareBadge, enter = fadeIn(), exit = fadeOut()) {
                Row(
                    Modifier
                        .padding(end = 8.dp)
                        .clip(RoundedCornerShape(50))
                        .background(Dbz.SaiyanGold.copy(alpha = 0.22f))
                        .border(1.dp, Dbz.SaiyanGold.copy(alpha = 0.6f), RoundedCornerShape(50))
                        .padding(horizontal = 9.dp, vertical = 4.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(4.dp),
                ) {
                    Icon(Icons.Rounded.AutoAwesome, null, Modifier.size(13.dp), tint = Dbz.SaiyanGold)
                    Text(lt("Rare intro", "Abertura rara", "Intro rara"), color = Dbz.SaiyanGold, fontSize = 10.sp, fontWeight = FontWeight.Bold)
                }
            }

            // Quick subtle Input Mode pill (Auto / Touch / Gamepad)
            Row(
                Modifier
                    .clip(CircleShape)
                    .background(Color(0xFF0A0D18).copy(alpha = 0.72f))
                    .border(1.dp, Color.White.copy(alpha = 0.14f), CircleShape)
                    .clickable {
                        audio.playSfx(LauncherAudio.Sfx.TOGGLE)
                        val next = when (ui.inputMode) {
                            LauncherInputMode.AUTO -> LauncherInputMode.GAMEPAD_ONLY
                            LauncherInputMode.GAMEPAD_ONLY -> LauncherInputMode.TOUCH_ONLY
                            LauncherInputMode.TOUCH_ONLY -> LauncherInputMode.AUTO
                        }
                        prefs.setInputMode(next)
                    }
                    .padding(horizontal = 10.dp, vertical = 7.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(4.dp),
            ) {
                Icon(
                    if (ui.inputMode == LauncherInputMode.TOUCH_ONLY) Icons.Rounded.TouchApp else Icons.Rounded.Gamepad,
                    contentDescription = null,
                    tint = if (ui.inputMode == LauncherInputMode.GAMEPAD_ONLY) Dbz.SaiyanGold else Color.White.copy(alpha = 0.85f),
                    modifier = Modifier.size(16.dp),
                )
                Text(
                    when (ui.inputMode) {
                        LauncherInputMode.AUTO -> "Auto"
                        LauncherInputMode.TOUCH_ONLY -> lt("Touch", "Toque", "Táctil")
                        LauncherInputMode.GAMEPAD_ONLY -> lt("Pad", "Controle", "Control")
                    },
                    color = Color.White.copy(alpha = 0.9f),
                    fontSize = 10.sp,
                    fontWeight = FontWeight.SemiBold,
                )
            }

            Spacer(Modifier.width(8.dp))

            // Quick subtle Music mute/unmute icon
            Box(
                Modifier
                    .size(34.dp)
                    .clip(CircleShape)
                    .background(Color(0xFF0A0D18).copy(alpha = 0.72f))
                    .border(1.dp, Color.White.copy(alpha = 0.14f), CircleShape)
                    .clickable {
                        val next = !ui.musicEnabled
                        prefs.setMusicEnabled(next)
                        if (next) audio.playSfx(LauncherAudio.Sfx.TOGGLE)
                    },
                contentAlignment = Alignment.Center,
            ) {
                Icon(
                    if (ui.musicEnabled) Icons.AutoMirrored.Rounded.VolumeUp else Icons.AutoMirrored.Rounded.VolumeOff,
                    contentDescription = null,
                    tint = if (ui.musicEnabled) Dbz.SaiyanGold else Color.White.copy(alpha = 0.55f),
                    modifier = Modifier.size(18.dp),
                )
            }
        }

        // 3. Bottom Minimalist Controller Hint Capsule (only shown in Controller / Auto+Gamepad mode)
        GamepadHintBar(
            hints = listOf(
                (if (landscape) "◀ ▶" else "▲ ▼") to lt("Choose", "Escolher", "Elegir"),
                glyphs.confirm to lt("Enter", "Entrar", "Entrar"),
                "${glyphs.l1}/${glyphs.r1}" to lt("Switch", "Alternar", "Cambiar"),
            ),
            modifier = Modifier
                .align(Alignment.BottomCenter)
                .windowInsetsPadding(WindowInsets.safeDrawing)
                .padding(horizontal = 12.dp, vertical = 4.dp)
                .alpha(reveal * uiFade),
        )

        // 4. Phase 1 Overlay: 4-Star Dragon Ball 360° Intro Spin & Sweep
        val bt = ballIntro.value
        if (bt < 0.99f) {
            val coverAlpha = if (bt < 0.62f) 1f else (1f - (bt - 0.62f) / 0.38f).coerceIn(0f, 1f)
            val spinDeg = bt * 390f
            val ballScale = when {
                bt < 0.30f -> 0.45f + (bt / 0.30f) * 0.72f
                bt < 0.65f -> 1.17f
                else -> 1.17f + ((bt - 0.65f) / 0.35f) * 1.4f
            }
            val sweepX = if (bt < 0.65f) 0f else ((bt - 0.65f) / 0.35f) * widthPx * 0.85f
            val ballAlpha = if (bt < 0.78f) 1f else (1f - (bt - 0.78f) / 0.22f).coerceIn(0f, 1f)

            Box(
                Modifier
                    .fillMaxSize()
                    .background(Color(0xFF070912).copy(alpha = coverAlpha))
                    .clickable(
                        interactionSource = remember { MutableInteractionSource() },
                        indication = null,
                    ) {
                        scope.launch {
                            ballIntro.snapTo(1f)
                            panelsReveal.snapTo(1f)
                            morphToSlash.snapTo(1f)
                        }
                    },
                contentAlignment = Alignment.Center,
            ) {
                Box(
                    Modifier.graphicsLayer {
                        rotationZ = spinDeg
                        scaleX = ballScale
                        scaleY = ballScale
                        translationX = sweepX
                        alpha = ballAlpha
                    },
                ) {
                    DragonBall(stars = 4, size = 152.dp)
                }
            }
        }

        // 5. Phase 3 Overlay: Transition Animation into Chosen Game's Launcher
        val target = launching
        if (target != null && lp > 0.01f) {
            val bgAlpha = (lp * 1.35f).coerceIn(0f, 0.96f)
            val ballScale = 0.45f + lp * 1.15f
            val ballSpin = lp * 320f
            Box(
                Modifier
                    .fillMaxSize()
                    .background(
                        Brush.radialGradient(
                            0f to target.glow.copy(alpha = bgAlpha * 0.55f),
                            0.55f to Color(0xFF070912).copy(alpha = bgAlpha),
                            1f to Color(0xFF070912).copy(alpha = bgAlpha),
                        ),
                    ),
                contentAlignment = Alignment.Center,
            ) {
                Box(
                    Modifier.graphicsLayer {
                        scaleX = ballScale
                        scaleY = ballScale
                        rotationZ = ballSpin
                        alpha = (1f - (lp - 0.72f).coerceAtLeast(0f) / 0.28f).coerceIn(0f, 1f)
                    },
                ) {
                    DragonBall(stars = target.stars, size = 128.dp)
                }
            }
        }
    }
}

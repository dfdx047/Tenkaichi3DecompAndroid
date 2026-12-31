// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.ui.screens

import androidx.activity.compose.BackHandler
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.ArrowBack
import androidx.compose.material.icons.automirrored.rounded.ArrowForward
import androidx.compose.material.icons.rounded.ArrowDownward
import androidx.compose.material.icons.rounded.ArrowUpward
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.theme.Dbz

const val STUDIO_GUIDE_TOTAL_STEPS = 7

private enum class SpotlightHint {
    NONE,
    TOP_RIGHT_HOME_PILL,
    TOP_TARGET_SWITCHER,
    CENTER_3D_STAGE,
    CREATION_DOCK,
    MOD_IMPORTER_FORMATS,
    TOP_RIGHT_TEST_BTN,
}

private data class GuideStepMeta(
    val titleRes: Int,
    val bodyRes: Int,
    val targetPage: Int,
    val spotlight: SpotlightHint,
)

private val GUIDE_STEPS = listOf(
    GuideStepMeta(R.string.guide_s1_title, R.string.guide_s1_body, targetPage = 0, SpotlightHint.NONE),
    GuideStepMeta(R.string.guide_s2_title, R.string.guide_s2_body, targetPage = 0, SpotlightHint.TOP_RIGHT_HOME_PILL),
    GuideStepMeta(R.string.guide_s3_title, R.string.guide_s3_body, targetPage = 1, SpotlightHint.TOP_TARGET_SWITCHER),
    GuideStepMeta(R.string.guide_s4_title, R.string.guide_s4_body, targetPage = 1, SpotlightHint.CENTER_3D_STAGE),
    GuideStepMeta(R.string.guide_s5_title, R.string.guide_s5_body, targetPage = 1, SpotlightHint.CREATION_DOCK),
    GuideStepMeta(R.string.guide_s6_title, R.string.guide_s6_body, targetPage = 1, SpotlightHint.MOD_IMPORTER_FORMATS),
    GuideStepMeta(R.string.guide_s7_title, R.string.guide_s7_body, targetPage = 1, SpotlightHint.TOP_RIGHT_TEST_BTN),
)

private val IMPORT_FORMAT_CHIPS = listOf(
    ".iso", ".chd", ".afs", ".pak", ".zip", ".7z", ".rar", ".drmod", ".png/.jpg", ".wav/.ogg",
)

/**
 * Interactive 7-step "Esfera Guia" onboarding overlay for DragonRage Studio.
 *
 * - Reuses [MiniDragonBallMascot] from [OnboardingWizardDialog].
 * - Guides the user from the 4-Game Home screen directly into DragonRage Studio (auto-scrolling
 *   the Hub HorizontalPager between Page 0 and Page 1 as steps progress).
 * - Responsive for both 16:9 widescreen (Retroid Pocket 5 1920x1080) and 1:1 square
 *   (Anbernic RG Cube 720x720) with zero text clipping or ellipsis truncation in PT-BR, EN, and ES.
 * - Full touch and physical gamepad support (A Next, X/Left Back, B/Start Skip).
 */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun StudioGuideOverlay(
    step: Int,
    onStepChange: (Int) -> Unit,
    onEnsureHubPage: (Int) -> Unit,
    onDismiss: () -> Unit,
) {
    val safeStep = step.coerceIn(0, GUIDE_STEPS.lastIndex)
    val meta = GUIDE_STEPS[safeStep]
    val isLast = safeStep == GUIDE_STEPS.lastIndex
    val cfg = LocalConfiguration.current
    val wide = cfg.screenWidthDp >= 700
    val compact = cfg.screenHeightDp < 480 || cfg.screenWidthDp < 520

    // Keep the Hub HorizontalPager synchronized with the active guide step
    LaunchedEffect(meta.targetPage) {
        onEnsureHubPage(meta.targetPage)
    }

    BackHandler {
        onDismiss()
    }

    val pulseInf = rememberInfiniteTransition(label = "guide_spotlight")
    val nudge by pulseInf.animateFloat(
        initialValue = -5f,
        targetValue = 5f,
        animationSpec = infiniteRepeatable(tween(750, easing = FastOutSlowInEasing), RepeatMode.Reverse),
        label = "nudge",
    )

    // Semi-transparent scrim so the real Home screen / 3D Studio Stage shines through behind the guide
    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(Color(0x99050812))
            .safeDrawingPadding()
            .padding(horizontal = if (wide) 18.dp else 10.dp, vertical = if (wide) 14.dp else 8.dp),
    ) {
        // Directional animated spotlight beacons pointing to the live UI controls on screen
        if (wide) {
            when (meta.spotlight) {
                SpotlightHint.TOP_RIGHT_HOME_PILL -> {
                    SpotlightBeacon(
                        icon = Icons.Rounded.ArrowUpward,
                        label = stringResource(R.string.welcome_hub_games_studio),
                        accent = Dbz.SaiyanGold,
                        modifier = Modifier
                            .align(Alignment.TopEnd)
                            .padding(top = 46.dp, end = 12.dp)
                            .offset(y = nudge.dp),
                    )
                }
                SpotlightHint.TOP_TARGET_SWITCHER -> {
                    SpotlightBeacon(
                        icon = Icons.Rounded.ArrowUpward,
                        label = "BT3 · BT4 · BTBR",
                        accent = Dbz.SaiyanGold,
                        modifier = Modifier
                            .align(Alignment.TopStart)
                            .padding(top = 58.dp, start = 104.dp)
                            .offset(y = nudge.dp),
                    )
                }
                SpotlightHint.CENTER_3D_STAGE -> {
                    SpotlightBeacon(
                        icon = Icons.AutoMirrored.Rounded.ArrowBack,
                        label = "360° 3D",
                        accent = Dbz.KiBlue,
                        modifier = Modifier
                            .align(Alignment.CenterStart)
                            .padding(start = 24.dp)
                            .offset(x = nudge.dp),
                    )
                }
                SpotlightHint.CREATION_DOCK, SpotlightHint.MOD_IMPORTER_FORMATS -> {
                    SpotlightBeacon(
                        icon = Icons.AutoMirrored.Rounded.ArrowForward,
                        label = stringResource(R.string.studio_mode_character),
                        accent = Dbz.SaiyanGold,
                        modifier = Modifier
                            .align(Alignment.CenterEnd)
                            .padding(end = 18.dp)
                            .offset(x = nudge.dp),
                    )
                }
                SpotlightHint.TOP_RIGHT_TEST_BTN -> {
                    SpotlightBeacon(
                        icon = Icons.Rounded.ArrowUpward,
                        label = stringResource(R.string.studio_test_in_game),
                        accent = Dbz.ShenronGreen,
                        modifier = Modifier
                            .align(Alignment.TopEnd)
                            .padding(top = 58.dp, end = 14.dp)
                            .offset(y = nudge.dp),
                    )
                }
                SpotlightHint.NONE -> Unit
            }
        } else {
            // Compact 1:1 (RG Cube 720x720): subtle top beacon only when pointing at top bar elements
            when (meta.spotlight) {
                SpotlightHint.TOP_RIGHT_HOME_PILL -> {
                    SpotlightBeacon(
                        icon = Icons.Rounded.ArrowUpward,
                        label = stringResource(R.string.welcome_hub_studio_short),
                        accent = Dbz.SaiyanGold,
                        modifier = Modifier
                            .align(Alignment.TopEnd)
                            .padding(top = 36.dp, end = 8.dp)
                            .offset(y = nudge.dp),
                    )
                }
                SpotlightHint.TOP_TARGET_SWITCHER -> {
                    SpotlightBeacon(
                        icon = Icons.Rounded.ArrowUpward,
                        label = "BT3 · BT4 · BTBR",
                        accent = Dbz.SaiyanGold,
                        modifier = Modifier
                            .align(Alignment.TopStart)
                            .padding(top = 80.dp, start = 8.dp)
                            .offset(y = nudge.dp),
                    )
                }
                SpotlightHint.TOP_RIGHT_TEST_BTN -> {
                    SpotlightBeacon(
                        icon = Icons.Rounded.ArrowUpward,
                        label = stringResource(R.string.studio_test_short),
                        accent = Dbz.ShenronGreen,
                        modifier = Modifier
                            .align(Alignment.TopEnd)
                            .padding(top = 44.dp, end = 8.dp)
                            .offset(y = nudge.dp),
                    )
                }
                else -> Unit
            }
        }

        // Dynamic anchor so the guide bubble stays clear of the real UI element being highlighted
        val cardAlignment = if (wide) {
            when (meta.spotlight) {
                SpotlightHint.NONE -> Alignment.Center
                SpotlightHint.TOP_RIGHT_HOME_PILL -> Alignment.BottomStart
                SpotlightHint.TOP_TARGET_SWITCHER -> Alignment.BottomCenter
                SpotlightHint.CENTER_3D_STAGE -> Alignment.BottomEnd
                SpotlightHint.CREATION_DOCK, SpotlightHint.MOD_IMPORTER_FORMATS -> Alignment.BottomStart
                SpotlightHint.TOP_RIGHT_TEST_BTN -> Alignment.BottomCenter
            }
        } else {
            Alignment.BottomCenter
        }

        Surface(
            color = Color(0xF5101528),
            shape = RoundedCornerShape(if (compact) 18.dp else 22.dp),
            border = BorderStroke(
                1.5.dp,
                Brush.linearGradient(listOf(Dbz.SaiyanGold, Dbz.KiBlue.copy(alpha = 0.85f))),
            ),
            shadowElevation = 18.dp,
            modifier = Modifier
                .align(cardAlignment)
                .then(
                    if (wide) {
                        Modifier.widthIn(min = 380.dp, max = 520.dp)
                    } else {
                        Modifier.fillMaxWidth()
                    },
                ),
        ) {
            Column(
                modifier = Modifier
                    .padding(horizontal = if (compact) 12.dp else 16.dp, vertical = if (compact) 10.dp else 14.dp),
                verticalArrangement = Arrangement.spacedBy(if (compact) 7.dp else 10.dp),
            ) {
                // Header: step badge + progress dots + Skip button
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                ) {
                    Icon(
                        Icons.Rounded.AutoAwesome,
                        contentDescription = null,
                        tint = Dbz.SaiyanGold,
                        modifier = Modifier.size(16.dp),
                    )
                    Text(
                        text = stringResource(R.string.guide_step_counter, safeStep + 1, STUDIO_GUIDE_TOTAL_STEPS),
                        style = MaterialTheme.typography.labelMedium,
                        fontWeight = FontWeight.Black,
                        color = Dbz.SaiyanGold,
                        maxLines = 1,
                    )
                    Spacer(Modifier.weight(1f))
                    // Step indicator dots
                    Row(horizontalArrangement = Arrangement.spacedBy(4.dp), verticalAlignment = Alignment.CenterVertically) {
                        for (i in 0 until STUDIO_GUIDE_TOTAL_STEPS) {
                            Box(
                                Modifier
                                    .size(if (i == safeStep) 8.dp else 5.dp)
                                    .clip(CircleShape)
                                    .background(
                                        when {
                                            i == safeStep -> Dbz.SaiyanGold
                                            i < safeStep -> Dbz.KiBlue
                                            else -> Color.White.copy(alpha = 0.25f)
                                        },
                                    ),
                            )
                        }
                    }
                    TextButton(
                        onClick = onDismiss,
                        contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                        modifier = Modifier.defaultMinSize(minHeight = 28.dp).gamepadFocusRing(RoundedCornerShape(8.dp)),
                    ) {
                        Icon(Icons.Rounded.Close, null, tint = Color(0xFFB5BCD4), modifier = Modifier.size(14.dp))
                        Spacer(Modifier.width(2.dp))
                        Text(
                            stringResource(R.string.guide_btn_skip),
                            style = MaterialTheme.typography.labelMedium,
                            color = Color(0xFFB5BCD4),
                            maxLines = 1,
                        )
                    }
                }

                // Mascot + Animated Speech Bubble (scrollable vertically if needed — NEVER truncates with "...")
                AnimatedContent(
                    targetState = safeStep,
                    transitionSpec = { fadeIn(tween(180)) togetherWith fadeOut(tween(120)) },
                    label = "guide_step_content",
                    modifier = Modifier.weight(1f, fill = false),
                ) { currentStep ->
                    val stepMeta = GUIDE_STEPS[currentStep]
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        verticalAlignment = Alignment.Top,
                        horizontalArrangement = Arrangement.spacedBy(if (compact) 8.dp else 12.dp),
                    ) {
                        MiniDragonBallMascot(
                            size = if (compact) 54.dp else 72.dp,
                            excited = currentStep == 0 || currentStep == GUIDE_STEPS.lastIndex,
                        )
                        Column(
                            modifier = Modifier
                                .weight(1f)
                                .clip(RoundedCornerShape(14.dp))
                                .background(Color(0xFF1A213C))
                                .border(1.dp, Dbz.KiBlue.copy(alpha = 0.35f), RoundedCornerShape(14.dp))
                                .verticalScroll(rememberScrollState())
                                .padding(horizontal = if (compact) 10.dp else 12.dp, vertical = if (compact) 8.dp else 10.dp),
                            verticalArrangement = Arrangement.spacedBy(if (compact) 4.dp else 6.dp),
                        ) {
                            Text(
                                text = stringResource(stepMeta.titleRes),
                                style = if (compact) MaterialTheme.typography.titleSmall else MaterialTheme.typography.titleMedium,
                                fontWeight = FontWeight.Black,
                                color = Color.White,
                                lineHeight = if (compact) 18.sp else 21.sp,
                            )
                            Text(
                                text = stringResource(stepMeta.bodyRes),
                                style = if (compact) MaterialTheme.typography.bodySmall else MaterialTheme.typography.bodyMedium,
                                color = Color(0xFFDDE3F6),
                                lineHeight = if (compact) 16.sp else 19.sp,
                            )
                            if (stepMeta.spotlight == SpotlightHint.MOD_IMPORTER_FORMATS) {
                                Spacer(Modifier.height(2.dp))
                                FlowRow(
                                    horizontalArrangement = Arrangement.spacedBy(4.dp),
                                    verticalArrangement = Arrangement.spacedBy(4.dp),
                                ) {
                                    IMPORT_FORMAT_CHIPS.forEach { ext ->
                                        Surface(
                                            color = Dbz.SaiyanGold.copy(alpha = 0.16f),
                                            shape = RoundedCornerShape(6.dp),
                                            border = BorderStroke(0.8.dp, Dbz.SaiyanGold.copy(alpha = 0.55f)),
                                        ) {
                                            Text(
                                                text = ext,
                                                style = MaterialTheme.typography.labelSmall,
                                                fontWeight = FontWeight.Bold,
                                                color = Dbz.SaiyanGold,
                                                modifier = Modifier.padding(horizontal = 6.dp, vertical = 2.dp),
                                            )
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Footer: Gamepad hint + Back & Next/Finish buttons
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                ) {
                    if (safeStep > 0) {
                        OutlinedButton(
                            onClick = { onStepChange(safeStep - 1) },
                            contentPadding = PaddingValues(horizontal = if (compact) 10.dp else 14.dp, vertical = 6.dp),
                            border = BorderStroke(1.dp, Color.White.copy(alpha = 0.3f)),
                            shape = RoundedCornerShape(10.dp),
                            modifier = Modifier.defaultMinSize(minHeight = 34.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                        ) {
                            Icon(Icons.AutoMirrored.Rounded.ArrowBack, null, Modifier.size(15.dp), tint = Color.White)
                            Spacer(Modifier.width(4.dp))
                            Text(
                                stringResource(R.string.guide_btn_back),
                                color = Color.White,
                                fontWeight = FontWeight.Bold,
                                style = MaterialTheme.typography.labelMedium,
                                maxLines = 1,
                                softWrap = false,
                            )
                        }
                    }

                    Text(
                        text = stringResource(R.string.guide_pad_hint),
                        style = MaterialTheme.typography.labelSmall,
                        color = Color(0xFF9EA8C7),
                        modifier = Modifier.weight(1f),
                    )

                    Button(
                        onClick = {
                            if (isLast) onDismiss() else onStepChange(safeStep + 1)
                        },
                        colors = ButtonDefaults.buttonColors(
                            containerColor = if (isLast) Dbz.ShenronGreen else Dbz.SaiyanGold,
                            contentColor = Color.Black,
                        ),
                        contentPadding = PaddingValues(horizontal = if (compact) 12.dp else 16.dp, vertical = 6.dp),
                        shape = RoundedCornerShape(10.dp),
                        modifier = Modifier.defaultMinSize(minHeight = 34.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                    ) {
                        Text(
                            text = stringResource(if (isLast) R.string.guide_btn_finish else R.string.guide_btn_next),
                            fontWeight = FontWeight.Black,
                            style = MaterialTheme.typography.labelMedium,
                            maxLines = 1,
                            softWrap = false,
                        )
                        Spacer(Modifier.width(4.dp))
                        Icon(
                            imageVector = if (isLast) Icons.Rounded.CheckCircle else Icons.AutoMirrored.Rounded.ArrowForward,
                            contentDescription = null,
                            modifier = Modifier.size(16.dp),
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun SpotlightBeacon(
    icon: ImageVector,
    label: String,
    accent: Color,
    modifier: Modifier = Modifier,
) {
    Surface(
        color = Color(0xEE101528),
        shape = RoundedCornerShape(999.dp),
        border = BorderStroke(1.5.dp, accent),
        shadowElevation = 10.dp,
        modifier = modifier,
    ) {
        Row(
            modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(5.dp),
        ) {
            Icon(icon, contentDescription = null, tint = accent, modifier = Modifier.size(16.dp))
            Text(
                text = label,
                style = MaterialTheme.typography.labelMedium,
                fontWeight = FontWeight.Black,
                color = accent,
                maxLines = 1,
            )
        }
    }
}

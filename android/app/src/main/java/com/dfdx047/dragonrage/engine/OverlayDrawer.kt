// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.engine

import android.app.Activity
import android.view.KeyEvent as AndroidKeyEvent
import android.view.ViewGroup
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.tween
import androidx.compose.animation.expandVertically
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.shrinkVertically
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.focusGroup
import androidx.compose.foundation.focusable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.defaultMinSize
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.ExitToApp
import androidx.compose.material.icons.automirrored.rounded.KeyboardArrowRight
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.draw.scale
import androidx.compose.ui.focus.FocusDirection
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.platform.ViewCompositionStrategy
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import androidx.lifecycle.LifecycleRegistry
import androidx.lifecycle.ViewModelStore
import androidx.lifecycle.ViewModelStoreOwner
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.setViewTreeLifecycleOwner
import androidx.lifecycle.setViewTreeViewModelStoreOwner
import androidx.savedstate.SavedStateRegistry
import androidx.savedstate.SavedStateRegistryController
import androidx.savedstate.SavedStateRegistryOwner
import androidx.savedstate.setViewTreeSavedStateRegistryOwner
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.LauncherInputMode
import com.dfdx047.dragonrage.data.UiPrefs
import com.dfdx047.dragonrage.ui.components.LauncherAction
import com.dfdx047.dragonrage.ui.components.LauncherController
import com.dfdx047.dragonrage.ui.components.LocalLauncherController
import com.dfdx047.dragonrage.ui.components.LocalLauncherUi
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.components.glyphsFor
import com.dfdx047.dragonrage.ui.components.paletteOf
import com.dfdx047.dragonrage.ui.theme.DragonRageTheme
import com.dfdx047.dragonrage.ui.theme.ThemeMode
import kotlinx.coroutines.delay
import kotlin.math.roundToInt

/**
 * Shared minimalist in-game side drawer used by all three games (BT3, BT4, BT2).
 * Sits compactly on the left (~330–360dp) leaving the live game visible behind a light scrim;
 * tapping outside the drawer resumes the game immediately. Styled with each game's Dragon Rage theme.
 */

internal class OverlayLang(lang: String) {
    private val i = when (lang) { "pt" -> 1; "es" -> 2; else -> 0 }
    fun t(en: String, pt: String, es: String) = when (i) { 1 -> pt; 2 -> es; else -> en }
    val restartLabel: String get() = t("Restart", "Reiniciar", "Reiniciar")
}

internal class OverlayLifecycleOwner : LifecycleOwner, SavedStateRegistryOwner, ViewModelStoreOwner {
    private val registry = LifecycleRegistry(this)
    private val saved = SavedStateRegistryController.create(this)
    override val lifecycle: Lifecycle get() = registry
    override val savedStateRegistry: SavedStateRegistry get() = saved.savedStateRegistry
    override val viewModelStore = ViewModelStore()

    init {
        saved.performAttach()
        saved.performRestore(null)
        registry.currentState = Lifecycle.State.RESUMED
    }
}

internal fun attachOverlayComposeView(
    activity: Activity,
    parent: ViewGroup,
    owner: OverlayLifecycleOwner,
    game: Game,
    content: @Composable () -> Unit,
): ComposeView {
    activity.window.decorView.apply {
        setViewTreeLifecycleOwner(owner)
        setViewTreeSavedStateRegistryOwner(owner)
        setViewTreeViewModelStoreOwner(owner)
    }
    val controller = (activity as? GameActivity)?.overlayController ?: LauncherController()
    val uiPrefs = UiPrefs.get(activity)
    val view = ComposeView(activity).apply {
        setViewTreeLifecycleOwner(owner)
        setViewTreeSavedStateRegistryOwner(owner)
        setViewTreeViewModelStoreOwner(owner)
        setViewCompositionStrategy(ViewCompositionStrategy.DisposeOnDetachedFromWindow)
        isClickable = true
        isFocusable = true
        isFocusableInTouchMode = true
        setContent {
            val rawUi by uiPrefs.state.collectAsStateWithLifecycle()
            val (sharedTheme, sharedDynamic) = remember { UiPrefs.readSharedTheme(activity) }
            // The in-game side drawer always runs in Automatic mode: touching switches to touch,
            // pressing any controller button or moving a stick switches immediately to controller navigation.
            val drawerUi = remember(rawUi, sharedTheme, sharedDynamic) {
                rawUi.copy(
                    theme = sharedTheme,
                    dynamicColor = sharedDynamic,
                    inputMode = LauncherInputMode.AUTO,
                )
            }
            CompositionLocalProvider(
                LocalLauncherController provides controller,
                LocalLauncherUi provides drawerUi,
            ) {
                DragonRageTheme(mode = sharedTheme, dynamicColor = sharedDynamic, game = game) {
                    content()
                }
            }
        }
    }
    parent.addView(view, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
    view.requestFocus()
    return view
}

internal data class DrawerTab<T>(val id: T, val label: String, val icon: ImageVector)

@Composable
internal fun <T> OverlaySideDrawer(
    game: Game,
    lang: OverlayLang,
    tabs: List<DrawerTab<T>>,
    selectedTab: T,
    onSelectTab: (T) -> Unit,
    onResume: () -> Unit,
    onRequestQuit: () -> Unit,
    onBack: () -> Unit = onResume,
    topBanner: (@Composable () -> Unit)? = null,
    footerText: String? = null,
    content: @Composable ColumnScope.() -> Unit,
) {
    val scheme = MaterialTheme.colorScheme
    val palette = remember(game) { paletteOf(game) }
    val ctl = LocalLauncherController.current
    val ui = LocalLauncherUi.current
    val focusManager = LocalFocusManager.current
    val tabScroll = rememberScrollState()
    val drawerFocus = remember { FocusRequester() }
    val slide = remember { Animatable(0f) }
    LaunchedEffect(Unit) {
        slide.animateTo(1f, tween(durationMillis = 190, easing = FastOutSlowInEasing))
    }

    // Handle L1 / R1 tab switching and Back button from physical controllers while the drawer is open.
    LaunchedEffect(tabs, selectedTab) {
        ctl.actions.collect { action ->
            val idx = tabs.indexOfFirst { it.id == selectedTab }.coerceAtLeast(0)
            when (action) {
                LauncherAction.PREV_TAB -> onSelectTab(tabs[(idx - 1 + tabs.size) % tabs.size].id)
                LauncherAction.NEXT_TAB -> onSelectTab(tabs[(idx + 1) % tabs.size].id)
                LauncherAction.BACK -> onBack()
                else -> Unit
            }
        }
    }

    // Automatic Touch <-> Gamepad mode switching:
    // - Touching clears focus rings cleanly;
    // - Pressing any button or moving a stick immediately focuses the first option in the active tab.
    LaunchedEffect(ctl.recentGamepad) {
        if (!ctl.recentGamepad) {
            focusManager.clearFocus(force = true)
        } else {
            delay(30)
            val ok = runCatching { drawerFocus.requestFocus() }.isSuccess
            if (!ok) runCatching { focusManager.moveFocus(FocusDirection.Next) }
        }
    }

    // Keep the active category tab scrolled into view and re-focus tab content when switching tabs via controller.
    LaunchedEffect(selectedTab) {
        val idx = tabs.indexOfFirst { it.id == selectedTab }.coerceAtLeast(0)
        val frac = if (tabs.size <= 1) 0f else idx.toFloat() / (tabs.size - 1).toFloat()
        if (tabScroll.maxValue > 0) {
            tabScroll.animateScrollTo((tabScroll.maxValue * frac).roundToInt())
        }
        if (ctl.recentGamepad) {
            delay(30)
            val ok = runCatching { drawerFocus.requestFocus() }.isSuccess
            if (!ok) runCatching { focusManager.moveFocus(FocusDirection.Next) }
        }
    }

    val drawerShape = RoundedCornerShape(topEnd = 20.dp, bottomEnd = 20.dp)
    val gameBadge = when (game) {
        Game.BT4 -> "BT4"
        Game.BT2 -> "BT2"
        Game.BTBR -> "BT-BR"
        else -> "BT3"
    }
    val gameTitle = when (game) {
        Game.BT4 -> "TENKAICHI 4"
        Game.BT2 -> "TENKAICHI 2"
        Game.BTBR -> "VERSÃO BRASILEIRA"
        else -> "DRAGON RAGE"
    }

    BoxWithConstraints(Modifier.fillMaxSize()) {
        val drawerWidth = if (maxWidth >= 560.dp) {
            minOf(maxWidth * 0.50f, 368.dp).coerceAtLeast(308.dp)
        } else {
            minOf(maxWidth * 0.86f, 356.dp)
        }

        // Translucent scrim over the live game; tapping outside resumes at once (non-focusable by D-pad).
        Box(
            Modifier
                .fillMaxSize()
                .focusProperties { canFocus = false }
                .background(Color.Black.copy(alpha = 0.38f * slide.value))
                .clickable(
                    interactionSource = remember { MutableInteractionSource() },
                    indication = null,
                    onClick = onResume,
                ),
        )

        // Compact left side drawer
        Box(
            Modifier
                .width(drawerWidth)
                .fillMaxHeight()
                .offset { IntOffset(x = (-drawerWidth.roundToPx() * (1f - slide.value)).roundToInt(), y = 0) }
                .clip(drawerShape)
                .background(palette.deep.copy(alpha = 0.94f))
                .drawBehind {
                    // Subtle signature top-left energy glow matching the app's GameBackdrop
                    drawRect(
                        Brush.radialGradient(
                            0f to palette.hot.copy(alpha = 0.16f),
                            0.75f to palette.warm.copy(alpha = 0.04f),
                            1f to Color.Transparent,
                            center = Offset(size.width * 0.15f, 0f),
                            radius = size.width * 0.95f,
                        ),
                    )
                    // Luminous 1.5dp accent edge on the right side of the drawer
                    drawRect(
                        Brush.verticalGradient(
                            listOf(
                                palette.hot.copy(alpha = 0.65f),
                                palette.warm.copy(alpha = 0.30f),
                                palette.hot.copy(alpha = 0.18f),
                            ),
                        ),
                        topLeft = Offset(size.width - 1.5.dp.toPx(), 0f),
                        size = androidx.compose.ui.geometry.Size(1.5.dp.toPx(), size.height),
                    )
                }
                .focusProperties { canFocus = false }
                .clickable(interactionSource = remember { MutableInteractionSource() }, indication = null) {},
        ) {
            CompositionLocalProvider(androidx.compose.material3.LocalContentColor provides scheme.onBackground) {
                Column(
                    Modifier
                        .fillMaxSize()
                        .windowInsetsPadding(WindowInsets.safeDrawing)
                        .padding(start = 12.dp, end = 12.dp, top = 10.dp, bottom = 8.dp),
                ) {
                    // Compact Header
                    Row(
                        Modifier.fillMaxWidth(),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(8.dp),
                    ) {
                        Box(
                            Modifier
                                .clip(RoundedCornerShape(6.dp))
                                .background(palette.hot.copy(alpha = 0.20f))
                                .border(1.dp, palette.hot.copy(alpha = 0.55f), RoundedCornerShape(6.dp))
                                .padding(horizontal = 6.dp, vertical = 2.dp),
                        ) {
                            Text(
                                gameBadge,
                                fontSize = 10.sp,
                                fontWeight = FontWeight.Black,
                                color = palette.hot,
                                letterSpacing = 0.6.sp,
                            )
                        }
                        Text(
                            gameTitle,
                            style = MaterialTheme.typography.titleSmall.copy(
                                fontWeight = FontWeight.Black,
                                fontStyle = FontStyle.Italic,
                                letterSpacing = 0.8.sp,
                            ),
                            color = scheme.onSurface,
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis,
                            modifier = Modifier.weight(1f),
                        )
                        // Compact Quit button
                        Surface(
                            onClick = onRequestQuit,
                            shape = RoundedCornerShape(10.dp),
                            color = scheme.surfaceContainerHigh.copy(alpha = 0.85f),
                            border = BorderStroke(1.dp, scheme.outlineVariant.copy(alpha = 0.45f)),
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp), playSfx = false),
                        ) {
                            Row(
                                Modifier.padding(horizontal = 8.dp, vertical = 6.dp),
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(4.dp),
                            ) {
                                Icon(Icons.AutoMirrored.Rounded.ExitToApp, null, Modifier.size(15.dp), tint = scheme.onSurfaceVariant)
                                Text(lang.t("Quit", "Sair", "Salir"), fontSize = 11.sp, fontWeight = FontWeight.SemiBold, color = scheme.onSurfaceVariant)
                            }
                        }
                        // Compact Resume pill
                        Surface(
                            onClick = onResume,
                            shape = RoundedCornerShape(10.dp),
                            color = scheme.primary,
                            contentColor = scheme.onPrimary,
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp), color = Color.White, playSfx = false),
                        ) {
                            Row(
                                Modifier.padding(horizontal = 10.dp, vertical = 6.dp),
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(3.dp),
                            ) {
                                Icon(Icons.Rounded.PlayArrow, null, Modifier.size(16.dp))
                                Text(lang.t("Play", "Voltar", "Volver"), fontSize = 11.sp, fontWeight = FontWeight.Bold)
                            }
                        }
                    }

                    Spacer(Modifier.height(8.dp))

                    // Optional live online/spectator banner
                    if (topBanner != null) {
                        topBanner()
                        Spacer(Modifier.height(6.dp))
                    }

                    // Compact horizontal category pills
                    Row(
                        Modifier
                            .fillMaxWidth()
                            .horizontalScroll(tabScroll),
                        horizontalArrangement = Arrangement.spacedBy(5.dp),
                    ) {
                        tabs.forEach { tab ->
                            val selected = tab.id == selectedTab
                            Surface(
                                onClick = { onSelectTab(tab.id) },
                                shape = RoundedCornerShape(9.dp),
                                color = if (selected) scheme.primary else scheme.surfaceContainer.copy(alpha = 0.72f),
                                contentColor = if (selected) scheme.onPrimary else scheme.onSurfaceVariant,
                                border = if (selected) null else BorderStroke(1.dp, scheme.outlineVariant.copy(alpha = 0.30f)),
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(9.dp), playSfx = false),
                            ) {
                                Row(
                                    Modifier.padding(horizontal = 9.dp, vertical = 6.dp),
                                    verticalAlignment = Alignment.CenterVertically,
                                    horizontalArrangement = Arrangement.spacedBy(5.dp),
                                ) {
                                    Icon(tab.icon, null, Modifier.size(14.dp))
                                    Text(
                                        tab.label,
                                        fontSize = 11.5.sp,
                                        fontWeight = if (selected) FontWeight.Bold else FontWeight.Medium,
                                        maxLines = 1,
                                    )
                                }
                            }
                        }
                    }

                    Spacer(Modifier.height(8.dp))
                    HorizontalDivider(color = scheme.outlineVariant.copy(alpha = 0.25f))
                    Spacer(Modifier.height(8.dp))

                    // Scrollable tab content (receives automatic focus when navigating by controller)
                    androidx.compose.runtime.key(selectedTab) {
                        Column(
                            Modifier
                                .weight(1f)
                                .fillMaxWidth()
                                .focusRequester(drawerFocus)
                                .focusGroup()
                                .verticalScroll(rememberScrollState())
                                .padding(bottom = 12.dp),
                            verticalArrangement = Arrangement.spacedBy(8.dp),
                            content = content,
                        )
                    }

                    // Minimal status footer + auto-switching compact controller hint bar
                    if (!footerText.isNullOrEmpty()) {
                        HorizontalDivider(color = scheme.outlineVariant.copy(alpha = 0.20f))
                        Spacer(Modifier.height(5.dp))
                        Text(
                            footerText,
                            fontSize = 10.sp,
                            color = scheme.onSurfaceVariant.copy(alpha = 0.75f),
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis,
                        )
                    }
                    AnimatedVisibility(
                        visible = ctl.recentGamepad,
                        enter = fadeIn() + expandVertically(),
                        exit = fadeOut() + shrinkVertically(),
                    ) {
                        val glyphs = glyphsFor(ctl.resolvedIconStyle(ui.iconStyle), ui.buttonLayout)
                        val drawerHints = listOf(
                            "${glyphs.l1}/${glyphs.r1}" to lang.t("Tabs", "Abas", "Pestañas"),
                            glyphs.confirm to lang.t("Select", "Selecionar", "Elegir"),
                            glyphs.back to lang.t("Close", "Voltar", "Volver"),
                        )
                        Row(
                            Modifier
                                .fillMaxWidth()
                                .padding(top = 6.dp)
                                .clip(RoundedCornerShape(999.dp))
                                .background(scheme.surfaceContainerLowest.copy(alpha = 0.72f))
                                .border(1.dp, scheme.primary.copy(alpha = 0.30f), RoundedCornerShape(999.dp))
                                .horizontalScroll(rememberScrollState())
                                .padding(horizontal = 10.dp, vertical = 4.dp),
                            horizontalArrangement = Arrangement.spacedBy(8.dp, Alignment.CenterHorizontally),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            drawerHints.forEachIndexed { idx, (badge, label) ->
                                if (idx > 0) {
                                    Box(Modifier.width(1.dp).height(10.dp).background(scheme.onSurface.copy(alpha = 0.14f)))
                                }
                                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                                    if (badge.length == 1) {
                                        Box(
                                            Modifier
                                                .size(17.dp)
                                                .clip(CircleShape)
                                                .background(scheme.primary.copy(alpha = 0.18f))
                                                .border(1.dp, scheme.primary.copy(alpha = 0.58f), CircleShape),
                                            contentAlignment = Alignment.Center,
                                        ) {
                                            Text(badge, color = scheme.primary, fontSize = 9.sp, fontWeight = FontWeight.Bold, maxLines = 1)
                                        }
                                    } else {
                                        Box(
                                            Modifier
                                                .defaultMinSize(minHeight = 17.dp)
                                                .clip(RoundedCornerShape(5.dp))
                                                .background(scheme.onSurface.copy(alpha = 0.08f))
                                                .border(1.dp, scheme.onSurface.copy(alpha = 0.22f), RoundedCornerShape(5.dp))
                                                .padding(horizontal = 5.dp, vertical = 1.dp),
                                            contentAlignment = Alignment.Center,
                                        ) {
                                            Text(badge, color = scheme.onSurface.copy(alpha = 0.90f), fontSize = 8.5.sp, fontWeight = FontWeight.SemiBold, maxLines = 1)
                                        }
                                    }
                                    Text(label, color = scheme.onSurface.copy(alpha = 0.82f), fontSize = 10.sp, fontWeight = FontWeight.Medium, maxLines = 1)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
internal fun OverlayQuitDialog(lang: OverlayLang, onDismiss: () -> Unit, onConfirm: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(lang.t("Quit to launcher?", "Sair para o app?", "¿Salir a la app?")) },
        text = {
            Text(
                lang.t(
                    "The game will close and unsaved progress will be lost.",
                    "O jogo vai fechar e o progresso não salvo será perdido.",
                    "El juego se cerrará y el progreso no guardado se perderá.",
                ),
            )
        },
        confirmButton = {
            Button(
                onClick = onConfirm,
                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(12.dp), playSfx = false),
            ) { Text(lang.t("Quit", "Sair", "Salir")) }
        },
        dismissButton = {
            TextButton(
                onClick = onDismiss,
                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(12.dp), playSfx = false),
            ) { Text(lang.t("Cancel", "Cancelar", "Cancelar")) }
        },
    )
}

/** Subtle amber flag indicating that a setting takes effect after restarting the game. */
@Composable
internal fun RestartBadge(label: String) {
    val amber = Color(0xFFFFB74D)
    Row(
        Modifier
            .clip(RoundedCornerShape(5.dp))
            .background(amber.copy(alpha = 0.14f))
            .border(0.8.dp, amber.copy(alpha = 0.50f), RoundedCornerShape(5.dp))
            .padding(horizontal = 5.dp, vertical = 1.5.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(3.dp),
    ) {
        Icon(Icons.Rounded.Refresh, null, Modifier.size(10.dp), tint = amber)
        Text(label, fontSize = 9.5.sp, fontWeight = FontWeight.SemiBold, color = amber, lineHeight = 11.sp)
    }
}

@Composable
internal fun CompactGroup(title: String? = null, content: @Composable ColumnScope.() -> Unit) {
    val scheme = MaterialTheme.colorScheme
    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
        if (!title.isNullOrEmpty()) {
            Text(
                title.uppercase(),
                fontSize = 10.sp,
                fontWeight = FontWeight.Bold,
                letterSpacing = 0.9.sp,
                color = scheme.primary.copy(alpha = 0.88f),
                modifier = Modifier.padding(start = 4.dp, top = 2.dp),
            )
        }
        Surface(
            shape = RoundedCornerShape(14.dp),
            color = scheme.surfaceContainer.copy(alpha = 0.68f),
            contentColor = scheme.onSurface,
            border = BorderStroke(1.dp, scheme.outlineVariant.copy(alpha = 0.28f)),
            modifier = Modifier.fillMaxWidth(),
        ) {
            Column(
                Modifier.padding(horizontal = 11.dp, vertical = 8.dp),
                verticalArrangement = Arrangement.spacedBy(6.dp),
                content = content,
            )
        }
    }
}

@Composable
internal fun CompactDivider() {
    HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.18f))
}

@Composable
internal fun CompactSwitch(
    title: String,
    checked: Boolean,
    subtitle: String? = null,
    restartLabel: String? = null,
    onChange: (Boolean) -> Unit,
) {
    val scheme = MaterialTheme.colorScheme
    Row(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(8.dp))
            .gamepadFocusRing(RoundedCornerShape(8.dp), playSfx = false)
            .clickable { onChange(!checked) }
            .heightIn(min = 38.dp)
            .padding(horizontal = 4.dp, vertical = 2.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f).padding(end = 8.dp), verticalArrangement = Arrangement.spacedBy(1.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                Text(
                    title,
                    fontSize = 12.5.sp,
                    fontWeight = FontWeight.Medium,
                    color = scheme.onSurface,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis,
                    modifier = Modifier.weight(1f, fill = false),
                )
                if (restartLabel != null) RestartBadge(restartLabel)
            }
            if (!subtitle.isNullOrEmpty()) {
                Text(
                    subtitle,
                    fontSize = 10.5.sp,
                    color = scheme.onSurfaceVariant.copy(alpha = 0.85f),
                    lineHeight = 13.sp,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis,
                )
            }
        }
        Switch(
            checked = checked,
            onCheckedChange = onChange,
            modifier = Modifier.scale(0.80f).focusProperties { canFocus = false },
            colors = SwitchDefaults.colors(
                checkedTrackColor = scheme.primary,
                checkedThumbColor = scheme.onPrimary,
            ),
        )
    }
}

@Composable
internal fun <V> CompactChoice(
    title: String,
    options: List<Pair<String, V>>,
    selected: V,
    subtitle: String? = null,
    restartLabel: String? = null,
    onSelect: (V) -> Unit,
) {
    val scheme = MaterialTheme.colorScheme
    Column(Modifier.fillMaxWidth().padding(vertical = 2.dp), verticalArrangement = Arrangement.spacedBy(5.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(
                title,
                fontSize = 12.5.sp,
                fontWeight = FontWeight.Medium,
                color = scheme.onSurface,
                modifier = Modifier.weight(1f, fill = false),
            )
            if (restartLabel != null) RestartBadge(restartLabel)
        }
        Row(
            Modifier
                .fillMaxWidth()
                .horizontalScroll(rememberScrollState()),
            horizontalArrangement = Arrangement.spacedBy(5.dp),
        ) {
            options.forEach { (label, value) ->
                val isSelected = value == selected
                Surface(
                    onClick = { onSelect(value) },
                    shape = RoundedCornerShape(8.dp),
                    color = if (isSelected) scheme.primary else scheme.surfaceContainerHigh.copy(alpha = 0.80f),
                    contentColor = if (isSelected) scheme.onPrimary else scheme.onSurface,
                    border = if (isSelected) null else BorderStroke(1.dp, scheme.outlineVariant.copy(alpha = 0.30f)),
                    modifier = Modifier.gamepadFocusRing(RoundedCornerShape(8.dp), playSfx = false),
                ) {
                    Text(
                        label,
                        fontSize = 11.5.sp,
                        fontWeight = if (isSelected) FontWeight.Bold else FontWeight.Normal,
                        modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp),
                        maxLines = 1,
                    )
                }
            }
        }
        if (!subtitle.isNullOrEmpty()) {
            Text(
                subtitle,
                fontSize = 10.5.sp,
                color = scheme.onSurfaceVariant.copy(alpha = 0.85f),
                lineHeight = 13.sp,
            )
        }
    }
}

@Composable
internal fun CompactSlider(
    title: String,
    value: Int,
    range: IntRange,
    step: Int,
    unit: String = "%",
    subtitle: String? = null,
    restartLabel: String? = null,
    onChange: (Int) -> Unit,
) {
    val scheme = MaterialTheme.colorScheme
    var drag by remember(value) { mutableFloatStateOf(value.toFloat()) }
    fun commit(x: Int) = onChange(x.coerceIn(range.first, range.last))
    Column(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(8.dp))
            .gamepadFocusRing(RoundedCornerShape(8.dp), playSfx = false)
            .onPreviewKeyEvent { kev ->
                val nk = kev.nativeKeyEvent
                if (nk.action == AndroidKeyEvent.ACTION_DOWN) {
                    when (nk.keyCode) {
                        AndroidKeyEvent.KEYCODE_DPAD_LEFT -> {
                            val next = (value - step).coerceIn(range.first, range.last)
                            drag = next.toFloat()
                            commit(next)
                            true
                        }
                        AndroidKeyEvent.KEYCODE_DPAD_RIGHT -> {
                            val next = (value + step).coerceIn(range.first, range.last)
                            drag = next.toFloat()
                            commit(next)
                            true
                        }
                        else -> false
                    }
                } else {
                    false
                }
            }
            .focusable()
            .padding(horizontal = 4.dp, vertical = 2.dp),
    ) {
        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(title, fontSize = 12.5.sp, fontWeight = FontWeight.Medium, color = scheme.onSurface)
            if (restartLabel != null) RestartBadge(restartLabel)
            Spacer(Modifier.weight(1f))
            Text("${drag.roundToInt()}$unit", fontSize = 12.sp, fontWeight = FontWeight.Bold, color = scheme.primary)
        }
        Row(Modifier.fillMaxWidth().height(32.dp), verticalAlignment = Alignment.CenterVertically) {
            TextButton(
                onClick = { commit(value - step) },
                modifier = Modifier.size(30.dp).focusProperties { canFocus = false },
                contentPadding = PaddingValues(0.dp),
            ) { Text("−", fontSize = 16.sp, fontWeight = FontWeight.Bold) }
            Slider(
                value = drag,
                onValueChange = { drag = it },
                onValueChangeFinished = { commit((drag / step).roundToInt() * step) },
                valueRange = range.first.toFloat()..range.last.toFloat(),
                modifier = Modifier.weight(1f).focusProperties { canFocus = false },
                colors = SliderDefaults.colors(
                    thumbColor = scheme.primary,
                    activeTrackColor = scheme.primary,
                ),
            )
            TextButton(
                onClick = { commit(value + step) },
                modifier = Modifier.size(30.dp).focusProperties { canFocus = false },
                contentPadding = PaddingValues(0.dp),
            ) { Text("+", fontSize = 16.sp, fontWeight = FontWeight.Bold) }
        }
        if (!subtitle.isNullOrEmpty()) {
            Text(
                subtitle,
                fontSize = 10.5.sp,
                color = scheme.onSurfaceVariant.copy(alpha = 0.85f),
                lineHeight = 13.sp,
            )
        }
    }
}

@Composable
internal fun CompactAction(
    title: String,
    icon: ImageVector,
    subtitle: String? = null,
    primary: Boolean = false,
    restartLabel: String? = null,
    onClick: () -> Unit,
) {
    val scheme = MaterialTheme.colorScheme
    val accent = if (primary) scheme.primary else scheme.onSurfaceVariant
    Row(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(10.dp))
            .background(if (primary) scheme.primary.copy(alpha = 0.14f) else scheme.surfaceContainerHigh.copy(alpha = 0.65f))
            .border(1.dp, if (primary) scheme.primary.copy(alpha = 0.45f) else scheme.outlineVariant.copy(alpha = 0.25f), RoundedCornerShape(10.dp))
            .gamepadFocusRing(RoundedCornerShape(10.dp), playSfx = false)
            .clickable(onClick = onClick)
            .padding(horizontal = 10.dp, vertical = 9.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        Box(
            Modifier
                .size(28.dp)
                .clip(CircleShape)
                .background(accent.copy(alpha = 0.18f)),
            contentAlignment = Alignment.Center,
        ) {
            Icon(icon, null, Modifier.size(16.dp), tint = accent)
        }
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(1.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                Text(title, fontSize = 12.5.sp, fontWeight = FontWeight.SemiBold, color = scheme.onSurface)
                if (restartLabel != null) RestartBadge(restartLabel)
            }
            if (!subtitle.isNullOrEmpty()) {
                Text(subtitle, fontSize = 10.5.sp, color = scheme.onSurfaceVariant.copy(alpha = 0.85f), lineHeight = 13.sp)
            }
        }
        Icon(Icons.AutoMirrored.Rounded.KeyboardArrowRight, null, Modifier.size(18.dp), tint = scheme.onSurfaceVariant)
    }
}

@Composable
internal fun CompactNote(text: String) {
    Text(
        text,
        fontSize = 11.sp,
        color = MaterialTheme.colorScheme.onSurfaceVariant.copy(alpha = 0.85f),
        lineHeight = 14.sp,
    )
}

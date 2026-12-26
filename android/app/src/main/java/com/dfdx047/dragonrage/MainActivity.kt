package com.dfdx047.dragonrage

import android.content.Intent
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBars
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.pager.HorizontalPager
import androidx.compose.foundation.pager.rememberPagerState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.runtime.rememberCoroutineScope
import kotlinx.coroutines.launch
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AutoAwesome
import androidx.compose.material.icons.rounded.BugReport
import androidx.compose.material.icons.rounded.DeveloperBoard
import androidx.compose.material.icons.rounded.EmojiEvents
import androidx.compose.material.icons.rounded.Extension
import androidx.compose.material.icons.rounded.GridView
import androidx.compose.material.icons.rounded.Home
import androidx.compose.material.icons.rounded.LockOpen
import androidx.compose.material.icons.rounded.Save
import androidx.compose.material.icons.rounded.Settings
import androidx.compose.material.icons.rounded.SportsEsports
import androidx.compose.material.icons.rounded.SwapHoriz
import androidx.compose.material.icons.rounded.Texture
import androidx.compose.material.icons.rounded.Tune
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationRail
import androidx.compose.material3.NavigationRailItem
import androidx.compose.material3.Scaffold
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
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
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.ViewModelProvider
import androidx.lifecycle.compose.LifecycleEventEffect
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.navigation.NavGraph.Companion.findStartDestination
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.composable
import androidx.navigation.compose.currentBackStackEntryAsState
import androidx.navigation.compose.rememberNavController
import com.dfdx047.dragonrage.audio.LauncherAudio
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.LauncherButtonLayout
import com.dfdx047.dragonrage.data.LauncherInputMode
import com.dfdx047.dragonrage.data.UiPrefs
import com.dfdx047.dragonrage.ui.components.BusyBar
import com.dfdx047.dragonrage.ui.components.GameBackdrop
import com.dfdx047.dragonrage.ui.components.GamepadHintBar
import com.dfdx047.dragonrage.ui.components.LauncherAction
import com.dfdx047.dragonrage.ui.components.LauncherController
import com.dfdx047.dragonrage.ui.components.LocalLauncherController
import com.dfdx047.dragonrage.ui.components.LocalLauncherUi
import com.dfdx047.dragonrage.ui.components.LocalLiteUi
import com.dfdx047.dragonrage.ui.components.PageTile
import com.dfdx047.dragonrage.ui.components.ScreenTitle
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.components.glyphsFor
import com.dfdx047.dragonrage.ui.screens.Bt2SavesScreen
import com.dfdx047.dragonrage.ui.screens.AchievementsScreen
import com.dfdx047.dragonrage.ui.screens.AchievementCornerOverlay
import com.dfdx047.dragonrage.ui.screens.CheatsScreen
import com.dfdx047.dragonrage.ui.screens.CreationStudioScreen
import com.dfdx047.dragonrage.ui.screens.STUDIO_GUIDE_TOTAL_STEPS
import com.dfdx047.dragonrage.ui.screens.StudioGuideOverlay
import com.dfdx047.dragonrage.ui.screens.OnboardingWizardDialog
import com.dfdx047.dragonrage.ui.screens.ControlsScreen
import com.dfdx047.dragonrage.ui.screens.DebugScreen
import com.dfdx047.dragonrage.ui.screens.DriversScreen
import com.dfdx047.dragonrage.ui.screens.GraphicsScreen
import com.dfdx047.dragonrage.ui.screens.HomeScreen
import com.dfdx047.dragonrage.ui.screens.LastRunDialog
import com.dfdx047.dragonrage.ui.screens.ModsScreen
import com.dfdx047.dragonrage.ui.screens.SavesScreen
import com.dfdx047.dragonrage.ui.screens.SelectStyleDialog
import com.dfdx047.dragonrage.ui.screens.SettingsScreen
import com.dfdx047.dragonrage.ui.screens.TexFailDialog
import com.dfdx047.dragonrage.ui.screens.TexturesScreen
import com.dfdx047.dragonrage.ui.screens.UpdateDialog
import com.dfdx047.dragonrage.ui.screens.WelcomeScreen
import com.dfdx047.dragonrage.ui.screens.bt2.Bt2CheatsScreen
import com.dfdx047.dragonrage.ui.screens.bt2.Bt2ControlsScreen
import com.dfdx047.dragonrage.ui.screens.bt2.Bt2DebugScreen
import com.dfdx047.dragonrage.ui.screens.bt2.Bt2DriversScreen
import com.dfdx047.dragonrage.ui.screens.bt2.Bt2GraphicsScreen
import com.dfdx047.dragonrage.ui.screens.bt2.Bt2HomeScreen
import com.dfdx047.dragonrage.ui.screens.bt2.Bt2ModsScreen
import com.dfdx047.dragonrage.ui.screens.bt2.Bt2SettingsScreen
import com.dfdx047.dragonrage.ui.screens.bt2.Bt2TexturesScreen
import com.dfdx047.dragonrage.ui.theme.DragonRageTheme
import kotlin.math.abs

class MainActivity : ComponentActivity() {
    companion object {
        const val EXTRA_RETURN_TO_STUDIO = "dr_return_to_studio"
        const val EXTRA_STUDIO_GAME = "dr_studio_game"
        const val EXTRA_STUDIO_TAB = "dr_studio_tab"
        const val EXTRA_STUDIO_SLUG = "dr_studio_slug"
    }

    private val bt2: Bt2ViewModel by viewModels() // (Budokai Tenkaichi 2's own: its folder, settings and pages)
    private lateinit var uiPrefs: UiPrefs
    private lateinit var launcherAudio: LauncherAudio
    private val launcherController = LauncherController()
    private val returnToStudioTick = mutableIntStateOf(0)
    private val returnToStudioGame = mutableStateOf<String?>(null)
    private val returnToStudioTab = mutableStateOf<String?>(null)
    private val returnToStudioSlug = mutableStateOf<String?>(null)

    @Volatile private var onWelcomeScreen = true
    @Volatile private var onStudioHub = false
    @Volatile private var studioGuideKeyHandler: ((Int, Boolean, Boolean) -> Boolean)? = null

    // Analog stick & HAT D-Pad repeat engine for seamless full-launcher controller navigation
    private val repeatHandler = Handler(Looper.getMainLooper())
    private var activeAxisKey = 0
    private var repeatRunnable: Runnable? = null

    private val inputDevices = object : android.hardware.input.InputManager.InputDeviceListener {
        override fun onInputDeviceAdded(deviceId: Int) = launcherController.refreshDevices()
        override fun onInputDeviceRemoved(deviceId: Int) = launcherController.refreshDevices()
        override fun onInputDeviceChanged(deviceId: Int) = launcherController.refreshDevices()
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        handleStudioReturnIntent(intent)
    }

    private fun handleStudioReturnIntent(intent: Intent?) {
        if (intent?.getBooleanExtra(EXTRA_RETURN_TO_STUDIO, false) == true) {
            val g = intent.getStringExtra(EXTRA_STUDIO_GAME)
            if (!g.isNullOrBlank()) returnToStudioGame.value = g
            returnToStudioTab.value = intent.getStringExtra(EXTRA_STUDIO_TAB)
            returnToStudioSlug.value = intent.getStringExtra(EXTRA_STUDIO_SLUG)
            returnToStudioTick.intValue++
            intent.removeExtra(EXTRA_RETURN_TO_STUDIO)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        uiPrefs = UiPrefs.get(this)
        launcherAudio = LauncherAudio.get(this)
        handleStudioReturnIntent(intent)
        com.dfdx047.dragonrage.data.UpdateNotifier.ensureChannel(this)
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.TIRAMISU &&
            !com.dfdx047.dragonrage.data.UpdateNotifier.hasPermission(this)
        ) {
            requestPermissions(arrayOf(android.Manifest.permission.POST_NOTIFICATIONS), 7002)
        }

        setContent {
            // Welcome Hub: Page 0 = 4 Games covers, Page 1 = DragonRage Studio 3D full-screen (Swipe or L1/R1)
            var chosen by rememberSaveable { mutableStateOf<String?>(null) }
            var studioGameId by rememberSaveable { mutableStateOf(uiPrefs.studioGame.id) }
            val ui by uiPrefs.state.collectAsStateWithLifecycle()
            var showStudioGuide by rememberSaveable { mutableStateOf(!ui.studioGuideSeenV1) }
            var studioGuideStep by rememberSaveable { mutableIntStateOf(0) }
            val game = chosen?.let { Game.of(it) }
            val hubPager = rememberPagerState(initialPage = if (returnToStudioTick.intValue > 0) 1 else 0, pageCount = { 2 })
            val hubScope = rememberCoroutineScope()
            LaunchedEffect(returnToStudioTick.intValue) {
                if (returnToStudioTick.intValue > 0) {
                    returnToStudioGame.value?.let { gid ->
                        val g = Game.of(gid).let { if (it == Game.BT2) Game.BT3 else it }
                        studioGameId = g.id
                        uiPrefs.setStudioGame(g)
                    }
                    chosen = null
                    if (hubPager.currentPage != 1) {
                        hubPager.scrollToPage(1)
                    }
                }
            }
            onWelcomeScreen = game == null && hubPager.currentPage == 0
            onStudioHub = game == null && hubPager.currentPage == 1

            // Gamepad navigation exclusively bound to the Esfera Guia overlay while active
            DisposableEffect(game, showStudioGuide, studioGuideStep) {
                if (game == null && showStudioGuide) {
                    studioGuideKeyHandler = { code, isConfirm, isBack ->
                        when {
                            isBack || code == KeyEvent.KEYCODE_BUTTON_START || code == KeyEvent.KEYCODE_ESCAPE -> {
                                launcherAudio.playSfx(LauncherAudio.Sfx.BACK)
                                uiPrefs.setStudioGuideSeenV1(true)
                                showStudioGuide = false
                                true
                            }
                            code == KeyEvent.KEYCODE_BUTTON_X || code == KeyEvent.KEYCODE_DPAD_LEFT -> {
                                if (studioGuideStep > 0) {
                                    launcherAudio.playSfx(LauncherAudio.Sfx.BACK)
                                    studioGuideStep--
                                }
                                true
                            }
                            isConfirm || code == KeyEvent.KEYCODE_DPAD_CENTER || code == KeyEvent.KEYCODE_ENTER ||
                                code == KeyEvent.KEYCODE_NUMPAD_ENTER || code == KeyEvent.KEYCODE_DPAD_RIGHT -> {
                                launcherAudio.playSfx(LauncherAudio.Sfx.CONFIRM)
                                if (studioGuideStep >= STUDIO_GUIDE_TOTAL_STEPS - 1) {
                                    uiPrefs.setStudioGuideSeenV1(true)
                                    showStudioGuide = false
                                } else {
                                    studioGuideStep++
                                }
                                true
                            }
                            else -> true
                        }
                    }
                } else {
                    studioGuideKeyHandler = null
                }
                onDispose {
                    studioGuideKeyHandler = null
                }
            }

            LaunchedEffect(ui) { launcherAudio.applyPrefs(ui) }
            LaunchedEffect(game, onStudioHub, studioGameId) {
                val trackGame = game ?: if (onStudioHub) Game.of(studioGameId) else null
                launcherAudio.setTrack(LauncherAudio.Track.forGame(trackGame))
            }

            // Physical gamepad L1/R1 on Page 1 (Studio Hub) routes to CreationStudio's subTabHandler; SELECT returns to Page 0
            LaunchedEffect(launcherController, onStudioHub) {
                if (!onStudioHub) return@LaunchedEffect
                launcherController.actions.collect { act ->
                    when (act) {
                        LauncherAction.PREV_TAB -> launcherController.subTabHandler?.invoke(-1)
                        LauncherAction.NEXT_TAB -> launcherController.subTabHandler?.invoke(+1)
                        LauncherAction.SWITCH_GAME -> {
                            launcherAudio.playSfx(LauncherAudio.Sfx.BACK)
                            hubScope.launch { hubPager.animateScrollToPage(0) }
                        }
                        else -> Unit
                    }
                }
            }

            val studioTargetGame = Game.of(studioGameId).let { if (it == Game.BT2) Game.BT3 else it }

            CompositionLocalProvider(
                LocalLauncherController provides launcherController,
                LocalLauncherUi provides ui,
            ) {
                DragonRageTheme(mode = ui.theme, dynamicColor = ui.dynamicColor, game = game ?: studioTargetGame) {
                    if (game == null) {
                        Box(Modifier.fillMaxSize()) {
                            HorizontalPager(
                                state = hubPager,
                                // Swipe left on Page 0 glides into Studio; disabled on Page 1 (or during Guide) so 3D 360° touch orbit never conflicts!
                                userScrollEnabled = hubPager.currentPage == 0 && !showStudioGuide,
                                beyondViewportPageCount = 0,
                                modifier = Modifier.fillMaxSize(),
                            ) { page ->
                                if (page == 0) {
                                    WelcomeScreen(
                                        last = uiPrefs.game,
                                        onOpenStudio = {
                                            hubScope.launch { hubPager.animateScrollToPage(1) }
                                        },
                                    ) { g ->
                                        uiPrefs.setGame(g)
                                        chosen = g.id
                                    }
                                } else {
                                    val studioVm = remember(studioTargetGame) {
                                        ViewModelProvider(
                                            this@MainActivity,
                                            AppViewModel.factory(application, studioTargetGame),
                                        )["game-${studioTargetGame.id}", AppViewModel::class.java]
                                    }
                                    BackHandler(enabled = hubPager.currentPage == 1 && !showStudioGuide) {
                                        launcherAudio.playSfx(LauncherAudio.Sfx.BACK)
                                        hubScope.launch { hubPager.animateScrollToPage(0) }
                                    }
                                    CreationStudioScreen(
                                        vm = studioVm,
                                        onBack = {
                                            launcherAudio.playSfx(LauncherAudio.Sfx.BACK)
                                            hubScope.launch { hubPager.animateScrollToPage(0) }
                                        },
                                        onSelectTargetGame = { target ->
                                            uiPrefs.setStudioGame(target)
                                            studioGameId = target.id
                                        },
                                        onOpenGameSetup = { target ->
                                            uiPrefs.setGame(target)
                                            uiPrefs.setStudioGame(target)
                                            studioGameId = target.id
                                            chosen = target.id
                                        },
                                        onReplayGuide = {
                                            launcherAudio.playSfx(LauncherAudio.Sfx.CONFIRM)
                                            studioGuideStep = 0
                                            showStudioGuide = true
                                            hubScope.launch { hubPager.animateScrollToPage(0) }
                                        },
                                        suppressTargetPicker = showStudioGuide,
                                        returnFromGameTick = returnToStudioTick.intValue,
                                        returnStudioTab = returnToStudioTab.value,
                                        returnStudioSlug = returnToStudioSlug.value,
                                    )
                                }
                            }

                            if (showStudioGuide) {
                                StudioGuideOverlay(
                                    step = studioGuideStep,
                                    onStepChange = { next ->
                                        launcherAudio.playSfx(if (next > studioGuideStep) LauncherAudio.Sfx.CONFIRM else LauncherAudio.Sfx.BACK)
                                        studioGuideStep = next
                                    },
                                    onEnsureHubPage = { targetPage ->
                                        if (hubPager.currentPage != targetPage) {
                                            hubScope.launch { hubPager.animateScrollToPage(targetPage) }
                                        }
                                    },
                                    onDismiss = {
                                        launcherAudio.playSfx(LauncherAudio.Sfx.CONFIRM)
                                        uiPrefs.setStudioGuideSeenV1(true)
                                        showStudioGuide = false
                                    },
                                )
                            }
                        }
                    } else if (game == Game.BT2) {
                        // BT2 has no AppViewModel: its pages, view model and files (bt2/) are apart from BT3's and BT4's
                        val gpu by bt2.gpuName.collectAsStateWithLifecycle()
                        val liteUi = remember(gpu) {
                            gpu.isNotBlank() && (com.dfdx047.dragonrage.data.GpuProfiles.profile(gpu)?.tier ?: 2) <= 1
                        }
                        BackHandler {
                            launcherAudio.playSfx(LauncherAudio.Sfx.BACK)
                            chosen = null
                        }
                        CompositionLocalProvider(LocalLiteUi provides liteUi) {
                            Bt2App(bt2, onSwitchGame = {
                                launcherAudio.playSfx(LauncherAudio.Sfx.BACK)
                                chosen = null
                            })
                        }
                    } else {
                        val vm = remember(game) {
                            ViewModelProvider(this@MainActivity, AppViewModel.factory(application, game))["game-${game.id}", AppViewModel::class.java]
                        }
                        val gpu by vm.gpuName.collectAsStateWithLifecycle()
                        val liteUi = remember(gpu) {
                            gpu.isNotBlank() && (com.dfdx047.dragonrage.data.GpuProfiles.profile(gpu)?.tier ?: 2) <= 1
                        }
                        BackHandler {
                            launcherAudio.playSfx(LauncherAudio.Sfx.BACK)
                            chosen = null
                        }
                        CompositionLocalProvider(LocalLiteUi provides liteUi) {
                            DragonRageApp(
                                vm = vm,
                                onSwitchGame = {
                                    launcherAudio.playSfx(LauncherAudio.Sfx.BACK)
                                    chosen = null
                                },
                                onReplayGuide = {
                                    launcherAudio.playSfx(LauncherAudio.Sfx.CONFIRM)
                                    studioGuideStep = 0
                                    showStudioGuide = true
                                    chosen = null
                                    hubScope.launch { hubPager.animateScrollToPage(0) }
                                },
                            )
                        }
                    }
                }
            }
        }
    }

    override fun onResume() {
        super.onResume()
        com.dfdx047.dragonrage.data.PerfMeterPrefs.get(this).reload()
        launcherController.refreshDevices()
        runCatching {
            (getSystemService(INPUT_SERVICE) as android.hardware.input.InputManager)
                .registerInputDeviceListener(inputDevices, repeatHandler)
        }
        launcherAudio.onForeground()
    }

    override fun onPause() {
        stopAxisRepeat()
        runCatching {
            (getSystemService(INPUT_SERVICE) as android.hardware.input.InputManager)
                .unregisterInputDeviceListener(inputDevices)
        }
        launcherAudio.onBackground()
        super.onPause()
    }

    override fun onDestroy() {
        stopAxisRepeat()
        super.onDestroy()
    }

    override fun dispatchTouchEvent(ev: MotionEvent): Boolean {
        if (ev.action == MotionEvent.ACTION_DOWN) {
            launcherController.onTouchInput()
        }
        return super.dispatchTouchEvent(ev)
    }

    override fun dispatchGenericMotionEvent(ev: MotionEvent): Boolean {
        if (launcherController.capturingGamepadBind) return super.dispatchGenericMotionEvent(ev)
        val ui = uiPrefs.state.value
        if (ui.inputMode == LauncherInputMode.TOUCH_ONLY) return super.dispatchGenericMotionEvent(ev)

        val isJoy = (ev.source and InputDevice.SOURCE_CLASS_JOYSTICK) != 0 ||
            (ev.source and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
        if (isJoy && ev.action == MotionEvent.ACTION_MOVE) {
            val dead = (ui.stickDeadzone / 100f).coerceIn(0.15f, 0.7f)
            val hatX = ev.getAxisValue(MotionEvent.AXIS_HAT_X)
            val hatY = ev.getAxisValue(MotionEvent.AXIS_HAT_Y)
            val lx = ev.getAxisValue(MotionEvent.AXIS_X)
            val ly = ev.getAxisValue(MotionEvent.AXIS_Y)

            val x = if (abs(hatX) > 0.5f) hatX else if (abs(lx) > dead) lx else 0f
            val y = if (abs(hatY) > 0.5f) hatY else if (abs(ly) > dead) ly else 0f

            val keyCode = when {
                abs(x) >= abs(y) && x < -0.5f -> KeyEvent.KEYCODE_DPAD_LEFT
                abs(x) >= abs(y) && x > 0.5f -> KeyEvent.KEYCODE_DPAD_RIGHT
                abs(y) > abs(x) && y < -0.5f -> KeyEvent.KEYCODE_DPAD_UP
                abs(y) > abs(x) && y > 0.5f -> KeyEvent.KEYCODE_DPAD_DOWN
                else -> 0
            }

            if (keyCode != 0) {
                launcherController.onGamepadInput(ev.device)
                if (keyCode != activeAxisKey) {
                    stopAxisRepeat()
                    activeAxisKey = keyCode
                    sendSyntheticDpad(keyCode)
                    val r = object : Runnable {
                        override fun run() {
                            if (activeAxisKey == keyCode) {
                                sendSyntheticDpad(keyCode)
                                repeatHandler.postDelayed(this, 185L)
                            }
                        }
                    }
                    repeatRunnable = r
                    repeatHandler.postDelayed(r, 340L)
                }
                return true
            } else if (activeAxisKey != 0) {
                stopAxisRepeat()
            }
        }
        return super.dispatchGenericMotionEvent(ev)
    }

    private fun stopAxisRepeat() {
        activeAxisKey = 0
        repeatRunnable?.let { repeatHandler.removeCallbacks(it) }
        repeatRunnable = null
    }

    private fun sendSyntheticDpad(keyCode: Int) {
        val now = SystemClock.uptimeMillis()
        dispatchKeyEvent(KeyEvent(now, now, KeyEvent.ACTION_DOWN, keyCode, 0, 0, -1, 0, 0, InputDevice.SOURCE_GAMEPAD))
        dispatchKeyEvent(KeyEvent(now, now, KeyEvent.ACTION_UP, keyCode, 0, 0, -1, 0, 0, InputDevice.SOURCE_GAMEPAD))
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (launcherController.capturingGamepadBind) return super.dispatchKeyEvent(event)
        val ui = uiPrefs.state.value
        val code = event.keyCode
        val fromGamepad = isGamepadKey(event)

        if (fromGamepad) {
            if (ui.inputMode == LauncherInputMode.TOUCH_ONLY) return true
            launcherController.onGamepadInput(event.device)
        }

        val nintendo = ui.buttonLayout == LauncherButtonLayout.NINTENDO
        val isConfirm = (code == KeyEvent.KEYCODE_BUTTON_A && !nintendo) ||
            (code == KeyEvent.KEYCODE_BUTTON_B && nintendo)
        val isBack = (code == KeyEvent.KEYCODE_BUTTON_B && !nintendo) ||
            (code == KeyEvent.KEYCODE_BUTTON_A && nintendo)

        // 0. Esfera Guia interactive onboarding overlay (consumes gamepad & desktop keys while visible)
        val guideHandler = studioGuideKeyHandler
        if (guideHandler != null && (fromGamepad || code in listOf(
                KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_DPAD_UP,
                KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER,
                KeyEvent.KEYCODE_NUMPAD_ENTER, KeyEvent.KEYCODE_ESCAPE,
            ))
        ) {
            if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                guideHandler(code, isConfirm, isBack)
            }
            return true
        }

        // 1. Welcome screen navigation (D-Pad / Stick = choose game; L1/R1 = direct to DragonRage Studio; A/Start = enter)
        if (onWelcomeScreen && (fromGamepad || code in listOf(KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_ENTER))) {
            if (event.action == KeyEvent.ACTION_DOWN) {
                when {
                    code == KeyEvent.KEYCODE_DPAD_LEFT || code == KeyEvent.KEYCODE_DPAD_UP -> {
                        launcherController.emit(LauncherAction.WELCOME_PREV)
                        return true
                    }
                    code == KeyEvent.KEYCODE_DPAD_RIGHT || code == KeyEvent.KEYCODE_DPAD_DOWN -> {
                        launcherController.emit(LauncherAction.WELCOME_NEXT)
                        return true
                    }
                    code == KeyEvent.KEYCODE_BUTTON_R1 || code == KeyEvent.KEYCODE_BUTTON_L1 -> {
                        if (event.repeatCount == 0) {
                            launcherController.emit(LauncherAction.OPEN_STUDIO_HUB)
                        }
                        return true
                    }
                    isConfirm || code == KeyEvent.KEYCODE_BUTTON_START || code == KeyEvent.KEYCODE_DPAD_CENTER || code == KeyEvent.KEYCODE_ENTER -> {
                        launcherController.emit(LauncherAction.WELCOME_CONFIRM)
                        return true
                    }
                }
            }
            if (code == KeyEvent.KEYCODE_BUTTON_L1 || code == KeyEvent.KEYCODE_BUTTON_R1 || isConfirm || code == KeyEvent.KEYCODE_BUTTON_START) {
                return true
            }
        }

        // 2. Game launcher screens (BT3, BT4, BT2) full controller / DeX / TV navigation
        val isDeskKey = code == KeyEvent.KEYCODE_ESCAPE || code == KeyEvent.KEYCODE_ENTER || code == KeyEvent.KEYCODE_NUMPAD_ENTER
        if (!onWelcomeScreen && (fromGamepad || isDeskKey)) {
            when {
                // Shoulder tabs (L1 / R1)
                ui.shoulderTabs && code == KeyEvent.KEYCODE_BUTTON_L1 -> {
                    if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                        launcherController.emit(LauncherAction.PREV_TAB)
                    }
                    return true
                }
                ui.shoulderTabs && code == KeyEvent.KEYCODE_BUTTON_R1 -> {
                    if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                        launcherController.emit(LauncherAction.NEXT_TAB)
                    }
                    return true
                }
                // START quick play
                ui.startQuickPlay && code == KeyEvent.KEYCODE_BUTTON_START -> {
                    if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                        launcherController.emit(LauncherAction.QUICK_PLAY)
                    }
                    return true
                }
                // SELECT switches game (back to WelcomeScreen)
                code == KeyEvent.KEYCODE_BUTTON_SELECT -> {
                    if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                        launcherController.emit(LauncherAction.SWITCH_GAME)
                    }
                    return true
                }
                // Confirm -> Compose DPAD_CENTER
                isConfirm || code == KeyEvent.KEYCODE_ENTER || code == KeyEvent.KEYCODE_NUMPAD_ENTER -> {
                    if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                        launcherAudio.playSfx(LauncherAudio.Sfx.CONFIRM)
                    }
                    val translated = KeyEvent(
                        event.downTime, event.eventTime, event.action,
                        KeyEvent.KEYCODE_DPAD_CENTER, event.repeatCount, event.metaState,
                        event.deviceId, event.scanCode, event.flags, event.source,
                    )
                    return super.dispatchKeyEvent(translated)
                }
                // Back -> Android Back dispatcher (closes dialogs, sub-screens, or returns to WelcomeScreen)
                isBack || code == KeyEvent.KEYCODE_ESCAPE -> {
                    if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                        onBackPressedDispatcher.onBackPressed()
                    }
                    return true
                }
            }
        }

        return super.dispatchKeyEvent(event)
    }

    private fun isGamepadKey(event: KeyEvent): Boolean {
        val c = event.keyCode
        if (KeyEvent.isGamepadButton(c) || c in KeyEvent.KEYCODE_BUTTON_1..KeyEvent.KEYCODE_BUTTON_16) return true
        val src = event.source
        val padSrc = (src and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ||
            (src and InputDevice.SOURCE_CLASS_JOYSTICK) != 0 ||
            (src and InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD ||
            (src and InputDevice.SOURCE_KEYBOARD) == InputDevice.SOURCE_KEYBOARD
        return padSrc && c in listOf(
            KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN,
            KeyEvent.KEYCODE_DPAD_LEFT, KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_DPAD_CENTER,
        )
    }
}

/**
 * The pages. [main]: on the bottom bar (Home, Graphics, Controls, Drivers, More: what a player looks for first);
 * the others open from the More page. [bt4] false: not shown for Budokai Tenkaichi 4 (its engine has no mods or
 * cheats pages). [info]: the line under the page's name on More.
 */
private enum class Dest(val route: String, val label: Int, val icon: ImageVector, val main: Boolean, val bt4: Boolean = true, val info: Int = 0) {
    HOME("home", R.string.nav_home, Icons.Rounded.Home, main = true),
    GRAPHICS("graphics", R.string.nav_graphics, Icons.Rounded.Tune, main = true),
    CONTROLS("controls", R.string.nav_controls, Icons.Rounded.SportsEsports, main = true),
    DRIVERS("drivers", R.string.nav_drivers, Icons.Rounded.DeveloperBoard, main = true),
    MORE("more", R.string.nav_more, Icons.Rounded.GridView, main = true),
    STUDIO("studio", R.string.nav_studio, Icons.Rounded.AutoAwesome, main = false, bt4 = true, info = R.string.more_studio),
    TEXTURES("textures", R.string.nav_textures, Icons.Rounded.Texture, main = false, info = R.string.more_textures),
    MODS("mods", R.string.nav_mods, Icons.Rounded.Extension, main = false, bt4 = true, info = R.string.more_mods),
    ACHIEVEMENTS("achievements", R.string.nav_achievements, Icons.Rounded.EmojiEvents, main = false, info = R.string.more_achievements),
    CHEATS("cheats", R.string.nav_cheats, Icons.Rounded.LockOpen, main = false, bt4 = false, info = R.string.more_cheats),
    SAVES("saves", R.string.nav_saves, Icons.Rounded.Save, main = false, info = R.string.more_saves),
    SETTINGS("settings", R.string.nav_settings, Icons.Rounded.Settings, main = false, info = R.string.more_settings),
    DEBUG("debug", R.string.nav_debug, Icons.Rounded.BugReport, main = false, info = R.string.more_debug),
}

@Composable
private fun DragonRageApp(vm: AppViewModel, onSwitchGame: () -> Unit, onReplayGuide: () -> Unit = {}) {
    // Budokai Tenkaichi 4 has no cheats page; BT3 and BTBR expose their isolated pages (Mods, Textures, Saves, Settings, etc.)
    val pages = Dest.entries.filter { vm.game == Game.BT3 || vm.game == Game.BTBR || it.bt4 }
    val nav = rememberNavController()
    val snackbar = remember { SnackbarHostState() }
    val busy by vm.busy.collectAsStateWithLifecycle()
    val ui by vm.uiState.collectAsStateWithLifecycle()
    val gpuName by vm.gpuName.collectAsStateWithLifecycle()

    LaunchedEffect(Unit) { vm.messages.collect { snackbar.showSnackbar(it) } }
    // files may have been changed from outside (file manager, adb) while the app was in the background
    LifecycleEventEffect(Lifecycle.Event.ON_RESUME) { vm.refreshAll(); vm.resumeUpdate(); vm.checkLastRun() }
    if (!ui.onboardingDone) {
        OnboardingWizardDialog(
            detectedGpu = gpuName,
            onSelectHardware = { snap -> vm.applyOnboardingHardware(snap) },
            onFinish = { vm.finishOnboarding() },
        )
    }
    UpdateDialog(vm)
    SelectStyleDialog(vm)
    LastRunDialog(vm)
    TexFailDialog(vm)

    GameShell(
        nav = nav,
        pages = pages,
        snackbar = snackbar,
        onSwitchGame = onSwitchGame,
        onQuickPlay = { vm.play() },
        topOfBar = { BusyBar(busy) },
    ) {
        composable(Dest.HOME.route) { HomeScreen(vm) }
        composable(Dest.GRAPHICS.route) { GraphicsScreen(vm) }
        composable(Dest.CONTROLS.route) { ControlsScreen(vm) }
        composable(Dest.DRIVERS.route) { DriversScreen(vm) }
        composable(Dest.MORE.route) { MoreScreen(pages) { nav.navigate(it.route) { launchSingleTop = true } } }
        composable(Dest.STUDIO.route) {
            val ctx = LocalContext.current
            CreationStudioScreen(
                vm = vm,
                onBack = { nav.popBackStack() },
                onSelectTargetGame = { target ->
                    if (target != vm.game) {
                        UiPrefs.get(ctx).setStudioGame(target)
                        onSwitchGame()
                    }
                },
                onReplayGuide = onReplayGuide,
            )
        }
        composable(Dest.TEXTURES.route) { TexturesScreen(vm) }
        composable(Dest.MODS.route) { ModsScreen(vm, onOpenStudio = { nav.navigate(Dest.STUDIO.route) { launchSingleTop = true } }) }
        composable(Dest.ACHIEVEMENTS.route) { AchievementsScreen(vm.game) }
        composable(Dest.CHEATS.route) { CheatsScreen(vm) }
        composable(Dest.SAVES.route) { SavesScreen(vm) }
        composable(Dest.SETTINGS.route) { SettingsScreen(vm) }
        composable(Dest.DEBUG.route) { DebugScreen(vm) }
    }
}

/**
 * Budokai Tenkaichi 2's pages (ui/screens/bt2), over their own Bt2ViewModel. Nothing here reads or writes BT3's or
 * BT4's folders or settings: what is set on these pages is BT2's alone (<root>/bt2/).
 */
@Composable
private fun Bt2App(bt2: Bt2ViewModel, onSwitchGame: () -> Unit) {
    val nav = rememberNavController()
    val snackbar = remember { SnackbarHostState() }

    LaunchedEffect(Unit) { bt2.messages.collect { snackbar.showSnackbar(it) } }
    // files may have been changed from outside (file manager, adb) while the app was in the background
    LifecycleEventEffect(Lifecycle.Event.ON_RESUME) { bt2.refresh() }

    val pages = Dest.entries.filter { it != Dest.STUDIO }
    GameShell(
        nav = nav,
        pages = pages,
        snackbar = snackbar,
        onSwitchGame = onSwitchGame,
        onQuickPlay = { bt2.play() },
    ) {
        composable(Dest.HOME.route) { Bt2HomeScreen(bt2) }
        composable(Dest.GRAPHICS.route) { Bt2GraphicsScreen(bt2) }
        composable(Dest.CONTROLS.route) { Bt2ControlsScreen(bt2) }
        composable(Dest.DRIVERS.route) { Bt2DriversScreen(bt2) }
        composable(Dest.MORE.route) { MoreScreen(pages) { nav.navigate(it.route) { launchSingleTop = true } } }
        composable(Dest.TEXTURES.route) { Bt2TexturesScreen(bt2) }
        composable(Dest.MODS.route) { Bt2ModsScreen() }
        composable(Dest.ACHIEVEMENTS.route) { AchievementsScreen(Game.BT2) }
        composable(Dest.CHEATS.route) { Bt2CheatsScreen(bt2) }
        composable(Dest.SAVES.route) { Bt2SavesScreen(bt2) }
        composable(Dest.SETTINGS.route) { Bt2SettingsScreen(bt2) }
        composable(Dest.DEBUG.route) { Bt2DebugScreen(bt2) }
    }
}

/**
 * The frame of a game's pages: the animated backdrop, the bar (or the rail on a wide screen) with the five main pages
 * and "switch game", physical gamepad tab/shortcut handling, minimalist hint bar, and the pages.
 */
@Composable
private fun GameShell(
    nav: androidx.navigation.NavHostController,
    pages: List<Dest>,
    snackbar: SnackbarHostState,
    onSwitchGame: () -> Unit,
    onQuickPlay: () -> Unit,
    topOfBar: @Composable () -> Unit = {},
    graph: androidx.navigation.NavGraphBuilder.() -> Unit,
) {
    val ctx = LocalContext.current
    val audio = remember { LauncherAudio.get(ctx) }
    val ctl = LocalLauncherController.current
    val ui = LocalLauncherUi.current
    val lang = ctx.resources.configuration.locales[0].language
    fun lt(en: String, pt: String, es: String) = when (lang) { "pt" -> pt; "es" -> es; else -> en }

    val entry by nav.currentBackStackEntryAsState()
    val current = entry?.destination?.route
    val wide = LocalConfiguration.current.screenWidthDp >= 600
    val mainPages = remember(pages) { pages.filter { it.main } }
    val lit = if (pages.any { !it.main && it.route == current }) Dest.MORE.route else current

    fun go(d: Dest) {
        audio.playSfx(LauncherAudio.Sfx.TAB)
        nav.navigate(d.route) {
            popUpTo(nav.graph.findStartDestination().id) { saveState = true }
            launchSingleTop = true
            restoreState = true
        }
    }

    // Listen for physical gamepad L1/R1 tab switches, START quick-play, and SELECT game switch
    LaunchedEffect(ctl, mainPages, current) {
        ctl.actions.collect { act ->
            when (act) {
                LauncherAction.PREV_TAB -> {
                    if (ctl.subTabHandler?.invoke(-1) != true) {
                        val idx = mainPages.indexOfFirst { it.route == lit }.coerceAtLeast(0)
                        go(mainPages[(idx + mainPages.size - 1) % mainPages.size])
                    }
                }
                LauncherAction.NEXT_TAB -> {
                    if (ctl.subTabHandler?.invoke(1) != true) {
                        val idx = mainPages.indexOfFirst { it.route == lit }.coerceAtLeast(0)
                        go(mainPages[(idx + 1) % mainPages.size])
                    }
                }
                LauncherAction.QUICK_PLAY -> {
                    if (current == Dest.HOME.route) {
                        audio.playSfx(LauncherAudio.Sfx.LAUNCH)
                        onQuickPlay()
                    } else {
                        go(Dest.HOME)
                    }
                }
                LauncherAction.SWITCH_GAME -> onSwitchGame()
                else -> Unit
            }
        }
    }

    val glyphs = glyphsFor(ctl.resolvedIconStyle(ui.iconStyle), ui.buttonLayout)
    val hints = remember(current, glyphs, ui.shoulderTabs, ui.startQuickPlay, lang) {
        buildList {
            if (ui.shoulderTabs) add("${glyphs.l1}/${glyphs.r1}" to lt("Tabs", "Abas", "Pestañas"))
            add(glyphs.confirm to lt("Select", "Selecionar", "Elegir"))
            add(glyphs.back to lt("Back", "Voltar", "Volver"))
            if (ui.startQuickPlay && current == Dest.HOME.route) {
                add(glyphs.start to lt("Play", "Jogar", "Jugar"))
            }
            add(glyphs.select to lt("Games", "Jogos", "Juegos"))
        }
    }

    val colors = MaterialTheme.colorScheme
    val studioFull = current == Dest.STUDIO.route
    Box(Modifier.fillMaxSize().background(colors.background)) {
        if (!studioFull) {
            GameBackdrop(Modifier.fillMaxSize(), animate = current == Dest.HOME.route)
        }
        Row(Modifier.fillMaxSize()) {
            if (wide && !studioFull) {
                NavigationRail(containerColor = colors.surfaceContainer.copy(alpha = 0.55f), modifier = Modifier.windowInsetsPadding(WindowInsets.safeDrawing)) {
                    Column(Modifier.verticalScroll(rememberScrollState())) {
                        mainPages.forEach { d ->
                            NavigationRailItem(
                                selected = lit == d.route,
                                onClick = { go(d) },
                                icon = { Icon(d.icon, null) },
                                label = { Text(stringResource(d.label)) },
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(14.dp)),
                            )
                        }
                        NavigationRailItem(
                            selected = false,
                            onClick = onSwitchGame,
                            icon = { Icon(Icons.Rounded.SwapHoriz, null) },
                            label = { Text(stringResource(R.string.nav_switch_game)) },
                            modifier = Modifier.gamepadFocusRing(RoundedCornerShape(14.dp)),
                        )
                    }
                }
            }
            Scaffold(
                containerColor = Color.Transparent,
                contentColor = colors.onBackground,
                snackbarHost = { SnackbarHost(snackbar) },
                bottomBar = {
                    if (!studioFull) {
                        Column {
                            topOfBar()
                            if (!wide) {
                                Surface(color = colors.surfaceContainer.copy(alpha = 0.94f)) {
                                    Row(
                                        Modifier.fillMaxWidth().horizontalScroll(rememberScrollState())
                                            .windowInsetsPadding(WindowInsets.navigationBars).padding(horizontal = 4.dp, vertical = 6.dp),
                                        horizontalArrangement = Arrangement.SpaceEvenly,
                                    ) {
                                        mainPages.forEach { d -> BarItem(d.icon, d.label, lit == d.route) { go(d) } }
                                        BarItem(Icons.Rounded.SwapHoriz, R.string.nav_switch_game, false, onSwitchGame)
                                    }
                                }
                            }
                        }
                    }
                },
            ) { pad ->
                Box(
                    Modifier.fillMaxSize().let { if (studioFull) it else it.padding(pad) },
                    contentAlignment = Alignment.TopCenter,
                ) {
                    NavHost(
                        nav, startDestination = Dest.HOME.route,
                        modifier = if (studioFull) Modifier.fillMaxSize() else Modifier.widthIn(max = 760.dp).fillMaxSize(),
                        builder = graph,
                    )
                    if (!studioFull) {
                        AchievementCornerOverlay(Modifier.align(Alignment.TopEnd))
                        GamepadHintBar(
                            hints = hints,
                            modifier = Modifier
                                .align(Alignment.BottomCenter)
                                .then(if (wide) Modifier.windowInsetsPadding(WindowInsets.navigationBars) else Modifier)
                                .padding(horizontal = 12.dp, vertical = 8.dp),
                        )
                    }
                }
            }
        }
    }
}

/** More: the pages that are not on the bar, one under the other (Textures, Mods, Cheats, Saves, Settings, Debug). */
@Composable
private fun MoreScreen(pages: List<Dest>, open: (Dest) -> Unit) {
    val colors = MaterialTheme.colorScheme
    val accents = listOf(
        colors.primary, colors.secondary, colors.tertiary,
        com.dfdx047.dragonrage.ui.theme.Dbz.ShenronGreen,
        com.dfdx047.dragonrage.ui.theme.Dbz.KiBlue, colors.outline,
    )
    Column(
        Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 16.dp).padding(bottom = 24.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        ScreenTitle(stringResource(R.string.nav_more), stringResource(R.string.more_sub))
        pages.filter { !it.main }.forEachIndexed { i, d ->
            PageTile(
                d.icon, stringResource(d.label), if (d.info != 0) stringResource(d.info) else "",
                accents[i % accents.size], Modifier.fillMaxWidth(),
            ) { open(d) }
        }
    }
}

/** One page of the bottom bar: its icon in a pill that lights when it is the page shown, and its name. */
@Composable
private fun BarItem(icon: ImageVector, label: Int, selected: Boolean, onClick: () -> Unit) {
    val colors = MaterialTheme.colorScheme
    Column(
        Modifier
            .width(72.dp)
            .clip(RoundedCornerShape(14.dp))
            .gamepadFocusRing(RoundedCornerShape(14.dp))
            .clickable(onClick = onClick)
            .padding(vertical = 4.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Box(
            Modifier.clip(MaterialTheme.shapes.small)
                .background(if (selected) colors.primary.copy(alpha = 0.22f) else Color.Transparent)
                .padding(horizontal = 16.dp, vertical = 4.dp),
        ) {
            Icon(icon, null, tint = if (selected) colors.primary else colors.onSurfaceVariant, modifier = Modifier.size(24.dp))
        }
        Text(
            stringResource(label), maxLines = 1, overflow = TextOverflow.Ellipsis,
            style = MaterialTheme.typography.labelSmall, color = if (selected) colors.primary else colors.onSurfaceVariant,
        )
    }
}

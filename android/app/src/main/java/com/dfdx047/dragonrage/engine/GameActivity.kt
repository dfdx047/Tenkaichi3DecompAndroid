package com.dfdx047.dragonrage.engine

import android.content.Intent
import android.hardware.input.InputManager
import android.net.wifi.WifiManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.Process
import android.os.SystemClock
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.ViewGroup
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Button
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Slider
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.platform.ViewCompositionStrategy
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.setViewTreeLifecycleOwner
import androidx.lifecycle.setViewTreeViewModelStoreOwner
import androidx.savedstate.setViewTreeSavedStateRegistryOwner
import com.dfdx047.dragonrage.MainActivity
import com.dfdx047.dragonrage.R
import com.dfdx047.dragonrage.data.ActivityLog
import com.dfdx047.dragonrage.data.EngineSettings
import com.dfdx047.dragonrage.data.GamePaths
import com.dfdx047.dragonrage.data.LauncherButtonLayout
import com.dfdx047.dragonrage.data.Renderer
import com.dfdx047.dragonrage.data.GpuDriver
import com.dfdx047.dragonrage.data.GpuDrivers
import com.dfdx047.dragonrage.data.UiPrefs
import com.dfdx047.dragonrage.touch.PadSkin
import com.dfdx047.dragonrage.touch.TouchConfig
import com.dfdx047.dragonrage.touch.TouchMode
import com.dfdx047.dragonrage.touch.TouchListener
import com.dfdx047.dragonrage.touch.TouchSurface
import com.dfdx047.dragonrage.touch.createTouchSurface
import com.dfdx047.dragonrage.touch.view
import com.dfdx047.dragonrage.touch.TouchStore
import com.dfdx047.dragonrage.ui.components.LauncherAction
import com.dfdx047.dragonrage.ui.components.LauncherController
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import kotlin.math.roundToInt
import kotlinx.coroutines.delay
import java.io.File
import kotlin.math.abs
import org.libsdl.app.SDLActivity
import org.libsdl.app.SDLControllerManager

/**
 * The game itself: SDL's activity, which loads libSDL3.so and libmain.so (the engine's loader,
 * src/main/cpp/loader.c) and calls SDL_main with the arguments below. It runs in a process of its own (":game" in
 * the manifest): the engine needs fixed addresses below 4 GB, which a fresh process has free, and when the game ends
 * its process goes with it and the launcher stays as it was.
 *
 * Over the game's surface: the on-screen controller ([TouchSurface]: the game-specific layout or the classic one), which feeds player 1's pad through
 * [TouchBridge] and steps aside while the engine's own window (settings, online) is open.
 */
open class GameActivity : SDLActivity() {
    private external fun nativeSetOnlineBackground(paused: Boolean)
    private external fun nativePrepareQuit()
    private var wifiLock: WifiManager.WifiLock? = null
    protected lateinit var paths: GamePaths
    private lateinit var store: TouchStore
    private var pad: TouchSurface? = null
    private val handler = Handler(Looper.getMainLooper())
    private var menu: GameMenu? = null
    private var touchOptionsView: ComposeView? = null
    private val touchOptionsOwner by lazy { OverlayLifecycleOwner() }
    private var achievementToastView: ComposeView? = null
    private val achievementToastOwner by lazy { OverlayLifecycleOwner() }
    private val perfOverlay by lazy { UnifiedPerfOverlay(this, padGame) { readPerfFpsSample() } }
    private val comboHeldByDevice = HashMap<Int, Int>() // START (1) and SELECT (2) held per controller deviceId
    private var touchHiddenByHotkey = false
    private var speedBeforeFast = 100 // what the fast-forward hotkey goes back to (onToggleFastHotkey)
    private var speedByHotkey = 0 // what the hotkey set last (the engine writes its settings file later: gameSpeedNow)
    private var lastQuitHotkeyMs = 0L
    @Volatile private var cachedHotkeys: Map<String, Int>? = null
    private val quitting = java.util.concurrent.atomic.AtomicBoolean(false)
    @Volatile private var launchedFromStudio = false
    @Volatile private var launchedStudioTab = "CHARACTER"
    @Volatile private var launchedStudioSlug = ""

    /** Auto touch/gamepad input controller for the in-game side drawer across BT3, BT4, and BT2. */
    val overlayController = LauncherController()
    private var drawerAxisKey = 0
    private var drawerRepeat: Runnable? = null

    /** True while the compact in-game side drawer (GameMenu, Bt2Menu) or Compose modal is visible. */
    open fun isSideDrawerShown(): Boolean = menu?.isShown == true || touchOptionsView != null

    private fun stopDrawerAxisRepeat() {
        drawerAxisKey = 0
        drawerRepeat?.let { handler.removeCallbacks(it) }
        drawerRepeat = null
    }

    private fun sendDrawerSyntheticDpad(keyCode: Int) {
        val now = SystemClock.uptimeMillis()
        super.dispatchKeyEvent(KeyEvent(now, now, KeyEvent.ACTION_DOWN, keyCode, 0, 0, -1, 0, 0, InputDevice.SOURCE_GAMEPAD))
        super.dispatchKeyEvent(KeyEvent(now, now, KeyEvent.ACTION_UP, keyCode, 0, 0, -1, 0, 0, InputDevice.SOURCE_GAMEPAD))
    }

    /** Restores Android view focus back to SDL's surface so physical gamepad keys & axes always reach the engine. */
    fun restoreSurfaceFocus() {
        val surface = mSurface ?: return
        surface.isFocusable = true
        surface.isFocusableInTouchMode = true
        surface.requestFocus()
        surface.post {
            if (menu?.isShown != true && !overlayOpen) surface.requestFocus()
        }
    }

    /** Called whenever an in-game overlay drawer or dialog closes. */
    fun onOverlayClosed() {
        stopDrawerAxisRepeat()
        cachedHotkeys = null
        comboHeldByDevice.clear()
        restoreSurfaceFocus()
    }

    /** Clears held combo/hotkey buttons in SDL so a consumed key-down can never leave a button stuck down. */
    protected fun releaseButtonsInSdl(deviceId: Int, vararg keyCodes: Int) {
        if (deviceId < 0 || !SDLControllerManager.isDeviceSDLJoystick(deviceId)) return
        for (kc in keyCodes) {
            runCatching { SDLControllerManager.onNativePadUp(deviceId, kc, 0) }
        }
    }

    /** Which game this screen runs (the menu's look and pages). */
    protected open val game: com.dfdx047.dragonrage.data.Game get() = com.dfdx047.dragonrage.data.Game.BT3

    /** The on-screen controller's look (PadTheme): the game's (Bt2GameActivity: BT2's, its menu staying apart). */
    protected open val padGame: com.dfdx047.dragonrage.data.Game get() = game

    /** A menu of the activity's own is over the game (Bt2GameActivity's): the controller steps aside as for the engine's. */
    protected var overlayOpen = false

    private val watchMenu = object : Runnable {
        override fun run() {
            pad?.suppressed = touchHiddenByHotkey || overlayOpen || TouchBridge.menuOpen() || menu?.isShown == true
            val teamSz = TouchBridge.playerTeamSize()
            if (teamSz >= 0) {
                pad?.inMenus = (teamSz == 0)
            }
            handler.postDelayed(this, 100)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        activeInstance = java.lang.ref.WeakReference(this)
        paths = gamePaths().also { it.ensure() }
        prepareEngine()
        requestedOrientation = orientationFlag()
        store = TouchStore(touchFolder())
        super.onCreate(savedInstanceState)
        runCatching { window.addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) }
        // SDL could not load the engine (loadLibraries below): it stopped before making its surface and shows a dialog
        // with the reason. Without a surface setWindowStyle threw a NullPointerException and the dialog never showed
        // (Bt4Activity on an Infinix X692, Android 10, 1.0.0).
        if (mBrokenLibraries) return
        hideBars()
        addTouchPad()
        if (sustained) { // (Settings: steady clocks the phone can hold, where it supports them)
            runCatching {
                val pm = getSystemService(POWER_SERVICE) as android.os.PowerManager
                if (pm.isSustainedPerformanceModeSupported) window.setSustainedPerformanceMode(true)
                android.util.Log.i("bt3", "sustained performance mode: ${pm.isSustainedPerformanceModeSupported}")
            }
        }
        // A refresh rate for Smooth motion (interp) or ZeroFG: real 60 Hz when ZeroFG is off (60 FPS target),
        // or maximum supported panel Hz when ZeroFG is active.
        if (usesGameMenu()) {
            runCatching {
                val esNow = EngineSettings(paths.settings)
                val zfg = esNow.get(EngineSettings.ZERO_FG, 0)
                val interp = esNow.get(EngineSettings.INTERP, 0)
                val rate = pictureRate(interp, zfg)
                applyPreferredRefreshRate(rate, zfg >= 2)
            }
        }
        // Phase 7: RetroAchievements in-game corner unlock banner + chime SFX
        handler.postDelayed({
            if (!isFinishing && !isDestroyed) {
                val ra = com.dfdx047.dragonrage.data.RetroAchievements.get(this)
                val unlocked = ra.unlock(game, when (game) {
                    com.dfdx047.dragonrage.data.Game.BT2 -> 201
                    com.dfdx047.dragonrage.data.Game.BT3 -> 301
                    com.dfdx047.dragonrage.data.Game.BT4 -> 401
                    com.dfdx047.dragonrage.data.Game.BTBR -> 501
                }, playSound = true)
                if (unlocked != null) showInGameAchievementToast(unlocked)
            }
        }, 5500)
    }

    /** Displays an animated golden RetroAchievements corner banner 100% in Jetpack Compose. */
    fun showInGameAchievementToast(a: com.dfdx047.dragonrage.data.Achievement) {
        handler.post {
            val root = mLayout ?: (window?.decorView as? ViewGroup) ?: return@post
            achievementToastView?.let { old -> runCatching { (old.parent as? ViewGroup)?.removeView(old) } }
            // Compose asks the window's root for the lifecycle, not this view: without it on the decor view, an achievement
            // unlocked before any menu had been opened closed the game.
            window.decorView.apply {
                setViewTreeLifecycleOwner(achievementToastOwner)
                setViewTreeSavedStateRegistryOwner(achievementToastOwner)
                setViewTreeViewModelStoreOwner(achievementToastOwner)
            }
            val cv = ComposeView(this).apply {
                setViewTreeLifecycleOwner(achievementToastOwner)
                setViewTreeSavedStateRegistryOwner(achievementToastOwner)
                setViewTreeViewModelStoreOwner(achievementToastOwner)
                setViewCompositionStrategy(ViewCompositionStrategy.DisposeOnDetachedFromWindow)
                isClickable = false
                isFocusable = false
                setContent {
                    var visible by remember { mutableStateOf(false) }
                    LaunchedEffect(Unit) {
                        visible = true
                        delay(4500L)
                        visible = false
                        delay(340L)
                        runCatching { (this@apply.parent as? ViewGroup)?.removeView(this@apply) }
                        if (achievementToastView === this@apply) achievementToastView = null
                    }
                    Box(
                        modifier = Modifier
                            .fillMaxSize()
                            .safeDrawingPadding()
                            .padding(14.dp),
                        contentAlignment = Alignment.TopEnd,
                    ) {
                        AnimatedVisibility(
                            visible = visible,
                            enter = slideInHorizontally(initialOffsetX = { it }) + fadeIn(),
                            exit = slideOutHorizontally(targetOffsetX = { it }) + fadeOut(),
                        ) {
                            Surface(
                                shape = RoundedCornerShape(14.dp),
                                color = Color(0xF2161A2E),
                                border = BorderStroke(1.8.dp, Color(0xFFFFD54F)),
                                shadowElevation = 12.dp,
                                modifier = Modifier.widthIn(max = 310.dp),
                            ) {
                                Column(
                                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 10.dp),
                                    verticalArrangement = Arrangement.spacedBy(2.dp),
                                ) {
                                    Text(
                                        text = "★ CONQUISTA DESBLOQUEADA · +${a.points} PTS",
                                        color = Color(0xFFFFD54F),
                                        fontSize = 10.sp,
                                        fontWeight = FontWeight.ExtraBold,
                                    )
                                    Text(
                                        text = a.title,
                                        color = Color.White,
                                        fontSize = 13.sp,
                                        fontWeight = FontWeight.Bold,
                                    )
                                    Text(
                                        text = a.description,
                                        color = Color(0xFFD0D6E8),
                                        fontSize = 11.sp,
                                    )
                                }
                            }
                        }
                    }
                }
            }
            achievementToastView = cv
            root.addView(cv, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
            cv.bringToFront()
        }
    }

    /** The pictures a second BT3 and BT4 show: Smooth motion 60/120/240 (interp 1..3), ZeroFG 2x..4x of 30 (they
     *  exclude each other), 30 with neither (gs_draw.c interp_steps). */
    fun pictureRate(interp: Int, zeroFg: Int): Int =
        if (zeroFg >= 2) 30 * zeroFg.coerceAtMost(4) else if (interp > 0) 30 shl interp.coerceAtMost(3) else 30

    /** Switches display refresh rate live when Smooth motion or ZeroFG is toggled (BT2: 60 for either). */
    fun applyPreferredRefreshRate(wantHighHz: Boolean) = applyPreferredRefreshRate(if (wantHighHz) 60 else 0, zeroFgActive = false)

    /** Real panel refresh rate control (GT3 Revisited):
     *  - When [zeroFgActive] is false and target is <= 60 FPS: request a true ~60 Hz display mode (avoiding 120/144 Hz
     *    power waste & uneven pacing on high-refresh phones).
     *  - When [zeroFgActive] is true (or [fps] > 60): request the highest supported refresh rate (or highest whole multiple). */
    fun applyPreferredRefreshRate(fps: Int, zeroFgActive: Boolean = false) {
        runCatching {
            val disp = if (Build.VERSION.SDK_INT >= 30) display else @Suppress("DEPRECATION") windowManager.defaultDisplay
            val cur = disp?.mode
            val modes = disp?.supportedModes
                ?.filter { cur == null || (it.physicalWidth == cur.physicalWidth && it.physicalHeight == cur.physicalHeight) }
                .orEmpty()
            if (modes.isEmpty()) return@runCatching
            fun whole(hz: Float, target: Int): Boolean {
                val k = hz / target
                return k >= 0.98f && kotlin.math.abs(k - kotlin.math.round(k)) < 0.02f
            }
            val best = if (zeroFgActive || fps > 60) {
                val target = fps.coerceAtLeast(60)
                modes.filter { whole(it.refreshRate, target) }.maxByOrNull { it.refreshRate }
                    ?: modes.maxByOrNull { it.refreshRate }
            } else {
                // Target <= 60 FPS with ZeroFG OFF -> lock panel to real 60 Hz when available
                modes.filter { it.refreshRate in 58.0f..62.5f }.minByOrNull { kotlin.math.abs(it.refreshRate - 60.0f) }
                    ?: modes.filter { whole(it.refreshRate, 60) }.minByOrNull { it.refreshRate }
            }
            if (best != null && window.attributes.preferredDisplayModeId != best.modeId) {
                window.attributes = window.attributes.also {
                    it.preferredDisplayModeId = best.modeId
                    it.preferredRefreshRate = best.refreshRate
                }
                android.util.Log.i(
                    "bt3",
                    "display: target ${fps}fps (zeroFg=$zeroFgActive) -> mode ${best.modeId} at ${best.refreshRate} Hz " +
                        "(was ${cur?.refreshRate} Hz; modes ${modes.joinToString { it.refreshRate.toInt().toString() }})"
                )
            }
        }
    }

    /** Where the on-screen controller's layout is kept (Bt2GameActivity keeps BT2's apart). */
    protected open fun touchFolder(): File = paths.root

    /** The custom GPU driver chosen for THIS game alone, or null for the system's (Bt2GameActivity has BT2's own choice). */
    protected open fun gpuDriver(): GpuDriver? = runCatching { GpuDrivers(this, contentResolver).selected(paths) }.getOrNull()

    /** Dedicated internal-storage writable directory for adrenotools unique libvulkan.so loading (never on noexec /sdcard). */
    protected fun prepareAdrenoTmpDir(): File {
        val dir = File(codeCacheDir, "adreno_tmp_${game.id}")
        runCatching {
            if (dir.exists()) dir.listFiles()?.forEach { it.deleteRecursively() }
            dir.mkdirs()
        }
        return dir
    }

    /** Dedicated internal-storage Mesa shader cache directory isolated per custom driver id. */
    protected fun prepareMesaCacheDir(driver: GpuDriver?): File? {
        if (driver == null) return null
        val dir = File(cacheDir, "mesa_cache/${driver.id}")
        runCatching { dir.mkdirs() }
        return dir
    }

    /** Whether the touch menu (GameMenu, on BT3's settings file) is this game's: BT2 has a menu and settings of its own. */
    protected open fun usesGameMenu(): Boolean = true

    /** What the engine needs in place before it starts (Bt2GameActivity has its own). */
    protected open fun prepareEngine() {
        // the renderer for this start (Vulkan, or OpenGL ES for Mali when automatic): written before the engine reads it
        runCatching {
            val es = EngineSettings(paths.settings)
            Renderer.apply(es, paths, hasCustomDriver = gpuDriver() != null)
            // Auto-optimize on first run if no GPU tier has been applied yet
            if (es.get(EngineSettings.GPU_TIER, -1) == -1) {
                val gpu = runCatching { Renderer.gpuName(paths) }.getOrDefault("")
                com.dfdx047.dragonrage.data.GpuProfiles.profile(gpu)?.let {
                    com.dfdx047.dragonrage.data.GpuProfiles.apply(it, es)
                }
            }
            // Synchronize launcher language (Android per-app LocaleManager / system locale) to ALL native engines
            // before startup so the very first frame (including Direct Boot to Online) matches EN / PT-BR / ES.
            val appLangTag = if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.TIRAMISU) {
                val lm = getSystemService(android.app.LocaleManager::class.java)
                val appLocales = lm?.applicationLocales
                if (appLocales != null && !appLocales.isEmpty) appLocales[0].language
                else resources.configuration.locales[0].language
            } else {
                resources.configuration.locales[0].language
            }
            val lang = when (appLangTag) { "pt" -> 1; "es" -> 2; else -> 0 }
            val langCode = when (lang) { 1 -> "pt"; 2 -> "es"; else -> "en" }
            val isBt4 = game == com.dfdx047.dragonrage.data.Game.BT4
            // BT3/BTBR disc UI only ships "en" and "es" catalogs; setting "pt" triggers the ENGLISH/ESPAÑOL boot prompt.
            // Online menus & Tag Team use dr_lang / tbo_lang / tag_lang / online_lang + tbo_strings_active.txt (100% PT-BR).
            val menuLangCode = when (lang) { 1 -> if (isBt4) "pt-BR" else "en"; 2 -> "es"; else -> "en" }
            val tboLangVal = if (isBt4) lang + 1 else lang // BT4: 1=en,2=pt,3=es; BT3/BTBR: 0=en,1=pt,2=es
            val tagLangVal = lang + 1 // 1=en, 2=pt, 3=es
            es.setAll(mapOf(
                EngineSettings.LANG to lang,
                "tbo_lang" to tboLangVal,
                "tag_lang" to tagLangVal,
            ))
            es.setText("menu_lang", menuLangCode)
            es.setText("online_lang", langCode)
            // Export Android active-locale strings.xml Online/TBO catalog so native engines use XML as Single Source of Truth.
            com.dfdx047.dragonrage.data.OnlineStringCatalog.writeActiveCatalog(this, paths.root)
            orientation = es.get(EngineSettings.ORIENTATION, 0)
            sustained = es.get(EngineSettings.SUSTAINED, 0) != 0
            // Direct boot to Online (Dragon Net / TBO) one-shot env flag from Launcher
            val bootOnline = intent?.getBooleanExtra(EXTRA_BOOT_ONLINE, false) == true
            runCatching {
                if (bootOnline) {
                    android.system.Os.setenv("BT3_TBO", "1", true)
                    android.util.Log.i("bt3", "direct online boot requested for ${game.id} (BT3_TBO=1)")
                } else {
                    android.system.Os.unsetenv("BT3_TBO")
                }
            }
            // Always clear stale Creation Studio test env vars before checking one-shot launch request
            runCatching {
                android.system.Os.unsetenv("BT3_STUDIO_ACTIVE")
                android.system.Os.unsetenv("BT3_STUDIO_CHAR")
                android.system.Os.unsetenv("BT3_STUDIO_STAGE")
                android.system.Os.unsetenv("BT3_STUDIO_DUMMY")
                android.system.Os.unsetenv("BT3_STUDIO_INF_KI")
            }
            val testReq = File(paths.root, "studio_test_request.txt")
            if (testReq.isFile) {
                val kv = com.dfdx047.dragonrage.data.AddonManager.readKeyValues(testReq)
                if (kv["active"] == "1") {
                    launchedFromStudio = true
                    launchedStudioTab = kv["tab"]?.takeIf { it.isNotBlank() } ?: if (!kv["stage_id"].isNullOrBlank()) "STAGE" else "CHARACTER"
                    launchedStudioSlug = kv["slug"]?.takeIf { it.isNotBlank() }
                        ?: if (launchedStudioTab == "STAGE") kv["stage_id"].orEmpty() else kv["char_id"].orEmpty()
                    android.system.Os.setenv("BT3_STUDIO_ACTIVE", "1", true)
                    kv["char_id"]?.takeIf { it.isNotBlank() }?.let { android.system.Os.setenv("BT3_STUDIO_CHAR", it, true) }
                    kv["stage_id"]?.takeIf { it.isNotBlank() }?.let { android.system.Os.setenv("BT3_STUDIO_STAGE", it, true) }
                    kv["dummy_mode"]?.let { android.system.Os.setenv("BT3_STUDIO_DUMMY", it, true) }
                    kv["infinite_ki"]?.let { android.system.Os.setenv("BT3_STUDIO_INF_KI", it, true) }
                    android.util.Log.i("bt3", "studio test launch: tab=$launchedStudioTab slug=$launchedStudioSlug char=${kv["char_id"]} stage=${kv["stage_id"]} dummy=${kv["dummy_mode"]} infKi=${kv["infinite_ki"]}")
                }
                testReq.delete()
            }
        }
        installDataList()
    }

    /**
     * The system's bars go before the game's surface is made. SDL shows them at the start and hides them only when
     * the engine makes its window, by when the surface exists without the room of the navigation bar (the RP5:
     * 1920 x 972); in some starts the surface stayed at that size for the whole run and the system stretched the
     * picture to the screen (16:9 with bars at the sides, everything 11% taller). The same flags as SDL's own
     * fullscreen, so its state (it hides them again after a swipe) agrees.
     */
    @Suppress("DEPRECATION")
    private fun hideBars() {
        window.decorView.systemUiVisibility = android.view.View.SYSTEM_UI_FLAG_FULLSCREEN or
            android.view.View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or
            android.view.View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or
            android.view.View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or
            android.view.View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION or
            android.view.View.SYSTEM_UI_FLAG_LAYOUT_STABLE
        window.addFlags(android.view.WindowManager.LayoutParams.FLAG_FULLSCREEN)
        window.clearFlags(android.view.WindowManager.LayoutParams.FLAG_FORCE_NOT_FULLSCREEN)
        setWindowStyle(true)
        // The same by the current API (Android 11 and later: the flags above are only a hint there, and Android 15 and 16 keep the bars
        // when the screen is made edge to edge), and again whenever the bars come back.
        runCatching {
            androidx.core.view.WindowCompat.getInsetsController(window, window.decorView).apply {
                hide(androidx.core.view.WindowInsetsCompat.Type.systemBars())
                systemBarsBehavior = androidx.core.view.WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        }
        window.decorView.setOnSystemUiVisibilityChangeListener { visibility ->
            if (visibility and android.view.View.SYSTEM_UI_FLAG_FULLSCREEN == 0) {
                handler.removeCallbacks(rehideBars)
                handler.postDelayed(rehideBars, 1200)
            }
        }
    }

    /**
     * The system's bars are hidden again (they came back after a swipe, a notification, another app or the keyboard): the status bar over
     * the top of the screen takes the touches of the controller's buttons that sit under it (SELECT, pause, options, the layout switch),
     * which then do nothing.
     */
    private val rehideBars = Runnable { hideBars() }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) {
            hideBars()
            if (menu?.isShown != true && !overlayOpen) restoreSurfaceFocus()
            handler.removeCallbacks(rehideBars)
            handler.postDelayed(rehideBars, 600) // (once more: some devices show them again as the window gets its focus)
        }
    }

    /** The player's choice (launcher, Settings): 0 landscape, 1 portrait, 2 as the device is held. */
    protected var orientation = 0
    private var sustained = false

    private fun orientationFlag(): Int = when (orientation) {
        1 -> android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT
        2 -> android.content.pm.ActivityInfo.SCREEN_ORIENTATION_FULL_USER
        else -> android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
    }

    /** SDL picks an orientation from the window's size when it is made; the player's choice wins over it. */
    override fun setOrientationBis(w: Int, h: Int, resizable: Boolean, hint: String?) {
        requestedOrientation = orientationFlag()
    }

    private fun addTouchPad() {
        val layout = SDLActivity.getContentView() as? ViewGroup ?: return
        val view = createTouchSurface(this, store.load(), game = padGame)
        view.tapWhenOff = game == com.dfdx047.dragonrage.data.Game.BT3 ||
            game == com.dfdx047.dragonrage.data.Game.BT4 ||
            game == com.dfdx047.dragonrage.data.Game.BTBR
        view.listener = object : TouchListener {
            override fun onPad(buttons: Int, lx: Int, ly: Int, rx: Int, ry: Int) = TouchBridge.setPad(buttons, lx, ly, rx, ry)

            override fun onMenu() {
                overlayController.onTouchInput()
                onPadMenu()
            }

            override fun onOptions() = showOptions()

            override fun onConfigChanged(config: TouchConfig) = store.save(config)

            override fun onEditDone() {
                view.editing = false
                restoreSurfaceFocus()
            }
        }
        layout.addView(view.view, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        pad = view
        if (stickPadConnected()) padUsed() // (a handheld's own controller, or one paired before the game: no touch pad to start with)
        if (usesGameMenu()) menu = GameMenu(this, game, { EngineSettings(paths.settings) }, object : GameMenu.Actions {
            override fun resumed() {
                pad?.suppressed = TouchBridge.menuOpen()
                onOverlayClosed()
            }

            override fun quit() = quitToApp()

            override fun editTouchLayout() {
                pad?.editing = true
            }

            override fun touchOptions() = showOptions()

            override fun padButtons() = MenuBridge.action(MenuBridge.ACTION_PAD_BUTTONS)
        })
    }

    /**
     * Back / MENU / START + SELECT controls exclusively the Jetpack Compose side drawer (GameMenu) and Compose modals.
     * Never falls back to legacy PC ImGui windows.
     */
    private fun toggleMenu() {
        val m = menu
        when {
            touchOptionsView != null -> closeTouchOptions()
            pad?.editing == true -> {
                pad?.editing = false
                restoreSurfaceFocus()
            }
            m?.isShown == true -> m.close()
            else -> {
                TouchBridge.setPad(0, 128, 128, 128, 128)
                val layout = SDLActivity.getContentView() as? ViewGroup
                if (m != null && layout != null && m.show(layout)) {
                    pad?.suppressed = true
                }
            }
        }
    }

    /** The engine asks for the menu (Budokai Tenkaichi 4: START + SELECT; from its own thread). */
    @Suppress("unused")
    fun openGameMenu() {
        runOnUiThread { if (menu?.isShown != true) toggleMenu() }
    }

    /** The controller's menu button: the touch menu, as the back key opens it (Bt2GameActivity has its own). */
    protected open fun onPadMenu() = toggleMenu()

    /** The back key, before it goes to the engine: true when it was handled here (Bt2GameActivity's menu). */
    protected open fun onBackKey(event: KeyEvent): Boolean = false

    /** Reads live FPS & speed percentage for [UnifiedPerfOverlay] (overridden by Bt2GameActivity for BT2). */
    protected open fun readPerfFpsSample(): UnifiedPerfOverlay.FpsSample? {
        val fps10 = MenuBridge.get("perf_fps10", 0)
        val spd = MenuBridge.get("perf_spd", 0)
        return if (fps10 > 0) UnifiedPerfOverlay.FpsSample(fps10 / 10.0, spd) else null
    }

    /** Refreshes the unified customizable performance/FPS overlay from global [com.dfdx047.dragonrage.data.PerfMeterPrefs]. */
    open fun refreshPerfOverlay() {
        val layout = SDLActivity.getContentView() as? ViewGroup ?: return
        perfOverlay.refresh(layout)
    }

    override fun onResume() {
        super.onResume()
        hideBars()
        refreshPerfOverlay()
        runCatching { nativeSetOnlineBackground(false) }
        runCatching {
            val lock = wifiLock ?: run {
                val wifi = getSystemService(WIFI_SERVICE) as WifiManager
                val mode = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
                    WifiManager.WIFI_MODE_FULL_LOW_LATENCY
                } else {
                    WifiManager.WIFI_MODE_FULL_HIGH_PERF
                }
                wifi.createWifiLock(mode, "DragonRage:GameActivity").apply {
                    setReferenceCounted(false)
                    wifiLock = this
                }
            }
            if (!lock.isHeld) lock.acquire()
        }
        pad?.let { it.config = store.load() }
        cachedHotkeys = null
        comboHeldByDevice.clear()
        if (menu?.isShown != true && !overlayOpen) restoreSurfaceFocus()
        handler.post(watchMenu)
        runCatching {
            SDLControllerManager.pollInputDevices()
            (getSystemService(INPUT_SERVICE) as InputManager).registerInputDeviceListener(devices, handler)
        }
    }


    override fun pauseNativeThread() {
        // When exiting to launcher/Studio, skip SDL's blocking nativePause() (Android_PauseSem) so
        // the Android UI main thread can never deadlock against a paused/busy SDL/Vulkan/audio thread.
        if (quitting.get()) return
        super.pauseNativeThread()
    }

    override fun onPause() {
        perfOverlay.hide()
        stopDrawerAxisRepeat()
        if (!quitting.get()) {
            runCatching { nativeSetOnlineBackground(true) }
        }
        runCatching { wifiLock?.let { if (it.isHeld) it.release() } }
        runCatching { (getSystemService(INPUT_SERVICE) as InputManager).unregisterInputDeviceListener(devices) }
        handler.removeCallbacks(watchMenu)
        TouchBridge.setPad(0, 128, 128, 128, 128)
        super.onPause()
    }

    override fun onDestroy() {
        if (activeInstance?.get() === this) activeInstance = null
        runCatching { wifiLock?.let { if (it.isHeld) it.release() } }
        super.onDestroy()
    }

    /** Opens the on-screen touch layout editor (used by GameMenu and Bt2Menu). */
    protected fun startEditTouchLayout() {
        pad?.editing = true
    }

    private fun closeTouchOptions() {
        val v = touchOptionsView ?: return
        touchOptionsView = null
        overlayOpen = false
        runCatching { (v.parent as? ViewGroup)?.removeView(v) }
        onOverlayClosed()
    }

    /** Touch controller quick menu 100% in Jetpack Compose (touch & gamepad navigable). */
    protected fun showOptions() {
        val view = pad ?: return
        val parent = SDLActivity.getContentView() as? ViewGroup ?: return
        if (touchOptionsView != null) {
            closeTouchOptions()
            return
        }
        overlayOpen = true
        TouchBridge.setPad(0, 128, 128, 128, 128)
        touchOptionsView = attachOverlayComposeView(this, parent, touchOptionsOwner, padGame) {
            val scheme = MaterialTheme.colorScheme
            var cfg by remember { mutableStateOf(view.config) }
            var opacity by remember { mutableIntStateOf(cfg.opacity.coerceIn(10, 100)) }

            LaunchedEffect(Unit) {
                overlayController.actions.collect { act ->
                    if (act == LauncherAction.BACK) closeTouchOptions()
                }
            }

            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .background(Color.Black.copy(alpha = 0.62f))
                    .clickable(onClick = ::closeTouchOptions),
                contentAlignment = Alignment.Center,
            ) {
                Surface(
                    modifier = Modifier
                        .padding(16.dp)
                        .widthIn(min = 300.dp, max = 440.dp)
                        .clickable(enabled = false, onClick = {}),
                    shape = RoundedCornerShape(18.dp),
                    color = scheme.surface,
                    border = BorderStroke(1.2.dp, scheme.primary.copy(alpha = 0.55f)),
                    shadowElevation = 12.dp,
                ) {
                    Column(
                        modifier = Modifier.padding(16.dp),
                        verticalArrangement = Arrangement.spacedBy(12.dp),
                    ) {
                        Text(
                            text = getString(R.string.touch_controls),
                            style = MaterialTheme.typography.titleMedium,
                            fontWeight = FontWeight.Bold,
                            color = scheme.onSurface,
                        )
                        Text(
                            text = getString(R.string.touch_skin),
                            fontSize = 12.sp,
                            fontWeight = FontWeight.SemiBold,
                            color = scheme.onSurfaceVariant,
                        )
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.spacedBy(8.dp),
                        ) {
                            PadSkin.entries.forEach { s ->
                                val selected = cfg.skin == s
                                Surface(
                                    onClick = {
                                        cfg = cfg.copy(skin = s)
                                        view.config = cfg
                                        store.save(cfg)
                                    },
                                    modifier = Modifier.weight(1f).gamepadFocusRing(RoundedCornerShape(10.dp)),
                                    shape = RoundedCornerShape(10.dp),
                                    color = if (selected) scheme.primary else scheme.surfaceVariant,
                                    border = BorderStroke(1.dp, if (selected) scheme.primary else scheme.outlineVariant),
                                ) {
                                    Box(
                                        modifier = Modifier.padding(vertical = 8.dp),
                                        contentAlignment = Alignment.Center,
                                    ) {
                                        Text(
                                            text = getString(skinName(s)),
                                            fontSize = 11.5.sp,
                                            fontWeight = FontWeight.SemiBold,
                                            color = if (selected) scheme.onPrimary else scheme.onSurface,
                                        )
                                    }
                                }
                            }
                        }

                        Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
                            Text(
                                text = getString(R.string.touch_opacity_n, opacity),
                                fontSize = 12.sp,
                                fontWeight = FontWeight.SemiBold,
                                color = scheme.onSurface,
                            )
                            Slider(
                                value = opacity.toFloat(),
                                onValueChange = { nv ->
                                    opacity = nv.roundToInt().coerceIn(10, 100)
                                    cfg = cfg.copy(opacity = opacity)
                                    view.config = cfg
                                },
                                onValueChangeFinished = { store.save(cfg) },
                                valueRange = 10f..100f,
                                modifier = Modifier.gamepadFocusRing(RoundedCornerShape(10.dp)),
                            )
                        }

                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.spacedBy(8.dp),
                        ) {
                            Button(
                                onClick = {
                                    closeTouchOptions()
                                    view.editing = true
                                },
                                modifier = Modifier.weight(1f).height(38.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                                contentPadding = PaddingValues(horizontal = 8.dp, vertical = 0.dp),
                            ) {
                                Text(getString(R.string.touch_edit_layout), fontSize = 11.5.sp)
                            }
                            OutlinedButton(
                                onClick = {
                                    cfg = cfg.copy(mode = if (cfg.mode == TouchMode.OFF) TouchMode.AUTO else TouchMode.OFF)
                                    view.config = cfg
                                    store.save(cfg)
                                    closeTouchOptions()
                                },
                                modifier = Modifier.weight(1f).height(38.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                                contentPadding = PaddingValues(horizontal = 8.dp, vertical = 0.dp),
                            ) {
                                Text(
                                    getString(if (cfg.mode == TouchMode.OFF) R.string.touch_show_controls else R.string.touch_hide_controls),
                                    fontSize = 11.5.sp,
                                )
                            }
                        }

                        OutlinedButton(
                            onClick = ::closeTouchOptions,
                            modifier = Modifier.fillMaxWidth().height(36.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                        ) {
                            Text(getString(R.string.close), fontSize = 12.sp)
                        }
                    }
                }
            }
        }
    }

    private fun skinName(s: PadSkin): Int = when (s) {
        PadSkin.PLAYSTATION -> R.string.skin_playstation
        PadSkin.XBOX -> R.string.skin_xbox
        PadSkin.NINTENDO -> R.string.skin_nintendo
    }

    /** True when Touch P1 + single physical controller as P2 mode is active (Touch P1 must stay visible!). */
    private fun isTouchP1PadP2Active(): Boolean {
        val padCount = com.dfdx047.dragonrage.ui.screens.GamepadMap.connectedPads().size
        if (padCount >= 2) return false
        return if (usesGameMenu()) {
            MenuBridge.get(EngineSettings.SECOND_CONTROLLER, -1).let {
                if (it >= 0) it != 0 else runCatching { EngineSettings(paths.settings).get(EngineSettings.SECOND_CONTROLLER, 0) != 0 }.getOrDefault(false)
            } || MenuBridge.get("padslot_p1", 0) == -1
        } else {
            runCatching { com.dfdx047.dragonrage.data.Bt2Settings(paths).load().secondController }.getOrDefault(false)
        }
    }

    /** A physical controller in use: the on-screen one hides (automatic mode) until the screen is touched again. */
    private fun padUsed() {
        val v = pad ?: return
        if (isTouchP1PadP2Active()) {
            v.hiddenForPad = false
            return
        }
        if (v.config.mode == TouchMode.AUTO && !v.editing) v.hiddenForPad = true
    }

    /** A controller that is there: real USB/Bluetooth pads and OS controller-manager bridges (ignoring the system's
     *  virtual keyboard id -1 and dummy Consumer Control / fingerprint endpoints). */
    private fun realDevice(d: InputDevice?): Boolean {
        if (d == null || d.id < 0) return false
        val sources = d.sources
        val hasPad = (sources and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
        val hasJoy = (sources and InputDevice.SOURCE_CLASS_JOYSTICK) != 0
        if (!hasPad && !hasJoy) return false
        val low = d.name?.lowercase().orEmpty()
        if (low.contains("consumer control") || low.contains("avrcp") ||
            low.contains("fingerprint") || low.contains("uinput-fpc") ||
            low.contains("gpio-keys") || low.contains("pwrkey") || low.contains("headset")
        ) {
            return d.motionRanges.any { (it.source and InputDevice.SOURCE_CLASS_JOYSTICK) != 0 }
        }
        return true
    }

    /** A real controller with sticks is connected (not only keys that call themselves a gamepad). */
    private fun stickPadConnected(): Boolean = InputDevice.getDeviceIds().any { id ->
        val d = InputDevice.getDevice(id)
        realDevice(d) && d!!.getMotionRange(MotionEvent.AXIS_X) != null && d.getMotionRange(MotionEvent.AXIS_Y) != null
    }

    /** A controller connected while the game runs hides the touch pad and refreshes SDL immediately;
     *  the last one gone brings the touch pad back. */
    private val devices = object : InputManager.InputDeviceListener {
        override fun onInputDeviceAdded(id: Int) {
            runCatching { SDLControllerManager.pollInputDevices() }
            if (stickPadConnected()) padUsed()
        }

        override fun onInputDeviceRemoved(id: Int) {
            runCatching { SDLControllerManager.pollInputDevices() }
            if (!stickPadConnected()) pad?.hiddenForPad = false
        }

        override fun onInputDeviceChanged(id: Int) {
            runCatching { SDLControllerManager.pollInputDevices() }
        }
    }

    private fun fromController(source: Int): Boolean =
        (source and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ||
            (source and InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD ||
            (source and InputDevice.SOURCE_CLASS_JOYSTICK) != 0

    override fun dispatchTouchEvent(ev: MotionEvent): Boolean {
        if (ev.action == MotionEvent.ACTION_DOWN && isSideDrawerShown()) {
            stopDrawerAxisRepeat()
            overlayController.onTouchInput()
        }
        return super.dispatchTouchEvent(ev)
    }

    override fun dispatchGenericMotionEvent(ev: MotionEvent): Boolean {
        val isPad = fromController(ev.source) && realDevice(ev.device)
        if (isPad) padUsed()
        if (isSideDrawerShown() && !overlayController.capturingGamepadBind) {
            val isJoy = (ev.source and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK ||
                (ev.source and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
            if (isJoy && ev.action == MotionEvent.ACTION_MOVE) {
                val dead = (UiPrefs.get(this).state.value.stickDeadzone / 100f).coerceIn(0.18f, 0.7f)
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
                    overlayController.onGamepadInput(ev.device)
                    if (keyCode != drawerAxisKey) {
                        stopDrawerAxisRepeat()
                        drawerAxisKey = keyCode
                        sendDrawerSyntheticDpad(keyCode)
                        val r = object : Runnable {
                            override fun run() {
                                if (drawerAxisKey == keyCode && isSideDrawerShown()) {
                                    sendDrawerSyntheticDpad(keyCode)
                                    handler.postDelayed(this, 160L)
                                } else {
                                    stopDrawerAxisRepeat()
                                }
                            }
                        }
                        drawerRepeat = r
                        handler.postDelayed(r, 320L)
                    }
                    return true
                } else if (drawerAxisKey != 0) {
                    stopDrawerAxisRepeat()
                }
                return true
            }
            return super.dispatchGenericMotionEvent(ev)
        }
        val overlayUp = menu?.isShown == true || overlayOpen || pad?.editing == true
        if (isPad && !overlayUp && !mBrokenLibraries) {
            if (mSurface?.hasFocus() != true) {
                restoreSurfaceFocus()
            }
            // Deliver joystick axes & analog triggers directly to SDL so no stray view or focus glitch can drop L2/R2/sticks.
            if ((ev.source and InputDevice.SOURCE_CLASS_JOYSTICK) != 0) {
                if (SDLControllerManager.handleJoystickMotionEvent(ev)) return true
            }
        }
        if (super.dispatchGenericMotionEvent(ev)) return true
        // Fail-safe: if no view consumed a physical joystick motion event while playing, deliver straight to SDL.
        if (isPad && !overlayUp && !mBrokenLibraries) {
            return SDLControllerManager.handleJoystickMotionEvent(ev)
        }
        return false
    }

    /** The Tag Team rooms' relay (RelaySocket; port/src/gs/tag_link.c, through JNI on the engine's threads). */
    private val relayLock = Any()
    @Volatile private var relay: RelaySocket? = null
    @Volatile private var relayGen: Int = 0

    @Suppress("unused")
    fun relayOpen(url: String): Boolean {
        val gen: Int
        val prev: RelaySocket?
        synchronized(relayLock) {
            gen = ++relayGen
            prev = relay
            relay = null
        }
        prev?.close()
        val opened = RelaySocket.connect(url) ?: return false
        synchronized(relayLock) {
            if (relayGen != gen) {
                opened.close()
                return false
            }
            relay = opened
            return true
        }
    }

    @Suppress("unused")
    fun relaySend(data: ByteArray): Boolean = relay?.send(data) ?: false

    /** The next message in, or null; an empty array: the relay is closed. */
    @Suppress("unused")
    fun relayRecv(): ByteArray? {
        val r = relay ?: return ByteArray(0)
        return r.receive() ?: if (r.open) null else ByteArray(0)
    }

    @Suppress("unused")
    fun relayClose() {
        val prev: RelaySocket?
        synchronized(relayLock) {
            relayGen++
            prev = relay
            relay = null
        }
        prev?.close()
    }

    /**
     * HTTPS for the engine's online play (port/src/gs/net_match.c, through JNI on the engine's own thread): a POST of
     * [body] (JSON) to [url], the answer's text, or "" when there was none. Only the matchmaking service is asked this
     * way (a room code and the addresses the two games can reach each other at; no game data).
     */
    @Suppress("unused")
    fun netPost(url: String, body: String): String = netRequest(url, body, "")

    /**
     * The engine's requests to the matchmaking service (port/src/gs/net_match.c, through JNI on the engine's thread):
     * a POST of [body], or a GET when it is null; [headers] are extra "Name: value" lines (an official build signs
     * its requests with them). The answer's text, "" when there is none.
     */
    /**
     * Why this game's process stopped the last time (port/src/gs/bt4_profile.c, through JNI): "closed" only when the
     * player closed it (recent apps, "force stop"); "fault" for a crash, a freeze, low memory, anything else, and when
     * the system cannot say (before Android 11). A Ranked battle is only ever lost by the first.
     */
    @Suppress("unused")
    fun lastExitReason(): String = runCatching {
        if (android.os.Build.VERSION.SDK_INT < 30) return "unknown"
        val am = getSystemService(android.content.Context.ACTIVITY_SERVICE) as android.app.ActivityManager
        val me = android.app.Application.getProcessName()
        val exit = am.getHistoricalProcessExitReasons(packageName, 0, 16).firstOrNull { it.processName == me } ?: return "unknown"
        val closed = exit.reason == android.app.ApplicationExitInfo.REASON_USER_REQUESTED ||
            exit.reason == android.app.ApplicationExitInfo.REASON_USER_STOPPED ||
            exit.description?.contains("SwipeUp", ignoreCase = true) == true // (Xiaomi's recent apps)
        android.util.Log.i("bt3", "bt4 profile: the last exit: reason ${exit.reason} (${exit.description}) -> ${if (closed) "closed" else "fault"}")
        if (closed) "closed" else "fault"
    }.getOrDefault("fault")

    @Suppress("unused")
    fun netRequest(url: String, body: String?, headers: String?): String = runCatching {
        val c = (java.net.URL(url).openConnection() as java.net.HttpURLConnection).apply {
            requestMethod = if (body != null) "POST" else "GET"
            doOutput = body != null
            connectTimeout = 8_000
            readTimeout = if (url.contains("/v1/ranked/queue")) 40_000 else 12_000
            if (body != null) setRequestProperty("Content-Type", "application/json")
            setRequestProperty("User-Agent", "DragonRage-Android")
            headers.orEmpty().lineSequence().forEach { line ->
                val k = line.substringBefore(':', "").trim()
                if (k.isNotEmpty()) setRequestProperty(k, line.substringAfter(':').trim())
            }
        }
        try {
            if (body != null) c.outputStream.use { it.write(body.toByteArray()) }
            val code = c.responseCode
            val stream = if (code in 200..299) c.inputStream else c.errorStream
            val text = stream?.bufferedReader()?.use { it.readText() } ?: ""
            // (in the log for a report about online play: the matchmaking's refusals, limits and outages)
            if (code !in 200..299) android.util.Log.w("bt3", "net: HTTP $code from ${url.substringAfterLast('/')}: ${text.take(200)}")
            // A 429 is said in the answer, which the engine reads (net_match.c: it then asks nothing for a while). A
            // Worker's own is JSON; Cloudflare's (error 1027, the daily requests) is not.
            if (code == 429) """{"error":"${if (text.trimStart().startsWith("{") && text.contains("busy")) "busy" else "limit"}","http":429}""" else text
        } finally {
            c.disconnect()
        }
    }.getOrElse {
        android.util.Log.w("bt3", "net: ${url.substringAfterLast('/')} failed: $it")
        ""
    }

    /** Status preserving transport for the community profile API; called from its native worker thread. */
    @Suppress("unused")
    fun netRequestStatus(url: String, body: String, headers: String?): String = runCatching {
        val c = (java.net.URL(url).openConnection() as java.net.HttpURLConnection).apply {
            requestMethod = "POST"
            doOutput = true
            connectTimeout = 8_000
            readTimeout = if (url.contains("/v1/ranked/queue")) 40_000 else 12_000
            setRequestProperty("Content-Type", "application/json")
            setRequestProperty("User-Agent", "DragonRage-Android")
            headers.orEmpty().lineSequence().forEach { line ->
                val k = line.substringBefore(':', "").trim()
                if (k.isNotEmpty()) setRequestProperty(k, line.substringAfter(':').trim())
            }
        }
        try {
            c.outputStream.use { it.write(body.toByteArray()) }
            val code = c.responseCode
            val stream = if (code in 200..299) c.inputStream else c.errorStream
            val text = stream?.bufferedReader()?.use { it.readText() } ?: ""
            "$code\n$text"
        } finally {
            c.disconnect()
        }
    }.getOrElse {
        android.util.Log.w("bt3", "community profile request failed: $it")
        "0\n"
    }

    /** JNI entry point invoked by native Port_StudioExit() to return cleanly to Creation Studio. */
    @Suppress("unused")
    fun requestQuitFromNative() {
        quitToApp()
    }

    /**
     * "Quit to launcher" of the in-game window (port/src/gs/ui.cpp, through JNI on the engine's thread): the launcher
     * comes forward and the game's own process ends. A game cannot be started again in the same process (the engine
     * needs the fixed addresses only a fresh one has), so the process goes, as it does when the game is closed.
     */
    @Suppress("unused")
    fun quitToApp() {
        if (!quitting.compareAndSet(false, true)) return
        val fromStudio = launchedFromStudio
        val gameId = padGame.id
        val studioTab = launchedStudioTab
        val studioSlug = launchedStudioSlug
        // Immediately pause native engine + audio thread before tearing down the surface
        runCatching { nativePrepareQuit() }
        runCatching { TouchBridge.setPad(0, 128, 128, 128, 128) }
        // Close MenuBridge off the UI thread so it can never stall teardown
        Thread({
            runCatching { MenuBridge.open(false) }
        }, "dr-menu-close").apply { isDaemon = true }.start()
        runOnUiThread {
            runCatching { perfOverlay.hide() }
            runCatching { stopDrawerAxisRepeat() }
            runCatching { handler.removeCallbacks(watchMenu) }
            runCatching { menu?.close(resume = false) }
            // Hide/detach video SurfaceView BEFORE resuming MainActivity so SurfaceFlinger/GPU driver
            // finishes releasing the Vulkan/GLES swapchain before InteractiveStudioGLView starts EGL.
            runCatching { mSurface?.visibility = android.view.View.GONE }
            runCatching {
                startActivity(
                    Intent(this, MainActivity::class.java)
                        .putExtra(MainActivity.EXTRA_RETURN_TO_STUDIO, fromStudio)
                        .putExtra(MainActivity.EXTRA_STUDIO_GAME, gameId)
                        .putExtra(MainActivity.EXTRA_STUDIO_TAB, studioTab)
                        .putExtra(MainActivity.EXTRA_STUDIO_SLUG, studioSlug)
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_SINGLE_TOP),
                )
            }
            runCatching { finish() }
        }
        // Dedicated background watchdog thread (never on Looper.getMainLooper()) so even if Android/SDL/AudioTrack
        // stalls during activity teardown, the isolated engine process always terminates cleanly in <300 ms.
        Thread({
            runCatching { Thread.sleep(260L) }
            runCatching { android.system.Os.kill(Process.myPid(), android.system.OsConstants.SIGKILL) }
            Process.killProcess(Process.myPid())
        }, "dr-quit-watchdog").apply { isDaemon = true }.start()
    }

    /** The list of where the game's data tables come from (made with the engine, android.py) next to the game's files. */
    /** The game's folder: Budokai Tenkaichi 3's (Bt4Activity: Budokai Tenkaichi 4's). */
    protected open fun gamePaths(): GamePaths = GamePaths(this)

    /** Where this engine's files are among the APK's assets: "" Budokai Tenkaichi 3's; "bt4dec/" BT4decomp's (Bt4Activity). */
    protected open val engineAssets: String get() = ""

    protected open fun installDataList() {
        // the list of the game's data tables (libbt3.so.dat) and of the engine's own addresses (libbt3.so.rel, for
        // loading it elsewhere than its usual place), both made with the engine (android.py), next to the game's files
        // and of the game's own variables (libbt3.so.mem: what a saved state holds, for online play)
        for (name in listOf("libbt3.so.dat", "libbt3.so.rel", "libbt3.so.mem")) {
            val out = File(paths.root, name)
            runCatching {
                assets.open(engineAssets + name).use { input ->
                    val bytes = input.readBytes()
                    if (!out.exists() || out.length() != bytes.size.toLong() || !out.readBytes().contentEquals(bytes)) {
                        out.writeBytes(bytes)
                    }
                }
            }
        }
        // the files the engine reads beside itself (android.py: assets/engine): fonts/ and tbo/ui/, copied when the
        // app's version changed (or they are missing)
        val stamp = File(paths.root, ".engine-files")
        val version = runCatching { packageManager.getPackageInfo(packageName, 0).lastUpdateTime.toString() }.getOrDefault("0")
        if (!stamp.exists() || stamp.readText() != version) {
            runCatching {
                copyAssetTree(engineAssets + "engine", paths.root, engineAssets + "engine")
                stamp.writeText(version)
            }.onFailure { android.util.Log.w("bt3", "engine files: $it") }
        }
    }

    private fun copyAssetTree(path: String, into: File, base: String) {
        val names = assets.list(path).orEmpty()
        if (names.isEmpty()) { // a file
            if (path == base) return
            val rel = path.removePrefix("$base/")
            val out = File(into, rel)
            out.parentFile?.mkdirs()
            assets.open(path).use { input -> out.outputStream().use { input.copyTo(it) } }
            return
        }
        names.forEach { copyAssetTree("$path/$it", into, base) }
    }

    /**
     * The back key opens and closes the in-game menu, wherever it comes from. On handhelds such as the AYN Odin the
     * back button belongs to the built-in controller, and SDL would hand it to the game as that controller's
     * Back/Select button; here it always reaches the engine as the back key (gs_gpu.c: SDLK_AC_BACK).
     */
    /** Reads physical controller hotkeys for this game (overridden by Bt2GameActivity). */
    protected open fun loadHotkeyMap(): Map<String, Int> = runCatching {
        EngineSettings(paths.settings).snapshot()
    }.getOrDefault(emptyMap())

    /** Toggles FPS overlay live from a physical controller hotkey (globally synced across BT3/BT4/BT2). */
    protected open fun onToggleFpsHotkey() {
        val store = com.dfdx047.dragonrage.data.PerfMeterPrefs.get(this)
        val next = !store.current().enabled
        store.setEnabled(next)
        if (usesGameMenu()) MenuBridge.set("meter", if (next) 1 else 0)
        refreshPerfOverlay()
    }

    /** Toggles offline fast-forward live from a physical controller hotkey: from the speed the game runs at now to
     *  150%, and from 150% or more back to the speed before it (100% in a new run). The setting is saved, and a toggle
     *  that started "off" in every run set 150% again where it was left at 150% (1.1.0: stuck fast, menus too). */
    protected open fun onToggleFastHotkey() {
        if (MenuBridge.get("online", 0) != 0) return
        val fast = 150
        val now = gameSpeedNow()
        speedByHotkey = if (now >= fast) speedBeforeFast else fast
        if (now < fast) speedBeforeFast = now
        MenuBridge.set("game_speed", speedByHotkey)
    }

    /** The game's speed setting now: the touch menu's copy (ui_android.inc nm_snapshot), which has it once the menu
     *  was open and follows every change made through it; before that, what this hotkey set last, and before that the
     *  file the engine read it from at start. (Not the file after a press: the engine marks the setting and writes the
     *  file only later, so a second press read 150 there again and stayed at 100.) */
    private fun gameSpeedNow(): Int = MenuBridge.get("game_speed", 0).takeIf { it > 0 }
        ?: speedByHotkey.takeIf { it > 0 }
        ?: runCatching { EngineSettings(paths.settings).get("game_speed", 100) }.getOrDefault(100)

    /** Cached physical controller hotkeys (invalidated on resume & overlay close; never blocks UI thread per keypress). */
    private fun hotkeys(): Map<String, Int> = cachedHotkeys ?: loadHotkeyMap().also { cachedHotkeys = it }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        // Drop Android synthetic fallback keys from controllers (e.g. DPAD/ENTER fallbacks that would leak to P1 keyboard).
        if ((event.flags and KeyEvent.FLAG_FALLBACK) != 0 &&
            (fromController(event.source) || SDLControllerManager.isDeviceSDLJoystick(event.deviceId))) {
            return true
        }
        if (event.keyCode == KeyEvent.KEYCODE_BACK) {
            if (pad?.editing == true) {
                if (event.action == KeyEvent.ACTION_UP) {
                    pad?.editing = false
                    restoreSurfaceFocus()
                }
                return true
            }
            if (!isSideDrawerShown()) {
                if (fromController(event.source) && realDevice(event.device)) {
                    overlayController.onGamepadInput(event.device)
                } else {
                    overlayController.onTouchInput()
                }
            }
            if (onBackKey(event)) return true
            if (event.action == KeyEvent.ACTION_UP) toggleMenu() // (the whole press: down and up are this one key)
            return true
        }
        if (event.keyCode == KeyEvent.KEYCODE_BUTTON_START || event.keyCode == KeyEvent.KEYCODE_BUTTON_SELECT) {
            // START + SELECT on the SAME controller opens AND closes the compact side drawer (P1 START + P2 SELECT won't collide).
            val bit = if (event.keyCode == KeyEvent.KEYCODE_BUTTON_START) 1 else 2
            val prev = comboHeldByDevice[event.deviceId] ?: 0
            val cur = if (event.action == KeyEvent.ACTION_DOWN) prev or bit else prev and bit.inv()
            if (cur == 0) comboHeldByDevice.remove(event.deviceId) else comboHeldByDevice[event.deviceId] = cur
            if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0 && cur == 3) {
                comboHeldByDevice.remove(event.deviceId)
                // Release both buttons in SDL before opening/closing so SDL never sees a stuck held START/SELECT.
                releaseButtonsInSdl(event.deviceId, KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_BUTTON_SELECT)
                if (!isSideDrawerShown()) overlayController.onGamepadInput(event.device)
                if (usesGameMenu()) toggleMenu() else onPadMenu()
                return true
            }
            if (menu?.isShown == true || overlayOpen) {
                // Always propagate UP to SDL if the button had gone down before the drawer opened.
                if (event.action == KeyEvent.ACTION_UP) {
                    releaseButtonsInSdl(event.deviceId, event.keyCode)
                }
                return true
            }
        }
        val overlayUp = menu?.isShown == true || overlayOpen || pad?.editing == true
        // Full automatic physical controller navigation while the compact side drawer is open (BT3, BT4, BT2).
        if (isSideDrawerShown()) {
            if (overlayController.capturingGamepadBind) {
                return super.dispatchKeyEvent(event)
            }
            val code = event.keyCode
            val isDpad = code == KeyEvent.KEYCODE_DPAD_UP || code == KeyEvent.KEYCODE_DPAD_DOWN ||
                code == KeyEvent.KEYCODE_DPAD_LEFT || code == KeyEvent.KEYCODE_DPAD_RIGHT ||
                code == KeyEvent.KEYCODE_DPAD_CENTER
            val isGamepadBtn = KeyEvent.isGamepadButton(code)
            if (isGamepadBtn || isDpad) {
                if (event.action == KeyEvent.ACTION_DOWN) {
                    overlayController.onGamepadInput(event.device)
                }
                val nintendo = UiPrefs.get(this).state.value.buttonLayout == LauncherButtonLayout.NINTENDO
                val isConfirm = (code == KeyEvent.KEYCODE_BUTTON_A && !nintendo) ||
                    (code == KeyEvent.KEYCODE_BUTTON_B && nintendo)
                val isBack = (code == KeyEvent.KEYCODE_BUTTON_B && !nintendo) ||
                    (code == KeyEvent.KEYCODE_BUTTON_A && nintendo)
                when {
                    code == KeyEvent.KEYCODE_BUTTON_L1 -> {
                        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                            overlayController.emit(LauncherAction.PREV_TAB)
                        } else if (event.action == KeyEvent.ACTION_UP) {
                            releaseButtonsInSdl(event.deviceId, code)
                        }
                        return true
                    }
                    code == KeyEvent.KEYCODE_BUTTON_R1 -> {
                        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                            overlayController.emit(LauncherAction.NEXT_TAB)
                        } else if (event.action == KeyEvent.ACTION_UP) {
                            releaseButtonsInSdl(event.deviceId, code)
                        }
                        return true
                    }
                    isConfirm -> {
                        val translated = KeyEvent(
                            event.downTime, event.eventTime, event.action,
                            KeyEvent.KEYCODE_DPAD_CENTER, event.repeatCount, event.metaState,
                            event.deviceId, event.scanCode, event.flags, event.source,
                        )
                        return super.dispatchKeyEvent(translated)
                    }
                    isBack -> {
                        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
                            overlayController.emit(LauncherAction.BACK)
                        }
                        return true
                    }
                    isDpad -> return super.dispatchKeyEvent(event)
                    else -> {
                        // Consume other gamepad buttons while drawer is up so they never leak to SDL behind the menu.
                        if (event.action == KeyEvent.ACTION_UP) {
                            releaseButtonsInSdl(event.deviceId, code)
                        }
                        return true
                    }
                }
            }
            return super.dispatchKeyEvent(event)
        }
        // Deterministic single-button physical hotkeys (when side menu is not capturing)
        if (!overlayUp && (event.action == KeyEvent.ACTION_DOWN || event.action == KeyEvent.ACTION_UP)) {
            val code = com.dfdx047.dragonrage.ui.screens.GamepadMap.fromKeyCode(event.keyCode)
            if (code != null) {
                val hk = hotkeys()
                val matched = code == hk[EngineSettings.HK_MENU] || code == hk[EngineSettings.HK_FPS] ||
                    (code == hk[EngineSettings.HK_FAST] && usesGameMenu()) ||
                    code == hk[EngineSettings.HK_TOUCH] || code == hk[EngineSettings.HK_QUIT]
                if (matched) {
                    if (event.action == KeyEvent.ACTION_UP) {
                        releaseButtonsInSdl(event.deviceId, event.keyCode)
                        return true
                    }
                    if (event.repeatCount == 0) {
                        when (code) {
                            hk[EngineSettings.HK_MENU] -> {
                                releaseButtonsInSdl(event.deviceId, event.keyCode)
                                overlayController.onGamepadInput(event.device)
                                if (usesGameMenu()) toggleMenu() else onPadMenu()
                            }
                            hk[EngineSettings.HK_FPS] -> onToggleFpsHotkey()
                            hk[EngineSettings.HK_FAST] -> onToggleFastHotkey()
                            hk[EngineSettings.HK_TOUCH] -> {
                                touchHiddenByHotkey = !touchHiddenByHotkey
                                pad?.suppressed = touchHiddenByHotkey
                            }
                            hk[EngineSettings.HK_QUIT] -> {
                                val now = System.currentTimeMillis()
                                if (now - lastQuitHotkeyMs < 1500L) quitToApp() else lastQuitHotkeyMs = now
                            }
                        }
                    }
                    return true
                }
            }
        }
        val isPadKey = (KeyEvent.isGamepadButton(event.keyCode) || fromController(event.source) ||
            (event.keyCode in KeyEvent.KEYCODE_BUTTON_1..KeyEvent.KEYCODE_BUTTON_16)) && realDevice(event.device)
        if (isPadKey) padUsed()
        // When playing (no overlay drawer open), guarantee physical gamepad buttons (including D-Pad, L1/R1/L2/R2, BUTTON_1..16) reach SDL directly.
        if (isPadKey && !overlayUp && !mBrokenLibraries) {
            val surface = mSurface
            if (currentFocus !is android.widget.EditText) {
                if (surface?.hasFocus() != true) {
                    restoreSurfaceFocus()
                }
                val isSdlPadKey = KeyEvent.isGamepadButton(event.keyCode) ||
                    event.keyCode in KeyEvent.KEYCODE_DPAD_UP..KeyEvent.KEYCODE_DPAD_CENTER ||
                    event.keyCode in KeyEvent.KEYCODE_BUTTON_1..KeyEvent.KEYCODE_BUTTON_16
                if (surface != null && isSdlPadKey && SDLControllerManager.isDeviceSDLJoystick(event.deviceId)) {
                    if (SDLActivity.handleKeyEvent(surface, event.keyCode, event, null)) return true
                }
            }
            if (super.dispatchKeyEvent(event)) return true
            if (surface != null) {
                return SDLActivity.handleKeyEvent(surface, event.keyCode, event, null)
            }
        }
        return super.dispatchKeyEvent(event)
    }

    /** SDL's dialog says why the engine did not load; the diary (app_activity.txt, in exported logs) keeps it too. */
    override fun loadLibraries() {
        try {
            super.loadLibraries()
        } catch (e: Throwable) {
            // (BT4's and BT2's screens set their own game's diary before this; BT2's paths are BT3's folder)
            if (ActivityLog.file() == null) ActivityLog.init(paths)
            ActivityLog.fail("game", "the engine's libraries could not be loaded (${getLibraries().joinToString()})", e)
            throw e
        }
    }

    override fun getLibraries(): Array<String> = arrayOf("SDL3", "main")

    /** Opens the Android document picker for Z Warriors / Mod Manager PNG/image import. */
    fun pickPicture() {
        runOnUiThread {
            runCatching {
                val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                    addCategory(Intent.CATEGORY_OPENABLE)
                    type = "image/*"
                    putExtra(Intent.EXTRA_MIME_TYPES, arrayOf("image/png", "image/jpeg", "image/webp", "image/bmp"))
                }
                @Suppress("DEPRECATION")
                startActivityForResult(intent, REQ_PICK_PICTURE)
            }.onFailure {
                android.util.Log.w("bt3", "pickPicture failed: $it")
            }
        }
    }

    @Suppress("DEPRECATION")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode == REQ_PICK_PICTURE && resultCode == RESULT_OK) {
            val uri = data?.data ?: return
            Thread {
                runCatching {
                    val bmp = contentResolver.openInputStream(uri)?.use { input ->
                        android.graphics.BitmapFactory.decodeStream(input)
                    } ?: return@runCatching
                    val maxSide = 2048
                    val scaled = if (bmp.width > maxSide || bmp.height > maxSide) {
                        val s = maxSide.toFloat() / maxOf(bmp.width, bmp.height).toFloat()
                        android.graphics.Bitmap.createScaledBitmap(
                            bmp,
                            (bmp.width * s).toInt().coerceAtLeast(1),
                            (bmp.height * s).toInt().coerceAtLeast(1),
                            true,
                        ).also { if (it !== bmp) bmp.recycle() }
                    } else {
                        bmp
                    }
                    val tmp = File(paths.root, "zw_picked_picture.png.tmp")
                    val dst = File(paths.root, "zw_picked_picture.png")
                    tmp.outputStream().use { out ->
                        scaled.compress(android.graphics.Bitmap.CompressFormat.PNG, 100, out)
                    }
                    scaled.recycle()
                    if (dst.exists()) dst.delete()
                    tmp.renameTo(dst)
                }.onFailure {
                    android.util.Log.w("bt3", "pickPicture decode failed: $it")
                }
            }.start()
        }
    }

    /** The game folder, native libraries, per-game GPU driver, internal adrenotools tmpDir, Mesa cache dir, and TU_DEBUG. */
    override fun getArguments(): Array<String> {
        val driver = gpuDriver()
        val tmpDir = if (driver != null) prepareAdrenoTmpDir().absolutePath else ""
        val mesaCache = prepareMesaCacheDir(driver)?.absolutePath ?: ""
        val tuDebug = if (driver != null) {
            runCatching { GpuDrivers(this, contentResolver).options(paths).tuDebugEnv() }.getOrNull().orEmpty()
        } else ""
        // Tile-based render areas (loader.c, BT3_VK_AREA): Arm Mali stock drivers only; disabled under any custom
        // driver (PanVK / MaliSX2 / Turnip) so unaligned sub-rectangles never corrupt render passes.
        val useVkArea = driver == null && game != com.dfdx047.dragonrage.data.Game.BT2 && runCatching {
            val gpu = Renderer.gpuName(paths)
            Renderer.isMali(gpu)
        }.getOrDefault(false)
        // the Tag Team mod: always there in BT3 (it has its own row in the game's main menu)
        val tagTeam = game == com.dfdx047.dragonrage.data.Game.BT3
        return arrayOf(
            paths.root.path,
            applicationInfo.nativeLibraryDir,
            driver?.dir?.path ?: "",
            driver?.library ?: "",
            if (useVkArea) "1" else "0",
            if (tagTeam) "1" else "0",
            tmpDir,
            mesaCache,
            tuDebug,
        )
    }

    companion object {
        const val EXTRA_BOOT_ONLINE = "com.dfdx047.dragonrage.EXTRA_BOOT_ONLINE"
        private const val REQ_PICK_PICTURE = 0x5A57
        @Volatile private var activeInstance: java.lang.ref.WeakReference<GameActivity>? = null

        @JvmStatic
        @Suppress("unused")
        fun requestQuitActiveFromNative() {
            activeInstance?.get()?.quitToApp()
        }
    }
}

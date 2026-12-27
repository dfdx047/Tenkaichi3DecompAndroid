package com.dfdx047.dragonrage

import android.app.Application
import android.app.LocaleManager
import android.os.Build
import android.os.LocaleList
import android.content.Intent
import android.net.Uri
import android.provider.Settings
import androidx.core.content.FileProvider
import java.io.File
import java.io.IOException
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.dfdx047.dragonrage.data.AccountBackup
import com.dfdx047.dragonrage.data.ActivityLog
import com.dfdx047.dragonrage.data.AppUpdates
import com.dfdx047.dragonrage.data.CatalogState
import com.dfdx047.dragonrage.data.EngineSettings
import com.dfdx047.dragonrage.data.Renderer
import com.dfdx047.dragonrage.data.Net
import com.dfdx047.dragonrage.data.NetplayOptions
import com.dfdx047.dragonrage.data.TextureCatalog
import com.dfdx047.dragonrage.data.UpdateState
import com.dfdx047.dragonrage.data.formatBytes
import com.dfdx047.dragonrage.data.zipUnpackedSize
import com.dfdx047.dragonrage.data.CharacterMod
import com.dfdx047.dragonrage.data.ExtraItem
import com.dfdx047.dragonrage.data.ExtraKind
import com.dfdx047.dragonrage.data.FileMod
import com.dfdx047.dragonrage.data.Bt4Installer
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.GameDataInstaller
import com.dfdx047.dragonrage.data.GamePaths
import com.dfdx047.dragonrage.data.GpuDriver
import com.dfdx047.dragonrage.data.GpuDrivers
import com.dfdx047.dragonrage.data.GpuProfiles
import com.dfdx047.dragonrage.data.DriverAsset
import com.dfdx047.dragonrage.data.DriverRelease
import com.dfdx047.dragonrage.data.DriverSource
import com.dfdx047.dragonrage.data.DriverSources
import com.dfdx047.dragonrage.data.PerfReport
import com.dfdx047.dragonrage.data.LastRun
import com.dfdx047.dragonrage.data.OnlineState
import com.dfdx047.dragonrage.data.OnlineStatus
import com.dfdx047.dragonrage.data.LogExport
import com.dfdx047.dragonrage.data.ImportResult
import com.dfdx047.dragonrage.data.InstallState
import com.dfdx047.dragonrage.data.IsoCheckResult
import com.dfdx047.dragonrage.data.IsoVerifier
import com.dfdx047.dragonrage.data.Mods
import com.dfdx047.dragonrage.data.TexturePack
import com.dfdx047.dragonrage.data.TexturePacks
import com.dfdx047.dragonrage.data.UiPrefs
import com.dfdx047.dragonrage.data.UpdateNotifier
import com.dfdx047.dragonrage.engine.EngineBridge
import com.dfdx047.dragonrage.touch.TouchConfig
import com.dfdx047.dragonrage.touch.TouchStore
import com.dfdx047.dragonrage.ui.theme.ThemeMode
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import kotlin.coroutines.cancellation.CancellationException

/** A long operation in progress (shown as a bar with its text). */
data class Busy(val title: String, val detail: String = "")

class AppViewModel @JvmOverloads constructor(app: Application, val game: Game = Game.BT3) : AndroidViewModel(app), com.dfdx047.dragonrage.data.DriverHost {
    val paths = GamePaths(app, game).also {
        it.ensure()
        AccountBackup.syncDurableCopies(app, it.base)
        ActivityLog.init(it) // (the process's diary, which LogExport reads: the last game's tab to load)
    }
    /** This game's own diary: every game's view model lives at once, so lines say whose they are. */
    private val diary = ActivityLog.of(paths).also {
        it.info("app", "opened (${game.id}): ${BuildConfig.VERSION_NAME} (${BuildConfig.VERSION_CODE}), PC release ${BuildConfig.PORT_RELEASE}, Android ${Build.VERSION.RELEASE}, ${Build.MANUFACTURER} ${Build.MODEL}")
    }
    private val resolver = app.contentResolver
    private val installer = GameDataInstaller(app, paths, resolver)
    /** Budokai Tenkaichi 4's set-up (its own: the image is checked and read in place); null for Budokai Tenkaichi 3. */
    private val bt4 = if (game == Game.BT4) Bt4Installer(app, paths, resolver) else null
    private val packs = TexturePacks(app, paths, resolver)
    private val mods = Mods(app, paths, resolver)
    private val settings = EngineSettings(paths.settings)
    private val settingsMutex = Mutex()
    private val ui = UiPrefs.get(app)

    val uiState = ui.state
    val engineAvailable = EngineBridge.isAvailable(app, game.engine)

    private val _install = MutableStateFlow(bt4?.currentState() ?: installer.currentState())
    val install: StateFlow<InstallState> = _install.asStateFlow()

    private val _packs = MutableStateFlow<List<TexturePack>>(emptyList())
    val texturePacks: StateFlow<List<TexturePack>> = _packs.asStateFlow()

    private val _mods = MutableStateFlow<List<FileMod>>(emptyList())
    val fileMods: StateFlow<List<FileMod>> = _mods.asStateFlow()

    private val _charMods = MutableStateFlow<List<CharacterMod>>(emptyList())
    val characterMods: StateFlow<List<CharacterMod>> = _charMods.asStateFlow()

    private val _stages = MutableStateFlow<List<ExtraItem>>(emptyList())
    val stages: StateFlow<List<ExtraItem>> = _stages.asStateFlow()
    private val _scripts = MutableStateFlow<List<com.dfdx047.dragonrage.data.ScriptMod>>(emptyList())
    val scriptMods: StateFlow<List<com.dfdx047.dragonrage.data.ScriptMod>> = _scripts.asStateFlow()

    private val _songs = MutableStateFlow<List<ExtraItem>>(emptyList())
    val songs: StateFlow<List<ExtraItem>> = _songs.asStateFlow()

    private val _settings = MutableStateFlow(settings.snapshot())
    val engineSettings: StateFlow<Map<String, Int>> = _settings.asStateFlow()

    private val _netplayOptions = MutableStateFlow(NetplayOptions.read(paths.gameData))
    val netplayOptions: StateFlow<NetplayOptions> = _netplayOptions.asStateFlow()

    private val rankedDebugFile = File(paths.gameData, "dragonnet_ranked_debug_url.txt")
    private val _rankedDebugUrl = MutableStateFlow(runCatching { rankedDebugFile.readText().trim() }.getOrDefault(""))
    val rankedDebugUrl: StateFlow<String> = _rankedDebugUrl.asStateFlow()

    /** Empty disables the local endpoint; native code independently restricts it to localhost/private IPv4. */
    fun setRankedDebugUrl(value: String): Boolean {
        val url = value.trim().trimEnd('/')
        if (url.isNotEmpty()) {
            if (!Regex("^http://(localhost|127(?:\\.[0-9]{1,3}){3}|10(?:\\.[0-9]{1,3}){3}|192\\.168(?:\\.[0-9]{1,3}){2}|172\\.(?:1[6-9]|2[0-9]|3[01])(?:\\.[0-9]{1,3}){2}):[0-9]{1,5}$").matches(url)) return false
            val endpoint = url.removePrefix("http://")
            val port = endpoint.substringAfterLast(':').toIntOrNull() ?: return false
            if (port !in 1..65535) return false
            val ip = endpoint.substringBeforeLast(':')
            if (ip != "localhost" && ip.split('.').any { part -> val octet = part.toIntOrNull(); octet == null || octet !in 0..255 }) return false
        }
        return runCatching {
            if (url.isEmpty()) {
                if (rankedDebugFile.exists() && !rankedDebugFile.delete()) error("Could not disable local Ranked endpoint")
            } else rankedDebugFile.writeText("$url\n")
            _rankedDebugUrl.value = url
        }.isSuccess
    }

    fun setNetplayOptions(options: NetplayOptions) {
        val safe = if (options.delay == NetplayOptions.AUTO || options.delay == NetplayOptions.OFF || options.delay in 0..8) options else NetplayOptions.DEFAULT
        val checked = if (safe.rollback == 0 || safe.rollback in 2..8 && safe.rollback % 2 == 0) safe else NetplayOptions.DEFAULT
        _netplayOptions.value = checked
        viewModelScope.launch(Dispatchers.IO) { NetplayOptions.write(paths.gameData, checked) }
    }

    private val touchStore = TouchStore(paths.root)
    private val _touch = MutableStateFlow(touchStore.load())
    /** The on-screen controller (touch_controls.json, read by the game's process at start). */
    val touch: StateFlow<TouchConfig> = _touch.asStateFlow()

    fun updateTouch(c: TouchConfig) {
        _touch.value = c
        viewModelScope.launch(Dispatchers.IO) { touchStore.save(c) }
    }

    // ---- GPU drivers (adrenotools) and bug reports

    override val gameTitle: String = when (game) {
        Game.BT3 -> "Budokai Tenkaichi 3"
        Game.BTBR -> "DBSBT: Versão Brasileira (Beta 5)"
        Game.BT4 -> "Budokai Tenkaichi 4"
        Game.BT2 -> "Budokai Tenkaichi 2"
    }

    private val drivers = GpuDrivers(app, resolver)
    private val _drivers = MutableStateFlow(drivers.list())
    override val gpuDrivers: StateFlow<List<GpuDriver>> = _drivers.asStateFlow()
    private val _driver = MutableStateFlow(drivers.selected(paths)?.id)
    /** The chosen driver's id for THIS game alone; null = the system's. */
    override val gpuDriver: StateFlow<String?> = _driver.asStateFlow()
    private val _driverOptions = MutableStateFlow(drivers.options(paths))
    override val driverOptions: StateFlow<com.dfdx047.dragonrage.data.DriverOptions> = _driverOptions.asStateFlow()
    private val _driverRunStatus = MutableStateFlow<com.dfdx047.dragonrage.data.DriverRunStatus?>(
        com.dfdx047.dragonrage.data.DriverLogCheck.inspect(File(paths.root, "bt3_log.txt"), drivers.selected(paths))
    )
    override val driverRunStatus: StateFlow<com.dfdx047.dragonrage.data.DriverRunStatus?> = _driverRunStatus.asStateFlow()

    /** Ensures Vulkan is active when a custom Vulkan driver is chosen for this game (switches off forced OpenGL ES). */
    private suspend fun syncRendererForDriver(selectedId: String?): Boolean {
        var switched = false
        settingsMutex.withLock {
            if (selectedId != null && settings.get(EngineSettings.RENDERER, Renderer.AUTO) == Renderer.OPENGL) {
                settings.set(EngineSettings.RENDERER, Renderer.AUTO)
                switched = true
            }
            runCatching { Renderer.apply(settings, paths, hasCustomDriver = selectedId != null) }
            _settings.value = settings.snapshot()
        }
        return switched
    }

    override fun importDriver(uri: Uri) = viewModelScope.launch(Dispatchers.IO) {
        diary.info("driver", "import: ${ActivityLog.describe(resolver, uri)}")
        val r = runCatching { drivers.import(uri) }
        val d = r.getOrNull()
        _drivers.value = drivers.list()
        if (d == null) {
            val err = r.exceptionOrNull()
            diary.fail("driver", "import failed (not a valid ARM64 Vulkan driver .zip?)", err)
            failed(R.string.fail_driver_title, err?.message?.takeIf { it.isNotBlank() } ?: str(R.string.driver_bad_zip))
        } else {
            diary.info("driver", "imported for ${game.id}: ${d.displayTitle} (${d.id})")
            drivers.select(paths, d.id)
            _driver.value = d.id
            _driverRunStatus.value = null
            val switched = syncRendererForDriver(d.id)
            say(
                if (switched) "Renderizador ajustado para Vulkan neste jogo para ativar ${d.displayTitle}"
                else str(R.string.driver_imported, d.displayTitle),
            )
        }
    }

    override fun selectDriver(id: String?) = viewModelScope.launch(Dispatchers.IO) {
        diary.info("driver", "chosen for ${game.id}: ${id ?: "the system's"}")
        drivers.select(paths, id)
        val sel = drivers.selected(paths)
        _driver.value = sel?.id
        val switched = syncRendererForDriver(sel?.id)
        _driverRunStatus.value = com.dfdx047.dragonrage.data.DriverLogCheck.inspect(File(paths.root, "bt3_log.txt"), sel)
        if (switched) {
            say("Renderizador ajustado para Vulkan neste jogo para ativar o driver personalizado")
        }
    }

    override fun setDriverOptions(opts: com.dfdx047.dragonrage.data.DriverOptions) = viewModelScope.launch(Dispatchers.IO) {
        drivers.saveOptions(paths, opts)
        _driverOptions.value = opts
        diary.info("driver", "options for ${game.id}: tu_debug=${opts.tuDebugMode}")
    }

    override fun applyDriverToAllGames() = viewModelScope.launch(Dispatchers.IO) {
        val currentId = drivers.selectedId(paths)
        val currentOpts = drivers.options(paths)
        drivers.selectAllGames(currentId)
        for (g in Game.entries) {
            val gp = GamePaths(getApplication(), g)
            drivers.saveOptions(gp, currentOpts)
            if (g != Game.BT2) {
                runCatching {
                    val es = EngineSettings(gp.settings)
                    if (currentId != null && es.get(EngineSettings.RENDERER, Renderer.AUTO) == Renderer.OPENGL) {
                        es.set(EngineSettings.RENDERER, Renderer.AUTO)
                    }
                    Renderer.apply(es, gp, hasCustomDriver = currentId != null)
                }
            }
        }
        syncRendererForDriver(currentId)
        val label = drivers.selected(paths)?.displayTitle ?: str(R.string.gpu_driver_system)
        diary.info("driver", "applied to all 4 games: $label (${currentId ?: "NONE"})")
        say("Driver \"$label\" aplicado a todos os 4 jogos (BT2, BT3, BTBR e BT4).")
    }

    override fun deleteDriver(d: GpuDriver) = viewModelScope.launch(Dispatchers.IO) {
        diary.info("driver", "removed: ${d.displayTitle} (${d.id})")
        drivers.delete(d)
        _drivers.value = drivers.list()
        val sel = drivers.selected(paths)
        _driver.value = sel?.id
        syncRendererForDriver(sel?.id)
        _driverRunStatus.value = com.dfdx047.dragonrage.data.DriverLogCheck.inspect(File(paths.root, "bt3_log.txt"), sel)
    }

    private val _logShare = MutableSharedFlow<Uri>(extraBufferCapacity = 1)
    /** A report saved in Downloads, to offer for sharing. */
    val logShare: SharedFlow<Uri> = _logShare.asSharedFlow()

    fun exportAccountBackup(password: String? = null) = viewModelScope.launch(Dispatchers.IO) {
        runCatching { AccountBackup.exportToDownloads(getApplication(), paths.base, password) }
            .onSuccess { (uri, name) ->
                ActivityLog.info("account", "backup exported: $name")
                say("Backup salvo em Downloads: $name")
                _logShare.tryEmit(uri)
            }
            .onFailure {
                ActivityLog.fail("account", "backup export failed", it)
                say("Falha ao exportar conta: ${it.message ?: ""}")
            }
    }

    fun importAccountBackup(uri: Uri, password: String? = null) = viewModelScope.launch(Dispatchers.IO) {
        runCatching { AccountBackup.importFromUri(getApplication(), paths.base, uri, password) }
            .onSuccess { count ->
                ActivityLog.info("account", "backup imported ($count account(s))")
                say("Conta restaurada ($count perfil(is)).")
            }
            .onFailure {
                ActivityLog.fail("account", "backup import failed", it)
                say("Falha ao restaurar conta: ${it.message ?: ""}")
            }
    }

    fun exportLog() = viewModelScope.launch(Dispatchers.IO) {
        runCatching { LogExport(getApplication(), paths).saveToDownloads() }
            .onSuccess { (uri, name) ->
                say(str(R.string.log_saved, name))
                _logShare.tryEmit(uri)
            }
            .onFailure {
                diary.fail("log", "export failed", it)
                say(str(R.string.log_failed, it.message ?: ""))
            }
    }

    /** Saves a report and opens the share sheet at once (pages without the Debug page's log card, Textures). */
    fun exportLogAndShare() = viewModelScope.launch(Dispatchers.IO) {
        val log = autoLog()
        if (log == null) say(str(R.string.log_auto_failed)) else _texFail.value = TexFail("", log)
    }

    private val _busy = MutableStateFlow<Busy?>(null)
    val busy: StateFlow<Busy?> = _busy.asStateFlow()

    private val _messages = MutableSharedFlow<String>(extraBufferCapacity = 8)
    val messages: SharedFlow<String> = _messages.asSharedFlow()

    private var installJob: Job? = null

    /** The Saves page (More): this game's memory cards out to a .zip and back (data/SaveManager). */
    val saveManager = com.dfdx047.dragonrage.data.SaveManager(app, paths.saves, game.id, viewModelScope) { say(it) }

    init {
        refreshAll()
    }

    // ---- renderer: Vulkan, or OpenGL ES (chosen by itself for Mali GPUs)

    private val _gpuName = MutableStateFlow("")
    /** The GPU's name as its OpenGL ES driver gives it ("" until known). */
    override val gpuName: StateFlow<String> = _gpuName.asStateFlow()

    // ---- the GPU's tier and its settings (offered once; again from the Debug page)

    private val _gpuOffer = MutableStateFlow<GpuProfiles.Profile?>(null)
    /** Recommended settings for this GPU waiting for the player's yes or no (a dialog). */
    val gpuOffer: StateFlow<GpuProfiles.Profile?> = _gpuOffer.asStateFlow()

    fun gpuProfile(): GpuProfiles.Profile? = GpuProfiles.profile(_gpuName.value)

    fun offerGpuProfile() {
        val p = gpuProfile()
        if (p == null) say(str(R.string.gpu_unknown_tier, _gpuName.value.ifEmpty { "?" })) else _gpuOffer.value = p
    }

    fun acceptGpuOffer() = viewModelScope.launch(Dispatchers.IO) {
        val p = _gpuOffer.value ?: return@launch
        _gpuOffer.value = null
        GpuProfiles.apply(p, settings)
        _settings.value = settings.snapshot()
        say(str(R.string.gpu_applied))
    }

    fun declineGpuOffer() = viewModelScope.launch(Dispatchers.IO) {
        val p = _gpuOffer.value ?: return@launch
        _gpuOffer.value = null
        if (settings.get(EngineSettings.GPU_TIER, -1) == -1) settings.set(EngineSettings.GPU_TIER, -2 - p.tier) // (asked: not again)
        _settings.value = settings.snapshot()
    }

    // ---- the Tag Team's light graphics, offered once on a weak GPU (tiers 0 and 1: a Snapdragon 480+'s Adreno 619 and below)

    private val _tagLiteOffer = MutableStateFlow(false)
    /** The light graphics offer waiting for the player's answer (TagLiteDialog, after the GPU settings offer). */
    val tagLiteOffer: StateFlow<Boolean> = _tagLiteOffer.asStateFlow()

    /** [on]: "Turn on" (tag_lite 1); else "Not now". Either way it is kept and not asked again; Settings changes it later. */
    fun answerTagLiteOffer(on: Boolean) = viewModelScope.launch(Dispatchers.IO) {
        if (!_tagLiteOffer.value) return@launch
        _tagLiteOffer.value = false
        diary.info("settings", "Tag Team light graphics offer: ${if (on) "turn on" else "not now"}, GPU ${_gpuName.value}")
        if (on) settings.set(EngineSettings.TAG_LITE, 1)
        settings.set(EngineSettings.TAG_LITE_ASKED, 1)
        _settings.value = settings.snapshot()
    }

    // ---- the character select's look (SelectStyleDialog), asked once in BT3's launcher: the new one or the game's

    private val _selectStyleOffer = MutableStateFlow(false)
    val selectStyleOffer: StateFlow<Boolean> = _selectStyleOffer.asStateFlow()

    /** [style]: 0 = new DragonRage, 1 = classic PS2, 2 = BT3 Rebuild. Kept and not asked again. */
    fun answerSelectStyle(style: Int) = viewModelScope.launch(Dispatchers.IO) {
        if (!_selectStyleOffer.value) return@launch
        _selectStyleOffer.value = false
        val clamped = style.coerceIn(0, 2)
        diary.info("settings", "character select: ${when (clamped) { 1 -> "classic"; 2 -> "bt3_rebuild"; else -> "new" }}")
        settings.set(EngineSettings.SELECT_CLASSIC, clamped)
        settings.set(EngineSettings.SELECT_ASKED, 1)
        _settings.value = settings.snapshot()
    }

    // ---- the last run's numbers (Debug page)

    private val _perf = MutableStateFlow<PerfReport?>(null)
    val perf: StateFlow<PerfReport?> = _perf.asStateFlow()

    private val _online = MutableStateFlow<OnlineState>(OnlineState.Checking)
    /** How online play stands for this build (the matchmaking service's answer), for the banner on Home. */
    val online: StateFlow<OnlineState> = _online.asStateFlow()

    private val _matchServer = MutableStateFlow(OnlineStatus.current(paths))
    /** The matchmaking service the game uses (official unless the player chose another, Settings). */
    val matchServer: StateFlow<String> = _matchServer.asStateFlow()

    init {
        // (the Community server of the 0.7.3 test builds is Dragon Net's own now: against PC, the PC port's service)
        runCatching {
            val f = File(paths.root, "match_url.txt")
            if (f.exists() && f.readText().contains("mitigo-rooms")) {
                f.delete()
                diary.info("online", "match_url.txt (mitigo-rooms) removed: that server is Dragon Net's now")
            }
        }
    }

    fun setMatchServer(url: String) {
        diary.info("online", "PC server: $url")
        OnlineStatus.choose(paths, url)
        _matchServer.value = OnlineStatus.current(paths)
        checkOnline()
    }

    fun checkOnline() {
        _online.value = OnlineState.Checking
        val mode = if (game == Game.BTBR) 0 else (_settings.value[OnlineStatus.MODE] ?: 0)
        viewModelScope.launch {
            val r = runCatching {
                when (game) {
                    Game.BT4 -> OnlineStatus.checkBt4(paths, BuildConfig.PORT_RELEASE)
                    Game.BTBR -> OnlineStatus.checkBtbr(paths, BuildConfig.PORT_RELEASE)
                    else -> OnlineStatus.check(paths, BuildConfig.PORT_RELEASE, mode)
                }
            }
            _online.value = r.getOrDefault(OnlineState.Unreachable)
            val label = when {
                game == Game.BT4 -> "BT4 Online"
                game == Game.BTBR -> "BTBR Online (v${OnlineStatus.BTBR_NET_VERSION})"
                mode == 0 -> "Dragon Net"
                else -> "PC"
            }
            diary.info("online", "$label: ${_online.value}" + (r.exceptionOrNull()?.let { " (${it.javaClass.simpleName}: ${it.message})" }
                ?: OnlineStatus.lastFailure?.takeIf { _online.value == OnlineState.Unreachable }?.let { " ($it)" } ?: ""))
        }
    }

    /** Whom online plays against: 0 Dragon Net (Android + Switch), 1 the PC (also chosen in the game's online screen). */
    fun setNetMode(mode: Int) {
        viewModelScope.launch(Dispatchers.IO) {
            diary.info("online", "play against: ${if (mode == 0) "Android + Switch (Dragon Net)" else "PC"}")
            settings.set(OnlineStatus.MODE, mode)
            _settings.value = settings.snapshot()
            withContext(Dispatchers.Main) { checkOnline() }
        }
    }

    /** A report the app saved in Downloads by itself (a problem it saw), to name and to share. */
    data class SavedLog(val uri: Uri, val name: String)

    private fun autoLog(): SavedLog? = runCatching { LogExport(getApplication(), paths).saveToDownloads() }
        .getOrNull()?.let { (uri, name) -> SavedLog(uri, name) }

    private val _lastRun = MutableStateFlow<LastRun.Report?>(null)
    /** Why the game's last run stopped, when its log says it did not end well (shown once, as a dialog). */
    val lastRun: StateFlow<LastRun.Report?> = _lastRun.asStateFlow()
    private val _lastRunLog = MutableStateFlow<SavedLog?>(null)
    /** The report saved for it in Downloads (made at once: players rarely export one themselves). */
    val lastRunLog: StateFlow<SavedLog?> = _lastRunLog.asStateFlow()

    fun checkLastRun() = viewModelScope.launch(Dispatchers.IO) {
        runCatching { LastRun.check(paths) }.getOrNull()?.let {
            // Revert ONLY THIS game's driver selection so the other 3 games keep their working drivers untouched
            if (it.problem == LastRun.Problem.DRIVER) runCatching {
                drivers.select(paths, null)
                _driver.value = null
                syncRendererForDriver(null)
            }
            diary.fail("game", "the last run ended badly: ${it.problem}: ${it.detail}")
            _lastRunLog.value = autoLog()
            _lastRun.value = it
        }
    }

    fun dismissLastRun() {
        _lastRun.value = null
    }

    /** A texture pack that could not be installed: why, and the report saved for it in Downloads (if an unexpected error). */
    data class TexFail(val reason: String, val log: SavedLog?, val title: Int = R.string.texfail_title, val showLog: Boolean = true)

    private val _texFail = MutableStateFlow<TexFail?>(null)
    val texFail: StateFlow<TexFail?> = _texFail.asStateFlow()

    fun dismissTexFail() {
        _texFail.value = null
    }

    private fun texFailed(e: Exception) {
        if (e is com.dfdx047.dragonrage.data.SplitZipIncompleteException) {
            diary.info("textures", "split zip needs all parts: ${e.message}")
            _texFail.value = TexFail(e.message ?: str(R.string.err_split_zip_pick_all), log = null, showLog = false)
            return
        }
        diary.fail("textures", "install failed", e)
        _texFail.value = TexFail(e.message ?: e.javaClass.simpleName, autoLog())
    }

    /** Anything else that failed (the ISO, a driver, a mod, an update): logged, the report saved in Downloads at once,
     *  and the dialog with "Send log". */
    private fun failed(title: Int, reason: String) {
        _texFail.value = TexFail(reason, autoLog(), title)
    }

    fun refreshPerf() = viewModelScope.launch(Dispatchers.IO) { _perf.value = runCatching { PerfReport.read(paths) }.getOrNull() }

    // ---- drivers from their authors' GitHub releases (Drivers page)

    sealed interface DriverList {
        data object Loading : DriverList
        data object Failed : DriverList
        data class Loaded(val releases: List<DriverRelease>) : DriverList
    }

    private val _driverLists = MutableStateFlow<Map<DriverSource, DriverList>>(emptyMap())
    override val driverLists: StateFlow<Map<DriverSource, DriverList>> = _driverLists.asStateFlow()

    override fun loadDrivers(source: DriverSource, again: Boolean) {
        val now = _driverLists.value[source]
        if (!again && (now is DriverList.Loaded || now is DriverList.Loading)) return
        _driverLists.value = _driverLists.value + (source to DriverList.Loading)
        viewModelScope.launch {
            val r = runCatching { DriverSources.releases(source) }
            _driverLists.value = _driverLists.value + (source to (r.getOrNull()?.let { DriverList.Loaded(it) } ?: DriverList.Failed))
        }
    }

    override fun downloadDriver(asset: DriverAsset, source: DriverSource?) = work(str(R.string.busy_driver_download), R.string.fail_driver_title) {
        diary.info("driver", "download (${source?.label ?: "custom"}): ${asset.url}")
        paths.temp.mkdirs()
        val safeAssetName = asset.name.replace(Regex("[^A-Za-z0-9._-]"), "_").ifBlank { "driver-${System.currentTimeMillis()}.zip" }
        val file = java.io.File(paths.temp, safeAssetName)
        try {
            Net.download(asset.url, file) { done, total ->
                setDetail(str(R.string.progress_downloading, formatBytes(done)) + if (total > 0) " / ${formatBytes(total)}" else "")
            }
            if (!Net.looksLikeZip(file)) throw IOException(str(R.string.err_download_not_zip))
            val d = drivers.importFile(file, sourceAuthor = source?.label, sourceFamily = source?.family?.name)
                ?: throw IOException(str(R.string.driver_bad_zip))
            drivers.select(paths, d.id)
            _drivers.value = drivers.list()
            _driver.value = d.id
            _driverRunStatus.value = null
            val switched = syncRendererForDriver(d.id)
            diary.info("driver", "downloaded and imported for ${game.id}: ${d.displayTitle} (${d.id})")
            say(
                if (switched) "Renderizador ajustado para Vulkan neste jogo para ativar ${d.displayTitle}"
                else str(R.string.driver_imported, d.displayTitle),
            )
        } finally {
            file.delete()
        }
    }

    init {
        viewModelScope.launch(Dispatchers.IO) {
            _gpuName.value = runCatching { Renderer.gpuName(paths) }.getOrDefault("")
            runCatching { Renderer.apply(settings, paths, hasCustomDriver = drivers.selected(paths) != null) }
            // Frame skipping is an option again, on as in 1.0: 1.1.0 forced it off on every start, and a fight a phone
            // could not draw in time then ran slow (78 to 88% on a Poco F7) where 1.0 left a picture out and kept the
            // game's speed. Turned on once for everyone, then left as the player sets it (Settings, side menu).
            if (settings.get(FRAME_SKIP_BACK, 0) == 0) {
                settings.set(EngineSettings.FRAME_SKIP, 1)
                settings.set(FRAME_SKIP_BACK, 1)
            }
            // Automatically apply the recommended GPU tier profile on first run so casual players
            // get stable 30 FPS out of the box without needing manual configuration.
            val p = GpuProfiles.profile(_gpuName.value)
            if (p != null && settings.get(EngineSettings.GPU_TIER, -1) == -1) {
                diary.info("gpu", "auto-applying tier ${p.tier} profile for ${_gpuName.value} (scale4=${p.scale4}, lite=${p.lite})")
                GpuProfiles.apply(p, settings)
            } else if (p != null && p.tier >= 3 && settings.get("dr_t3_zfg_mig", 0) == 0) {
                // One-shot migration for existing Tier 3/4 Auto installs off legacy interp=1 (Adreno 650 BTBR hang) to ZeroFG v1.3 + Early-Z + Fast Post-FX
                if (settings.get(EngineSettings.GPU_PRESET, -1) == GpuProfiles.Preset.AUTO.ordinal &&
                    settings.get(EngineSettings.INTERP, 0) == 1 &&
                    settings.get(EngineSettings.ZERO_FG, 0) == 0) {
                    diary.info("gpu", "migrating tier ${p.tier} Auto profile to ZeroFG v1.3 + Early-Z + Fast Post-FX")
                    GpuProfiles.apply(p, settings)
                }
                settings.set("dr_t3_zfg_mig", 1)
            }
            _settings.value = settings.snapshot()
            // the Tag Team's light graphics, offered once on a weak GPU (TagLiteDialog); stronger GPUs: nothing changes.
            // BT3 only: the Tag Team is BT3's mod (BT4's own settings file asked it again, about a mode BT4 does not have)
            if (game == Game.BT3 && GpuProfiles.tierOf(_gpuName.value) in 0..1 && settings.get(EngineSettings.TAG_LITE_ASKED, 0) == 0) {
                if (settings.get(EngineSettings.TAG_LITE, 0) != 0) settings.set(EngineSettings.TAG_LITE_ASKED, 1) else _tagLiteOffer.value = true
            }
            // the character select's look, asked once (BT3 and its Tag Team mode only: BT4 and BT2 have their own)
            if (game == Game.BT3 && settings.get(EngineSettings.SELECT_ASKED, 0) == 0) _selectStyleOffer.value = true
            _perf.value = runCatching { PerfReport.read(paths) }.getOrNull()
        }
        checkOnline()
    }

    fun setRenderer(choice: Int) = viewModelScope.launch(Dispatchers.IO) {
        settingsMutex.withLock {
            diary.info("settings", "renderer: $choice (0 automatic, 1 Vulkan, 2 OpenGL ES), GPU ${_gpuName.value}")
            settings.set(EngineSettings.RENDERER, choice)
            runCatching { Renderer.apply(settings, paths, hasCustomDriver = drivers.selected(paths) != null) }
            _settings.value = settings.snapshot()
        }
    }

    fun refreshAll() {
        viewModelScope.launch(Dispatchers.IO) {
            _netplayOptions.value = NetplayOptions.read(paths.gameData)
            _packs.value = packs.list()
            _charMods.value = mods.listCharacterMods()
            _mods.value = mods.listMods()
            _stages.value = mods.listExtras(ExtraKind.STAGE)
            _songs.value = mods.listExtras(ExtraKind.SONG)
            _scripts.value = mods.listScripts()
            _drivers.value = drivers.list()
            val selDriver = drivers.selected(paths)
            _driver.value = selDriver?.id
            _driverOptions.value = drivers.options(paths)
            _driverRunStatus.value = com.dfdx047.dragonrage.data.DriverLogCheck.inspect(File(paths.root, "bt3_log.txt"), selDriver)
            settingsMutex.withLock {
                settings.load()
                _settings.value = settings.snapshot()
            }
            _touch.value = touchStore.load() // (the game's own quick menu may have changed it)
        }
    }

    // ---- game data & non-blocking ISO verifier

    private val _isoWarning = MutableStateFlow<IsoCheckResult.Warning?>(null)
    val isoWarning: StateFlow<IsoCheckResult.Warning?> = _isoWarning.asStateFlow()

    fun checkAndInstallIso(uri: Uri) {
        if (installJob?.isActive == true) return
        viewModelScope.launch {
            _busy.value = Busy(str(R.string.step_checking), str(R.string.detail_finding))
            val res = try {
                IsoVerifier.verify(getApplication(), resolver, uri, game)
            } finally {
                _busy.value = null
            }
            when (res) {
                is IsoCheckResult.Ok -> {
                    diary.info("iso", "verifier ok: ${res.summary}")
                    say(res.summary)
                    installFromIso(uri)
                }
                is IsoCheckResult.Warning -> {
                    diary.warn("iso", "verifier warning: ${res.title} — ${res.detail}")
                    _isoWarning.value = res
                }
            }
        }
    }

    fun verifyIsoOnly(uri: Uri) {
        viewModelScope.launch {
            _busy.value = Busy(str(R.string.step_checking), str(R.string.detail_finding))
            val res = try {
                IsoVerifier.verify(getApplication(), resolver, uri, game)
            } finally {
                _busy.value = null
            }
            when (res) {
                is IsoCheckResult.Ok -> say("ISO verificada: ${res.summary}")
                is IsoCheckResult.Warning -> _isoWarning.value = res
            }
        }
    }

    fun confirmIsoWarning() {
        val w = _isoWarning.value ?: return
        _isoWarning.value = null
        if (w.canContinue) installFromIso(w.uri)
    }

    fun dismissIsoWarning() {
        _isoWarning.value = null
    }

    fun installFromIso(uri: Uri) {
        if (installJob?.isActive == true) return
        installJob = viewModelScope.launch {
            val started = System.currentTimeMillis()
            withContext(Dispatchers.IO) {
                diary.info("iso", "install from ${ActivityLog.describe(resolver, uri)}")
                diary.info("iso", "free space: ${paths.root.usableSpace / (1024 * 1024)} MB in ${paths.root}")
            }
            var step = ""
            try {
                val report: (InstallState.Working) -> Unit = {
                    _install.value = it
                    if (it.step != step) {
                        step = it.step
                        diary.info("iso", "step: ${it.step} (${it.detail})")
                    }
                }
                val done = if (bt4 != null) bt4.install(uri, report) else installer.install(uri, report = report)
                if (done.game == Game.BT2) { // a BT2 image picked here goes to the BT2 tab (Bt2ViewModel)
                    _install.value = installer.currentState()
                    say(str(R.string.msg_bt2_installed_tab))
                } else {
                    _install.value = done
                }
                diary.info("iso", "installed ${done.game}: ${done.files} files, ${done.bytes} bytes, modified image: ${done.modified}, " +
                    (if (done.damaged.isNotEmpty()) "DAMAGED: ${done.damaged.joinToString(",")}, " else "") +
                    "${(System.currentTimeMillis() - started) / 1000} s")
                say(str(R.string.msg_data_ready))
            } catch (e: CancellationException) {
                diary.warn("iso", "cancelled at: $step")
                // (BT3's data is only cleared when its own unpacking had begun: a cancelled BT2 copy leaves it as it was)
                withContext(Dispatchers.IO) { if (bt4 != null) bt4.uninstall() else if (!paths.installedMarker.exists()) installer.uninstall() }
                _install.value = bt4?.currentState() ?: installer.currentState()
                throw e
            } catch (e: GameDataInstaller.Stop) {
                val why = e.message ?: str(R.string.msg_error)
                diary.fail("iso", "refused at \"$step\": $why")
                _install.value = InstallState.Failed(why)
                withContext(Dispatchers.IO) { failed(R.string.fail_iso_title, why) }
            } catch (e: Exception) {
                val why = str(R.string.msg_iso_read_error, e.message ?: e.javaClass.simpleName)
                diary.fail("iso", "failed at \"$step\"", e)
                _install.value = InstallState.Failed(why)
                withContext(Dispatchers.IO) { failed(R.string.fail_iso_title, why) }
            }
        }
    }

    fun cancelInstall() {
        installJob?.cancel()
    }

    fun removeGameData() = viewModelScope.launch(Dispatchers.IO) {
        diary.info("iso", "game data removed by the player")
        if (bt4 != null) bt4.uninstall() else installer.uninstall()
        _install.value = InstallState.NotInstalled
    }

    fun dismissInstallError() {
        if (_install.value is InstallState.Failed) _install.value = bt4?.currentState() ?: installer.currentState()
    }

    // ---- texture packs

    fun freeSpaceBytes(): Long = packs.freeSpaceBytes()

    fun importTexturePack(uri: Uri) = importTexturePacks(listOf(uri))

    fun importTexturePacks(uris: List<Uri>) = work(str(R.string.busy_import_pack)) {
        try {
            diary.info("textures", "import (${uris.size} file(s)): ${uris.joinToString { ActivityLog.describe(resolver, it) }}")
            val p = packs.importMany(uris) { setDetail(it) }
            _packs.value = packs.list()
            diary.info("textures", "installed: ${p.name}, ${p.textures} textures")
            say(str(R.string.msg_pack_installed, p.name, p.textures))
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            texFailed(e)
        }
    }

    /** Downloads a multi-part split texture archive (e.g. BT4-HD-Light-v1.0.zip.001 + .002), extracts it, and deletes temp parts. */
    fun downloadSplitTexturePack(urls: List<String>, name: String, requiredBytes: Long) {
        if (urls.isEmpty() || urls.any { !it.trim().startsWith("https://") }) {
            say(str(R.string.err_https_only))
            return
        }
        work(str(R.string.busy_download_pack)) {
            val free = packs.freeSpaceBytes()
            if (requiredBytes > 0L && free < requiredBytes) {
                texFailed(IllegalArgumentException(str(R.string.err_no_space, formatBytes(requiredBytes), formatBytes(free))))
                return@work
            }
            val dir = File(paths.temp, "split-${System.currentTimeMillis()}").apply { mkdirs() }
            val parts = mutableListOf<File>()
            try {
                try {
                    urls.forEachIndexed { idx, rawUrl ->
                        val u = rawUrl.trim()
                        val partFile = File(dir, "%s.zip.%03d".format(java.util.Locale.ROOT, name.replace(' ', '_'), idx + 1))
                        Net.download(u, partFile) { done, total ->
                            val prefix = "Parte ${idx + 1}/${urls.size}: "
                            setDetail(prefix + str(R.string.progress_downloading, formatBytes(done)) + if (total > 0) " / ${formatBytes(total)}" else "")
                        }
                        diary.info("textures", "downloaded part ${idx + 1}/${urls.size} (${partFile.length()} bytes) from $u")
                        parts += partFile
                    }
                    val p = packs.importSplitFiles(name, parts) { d -> setDetail(d) }
                    _packs.value = packs.list()
                    diary.info("textures", "installed split pack: ${p.name}, ${p.textures} textures")
                    say(str(R.string.msg_pack_installed, p.name, p.textures))
                } catch (e: CancellationException) {
                    throw e
                } catch (e: Exception) {
                    texFailed(e)
                }
            } finally {
                dir.deleteRecursively()
            }
        }
    }

    fun setPackEnabled(pack: TexturePack, on: Boolean) = work(str(if (on) R.string.busy_pack_on else R.string.busy_pack_off)) {
        diary.info("textures", "${pack.name}: ${if (on) "on" else "off"}")
        packs.setEnabled(pack, on)
        _packs.value = packs.list()
    }

    fun deletePack(pack: TexturePack) = work(str(R.string.busy_pack_remove)) {
        diary.info("textures", "removed: ${pack.name}")
        packs.delete(pack)
        _packs.value = packs.list()
        say(str(R.string.msg_pack_removed, pack.name))
    }

    fun texturesUsedBytes(): Long = packs.totalUsedBytes()
    fun hasAnyTextureData(): Boolean = packs.hasAnyData()

    fun deleteAllTexturePacks() = work(str(R.string.busy_pack_remove)) {
        val freed = packs.deleteAll()
        diary.info("textures", "removed all textures & temp cache (${formatBytes(freed)})")
        _packs.value = packs.list()
        say("Todas as texturas foram apagadas (${formatBytes(freed)} liberados).")
    }

    private val _catalog = MutableStateFlow<CatalogState>(CatalogState.Loading)
    val catalog: StateFlow<CatalogState> = _catalog.asStateFlow()

    fun loadCatalog() {
        _catalog.value = CatalogState.Loading
        viewModelScope.launch {
            _catalog.value = runCatching { CatalogState.Loaded(TextureCatalog.load()) }.getOrDefault(CatalogState.Failed)
        }
    }

    /** Downloads a texture pack (.zip, https) and installs it like one picked from the files. */
    fun downloadTexturePack(url: String, name: String?) {
        val u = url.trim()
        if (!u.startsWith("https://")) {
            say(str(R.string.err_https_only))
            return
        }
        work(str(R.string.busy_download_pack)) {
            paths.temp.mkdirs()
            val file = File(paths.temp, "download-${System.currentTimeMillis()}.zip")
            try {
              try {
                Net.download(u, file) { done, total ->
                    setDetail(str(R.string.progress_downloading, formatBytes(done)) + if (total > 0) " / ${formatBytes(total)}" else "")
                }
                diary.info("textures", "downloaded ${file.length()} bytes from $u")
                if (!Net.looksLikeZip(file)) throw IOException(str(R.string.err_download_not_zip))
                val label = name ?: u.substringBefore('?').substringAfterLast('/').removeSuffix(".zip").ifBlank { "Texture pack" }
                packs.checkRoom(zipUnpackedSize { java.io.RandomAccessFile(file, "r").channel })
                val p = packs.importFrom(label, { file.inputStream() }) { d -> setDetail(d) }
                _packs.value = packs.list()
                diary.info("textures", "installed: ${p.name}, ${p.textures} textures")
                say(str(R.string.msg_pack_installed, p.name, p.textures))
              } catch (e: CancellationException) {
                throw e
              } catch (e: Exception) {
                texFailed(e)
              }
            } finally {
                file.delete()
            }
        }
    }

    // ---- app updates (GitHub releases)

    private val _update = MutableStateFlow<UpdateState>(UpdateState.Idle)
    val update: StateFlow<UpdateState> = _update.asStateFlow()
    private var updateFile: File? = null
    private var updateJob: Job? = null

    // (after the state above: properties are set up in order, and this reads _update)
    init {
        checkForUpdate(manual = false)
    }

    /** Looks for a newer version. At start it only speaks up when there is one; from About it also says "up to date". */
    fun checkForUpdate(manual: Boolean) {
        if (_update.value !is UpdateState.Idle) return
        _update.value = UpdateState.Checking
        viewModelScope.launch {
            val r = runCatching { AppUpdates.check(BuildConfig.VERSION_NAME, BuildConfig.VERSION_CODE) }
            val info = r.getOrNull()
            r.exceptionOrNull()?.let {
                // (no internet at start is the usual case on a handheld, not a problem to look at in a log: 16 phones reported it)
                if (it is java.net.UnknownHostException) diary.info("update", "no internet: not checked")
                else diary.warn("update", "check failed: ${it.javaClass.simpleName}: ${it.message}")
            }
            // (the version only: the whole UpdateInfo carries the release notes, ~115 lines a start, and filled the exported diary)
            if (info != null) {
                diary.info("update", "available: ${info.version}${if (info.nightly) " (nightly)" else ""}, ${info.size} bytes")
                UpdateNotifier.notifyUpdateAvailable(getApplication(), info.version)
            }
            _update.value = if (info != null) UpdateState.Available(info) else UpdateState.Idle
            if (manual && info == null) say(str(if (r.isSuccess) R.string.update_none else R.string.update_check_failed))
        }
    }

    fun applyOnboardingHardware(isSnapdragon: Boolean) = viewModelScope.launch(Dispatchers.IO) {
        settingsMutex.withLock {
            if (isSnapdragon) {
                settings.setAll(
                    mapOf(
                        EngineSettings.RENDERER to Renderer.VULKAN,
                        EngineSettings.SCALE to 2,
                        EngineSettings.SCALE4 to 8,
                        EngineSettings.ZERO_FG to 2,
                        EngineSettings.ZERO_FG_PROFILE to 1, // Balanced
                        EngineSettings.INTERP to 0,
                        EngineSettings.FRAG_DEPTH to 0,
                        EngineSettings.FAST_POSTFX to 1,
                    ),
                )
                runCatching { Renderer.apply(settings, paths, hasCustomDriver = drivers.selected(paths) != null) }
                diary.info("onboarding", "applied Snapdragon/Adreno defaults (Vulkan, 2x, ZeroFG 2x Balanced)")
                say("Perfil Snapdragon (Adreno) aplicado: Vulkan + ZeroFG 2.0 Equilibrado.")
            } else {
                settings.setAll(
                    mapOf(
                        EngineSettings.RENDERER to Renderer.OPENGL,
                        EngineSettings.SCALE to 1,
                        EngineSettings.SCALE4 to 4,
                        EngineSettings.ZERO_FG to 0, // ZeroFG is Vulkan-only
                        EngineSettings.INTERP to 0,
                        EngineSettings.FRAG_DEPTH to 0,
                        EngineSettings.FAST_POSTFX to 1,
                    ),
                )
                runCatching { Renderer.apply(settings, paths, hasCustomDriver = drivers.selected(paths) != null) }
                diary.info("onboarding", "applied Mali defaults (OpenGL ES, 1x, Fast Post-FX)")
                say("Perfil Mali/Exynos aplicado: OpenGL ES estável + 1x + Fast Post-FX.")
            }
            _settings.value = settings.snapshot()
        }
    }

    fun reopenOnboarding() = ui.setOnboardingDone(false)
    fun finishOnboarding() = ui.setOnboardingDone(true)

    fun testUpdateNotification() {
        val posted = UpdateNotifier.notifyUpdateAvailable(getApplication(), BuildConfig.VERSION_NAME)
        say(if (posted) "Notificação de atualização enviada para a barra do Android!" else "Ative a permissão de notificações do Android para receber avisos de atualização.")
    }

    fun dismissUpdate() {
        if (_update.value is UpdateState.Available || _update.value is UpdateState.NeedPermission) _update.value = UpdateState.Idle
    }

    fun cancelUpdate() {
        updateJob?.cancel()
        _update.value = UpdateState.Idle
    }

    fun startUpdate() {
        val info = (_update.value as? UpdateState.Available)?.info ?: return
        val app = getApplication<Application>()
        updateJob = viewModelScope.launch {
            _update.value = UpdateState.Downloading(info, 0, info.size)
            diary.info("update", "download: ${info.apkUrl}")
            try {
                val dir = File(app.cacheDir, "updates").apply { deleteRecursively(); mkdirs() }
                val f = File(dir, "DragonRage-update.apk")
                Net.download(info.apkUrl, f) { d, t -> _update.value = UpdateState.Downloading(info, d, if (t > 0) t else info.size) }
                val pkg = app.packageManager.getPackageArchiveInfo(f.path, 0)?.packageName
                if (pkg != app.packageName) throw IOException(str(R.string.update_bad_apk))
                updateFile = f
                diary.info("update", "downloaded ${f.length()} bytes")
                installUpdate(info)
            } catch (e: CancellationException) {
                throw e
            } catch (e: Exception) {
                _update.value = UpdateState.Idle
                diary.fail("update", "failed", e)
                withContext(Dispatchers.IO) { failed(R.string.fail_update_title, str(R.string.update_failed, e.message ?: e.javaClass.simpleName)) }
            }
        }
    }

    /** Hands the APK to the system installer, or asks first for the "install unknown apps" permission. */
    private fun installUpdate(info: com.dfdx047.dragonrage.data.UpdateInfo) {
        val app = getApplication<Application>()
        val f = updateFile ?: return
        if (!app.packageManager.canRequestPackageInstalls()) {
            _update.value = UpdateState.NeedPermission(info)
            return
        }
        val uri = FileProvider.getUriForFile(app, "${app.packageName}.files", f)
        app.startActivity(
            Intent(Intent.ACTION_VIEW).setDataAndType(uri, "application/vnd.android.package-archive")
                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_ACTIVITY_NEW_TASK),
        )
        _update.value = UpdateState.Idle
    }

    fun openInstallPermission() {
        val app = getApplication<Application>()
        app.startActivity(
            Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:${app.packageName}")).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
        )
    }

    /** Back from the settings screen: if the permission is on now, the install goes ahead. */
    fun resumeUpdate() {
        val s = _update.value
        if (s is UpdateState.NeedPermission && getApplication<Application>().packageManager.canRequestPackageInstalls()) installUpdate(s.info)
    }

    // ---- mods, characters, stages, songs, scripts

    fun importMod(uris: List<Uri>, preferCharacter: Boolean = false, convertAudioToAdx: Boolean = false) = work(str(R.string.busy_import_mods), R.string.fail_mod_title) {
        var mods0 = 0
        var chars0 = 0
        var stages0 = 0
        var songs0 = 0
        var scripts0 = 0
        var textures0 = 0
        for (uri in uris) {
            diary.info("mods", "import (preferChar=$preferCharacter, convAdx=$convertAudioToAdx): ${ActivityLog.describe(resolver, uri)}")
            when (val r = mods.import(uri, preferCharacter = preferCharacter, convertAudioToAdx = convertAudioToAdx) { setDetail(it) }) {
                is ImportResult.Mod -> mods0++
                is ImportResult.Character -> chars0++
                is ImportResult.Extras -> if (r.kind == ExtraKind.STAGE) stages0 += r.count else songs0 += r.count
                is ImportResult.Textures -> textures0 += r.count
                is ImportResult.Scripts -> scripts0 += r.count
            }
        }
        refreshMods()
        if (textures0 > 0) refreshAll()
        diary.info("mods", "added: $chars0 characters, $mods0 mods, $stages0 stages, $songs0 songs, $textures0 textures, $scripts0 scripts")
        say(str(R.string.msg_added, listOfNotNull(
            chars0.takeIf { it > 0 }?.let { str(R.string.count_characters, it) },
            mods0.takeIf { it > 0 }?.let { str(R.string.count_mods, it) },
            stages0.takeIf { it > 0 }?.let { str(R.string.count_stages, it) },
            songs0.takeIf { it > 0 }?.let { str(R.string.count_songs, it) },
            textures0.takeIf { it > 0 }?.let { "$it textura(s)" },
            scripts0.takeIf { it > 0 }?.let { str(R.string.count_scripts, it) },
        ).joinToString(", ")))
    }

    fun setCharacterEnabled(mod: CharacterMod, on: Boolean) = work(str(R.string.busy_apply_mods), R.string.fail_mod_title) {
        diary.info("mods", "character ${mod.name}: ${if (on) "on" else "off"}")
        mods.setCharacterEnabled(mod, on) { setDetail(it) }
        refreshMods()
    }

    fun deleteCharacter(mod: CharacterMod) = work(str(R.string.busy_remove_mod)) {
        diary.info("mods", "character removed: ${mod.name}")
        mods.deleteCharacter(mod) { setDetail(it) }
        refreshMods()
        say(str(R.string.msg_mod_removed, mod.name))
    }

    fun setScriptEnabled(mod: com.dfdx047.dragonrage.data.ScriptMod, on: Boolean) = work(str(R.string.busy_apply_mods), R.string.fail_mod_title) {
        diary.info("mods", "script ${mod.folder}: ${if (on) "on" else "off"}")
        mods.setScriptEnabled(mod, on)
        refreshMods()
    }

    fun setModEnabled(mod: FileMod, on: Boolean) = work(str(R.string.busy_apply_mods), R.string.fail_mod_title) {
        diary.info("mods", "${mod.name}: ${if (on) "on" else "off"}")
        mods.setEnabled(mod, on) { setDetail(it) }
        refreshMods()
    }

    fun moveMod(mod: FileMod, delta: Int) = work(str(R.string.busy_reorder_mods)) {
        mods.move(mod, delta) { setDetail(it) }
        refreshMods()
    }

    fun deleteMod(mod: FileMod) = work(str(R.string.busy_remove_mod)) {
        diary.info("mods", "removed: ${mod.name}")
        mods.delete(mod) { setDetail(it) }
        refreshMods()
        say(str(R.string.msg_mod_removed, mod.name))
    }

    fun renameExtra(kind: ExtraKind, item: ExtraItem, name: String) = work(str(R.string.busy_rename)) {
        mods.rename(kind, item, name)
        refreshMods()
    }

    fun deleteExtra(kind: ExtraKind, item: ExtraItem) = work(str(R.string.busy_remove)) {
        mods.deleteExtra(kind, item)
        refreshMods()
    }

    fun deleteScript(mod: com.dfdx047.dragonrage.data.ScriptMod) = work(str(R.string.busy_remove)) {
        diary.info("mods", "script removed: ${mod.folder}")
        mods.deleteScript(mod)
        refreshMods()
    }

    private fun refreshMods() {
        _charMods.value = mods.listCharacterMods()
        _mods.value = mods.listMods()
        _stages.value = mods.listExtras(ExtraKind.STAGE)
        _songs.value = mods.listExtras(ExtraKind.SONG)
        _scripts.value = mods.listScripts()
    }

    // ---- settings

    /** One-tap graphics preset (Auto / Ultra Light / Balanced / Quality) for casual & power users. */
    fun applyGraphicsPreset(preset: GpuProfiles.Preset) = viewModelScope.launch(Dispatchers.IO) {
        settingsMutex.withLock {
            val gpu = _gpuName.value
            diary.info("settings", "applied preset $preset for GPU $gpu")
            GpuProfiles.applyPreset(preset, gpu, settings)
            _settings.value = settings.snapshot()
        }
        say(str(R.string.gpu_opt_done))
    }

    /** Atomically applies a GPU benchmark recommendation in a single serialized write. */
    fun applyBenchmarkRecommendation(res: com.dfdx047.dragonrage.data.GpuBenchmark.Result) = viewModelScope.launch(Dispatchers.IO) {
        settingsMutex.withLock {
            val gpu = _gpuName.value
            diary.info("settings", "applied GPU benchmark rec: renderer=${res.recommendedRenderer}, scale4=${res.recommendedScale4}, preset=${res.recommendedPreset}")
            GpuProfiles.applyPreset(res.recommendedPreset, gpu, settings)
            val overrides = linkedMapOf(
                EngineSettings.RENDERER to res.recommendedRenderer,
                EngineSettings.SCALE4 to res.recommendedScale4,
                EngineSettings.SCALE to (res.recommendedScale4 + 2) / 4,
                EngineSettings.FAST_POSTFX to if (res.recommendedFastPostFx) 1 else 0,
                EngineSettings.DRS to if (res.recommendedDrs) 1 else 0,
                EngineSettings.LITE to if (res.recommendedLite) 1 else 0,
                EngineSettings.DYNAMIC_START to 0,
            )
            if (res.recommendedLite) {
                overrides[EngineSettings.GLOW] = 0
                overrides[EngineSettings.GLARE] = 0
            }
            settings.setAll(overrides)
            runCatching { Renderer.apply(settings, paths, hasCustomDriver = drivers.selected(paths) != null) }
            val matched = GpuProfiles.activePreset(gpu, settings.snapshot(), ignoreSaved = true)
            settings.set(EngineSettings.GPU_PRESET, matched)
            _settings.value = settings.snapshot()
        }
        say(str(R.string.gpu_opt_done))
    }

    /** Atomically writes a batch of settings (e.g. Complete Remaster presets) under the settings mutex. */
    fun settingsBatch(entries: Map<String, Int>) = viewModelScope.launch(Dispatchers.IO) {
        settingsMutex.withLock {
            settings.setAll(entries)
            if (entries.keys.any { it in GpuProfiles.PRESET_KEYS }) {
                val matched = GpuProfiles.activePreset(_gpuName.value, settings.snapshot(), ignoreSaved = true)
                settings.set(EngineSettings.GPU_PRESET, matched)
            }
            _settings.value = settings.snapshot()
        }
    }

    /** Lite mode: on, it also sets the glow and the glare to 0 (the chains at 0 are left out); off, it leaves them. */
    fun setLite(on: Boolean) = viewModelScope.launch(Dispatchers.IO) {
        settingsMutex.withLock {
            val batch = linkedMapOf(EngineSettings.LITE to if (on) 1 else 0)
            if (on) {
                batch[EngineSettings.GLOW] = 0
                batch[EngineSettings.GLARE] = 0
            }
            settings.setAll(batch)
            val matched = GpuProfiles.activePreset(_gpuName.value, settings.snapshot(), ignoreSaved = true)
            settings.set(EngineSettings.GPU_PRESET, matched)
            _settings.value = settings.snapshot()
        }
    }

    fun setting(name: String, value: Int) {
        viewModelScope.launch(Dispatchers.IO) {
            settingsMutex.withLock {
                val batch = linkedMapOf(name to value)
                // Smooth motion (interp) and ZeroFG are alternative frame-multiplication modes: enabling one turns off the other
                if (name == EngineSettings.ZERO_FG && value > 0) batch[EngineSettings.INTERP] = 0
                else if (name == EngineSettings.INTERP && value > 0) batch[EngineSettings.ZERO_FG] = 0
                settings.setAll(batch)
                if (name in GpuProfiles.PRESET_KEYS) {
                    val matched = GpuProfiles.activePreset(_gpuName.value, settings.snapshot(), ignoreSaved = true)
                    settings.set(EngineSettings.GPU_PRESET, matched)
                }
                _settings.value = settings.snapshot()
            }
        }
    }

    fun setTheme(mode: ThemeMode) = ui.setTheme(mode)

    /** The app's language ("" = the system's), through Android's per-app language (13 and newer). */
    val canPickLanguage = Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU

    fun language(): String =
        if (canPickLanguage) getApplication<Application>().getSystemService(LocaleManager::class.java).applicationLocales.toLanguageTags()
        else ""

    fun setLanguage(tag: String) {
        if (canPickLanguage) {
            getApplication<Application>().getSystemService(LocaleManager::class.java).applicationLocales = LocaleList.forLanguageTags(tag)
        }
    }
    fun setDynamicColor(on: Boolean) = ui.setDynamic(on)

    // ---- launch

    fun play() = play(bootOnline = false)

    fun playOnline() = play(bootOnline = true)

    fun play(bootOnline: Boolean) {
        // Dragon Rage's renderer on a weak GPU with no resolution chosen (the GPU offer declined or closed): 1x, not the
        // engine's 2x. Mi A3 (Adreno 610), a fight at 2x: 35 ms a picture waiting for the GPU, 20 % speed; at 1x under 1 ms.
        if (game == Game.BT4 && GpuProfiles.tierOf(_gpuName.value) in 0..1 &&
            _settings.value[EngineSettings.SCALE4] == null) {
            settings.set(EngineSettings.SCALE4, 4)
            settings.set(EngineSettings.SCALE, 1)
            _settings.value = settings.snapshot()
        }
        if (game == Game.BT4 && _install.value is InstallState.Installed && GpuProfiles.weakChip(_gpuName.value)) {
            android.widget.Toast.makeText(getApplication(), str(R.string.bt4_weak_cpu), android.widget.Toast.LENGTH_LONG).show()
        }
        when {
            _install.value !is InstallState.Installed -> say(str(R.string.msg_install_first))
            !engineAvailable -> say(str(R.string.msg_no_engine))
            else -> diary.info(
                "game",
                "started (renderer ${_settings.value[EngineSettings.RENDERER] ?: 0}" +
                    when (game) {
                        Game.BT4 -> ", BT4decomp"
                        Game.BTBR -> ", BTBR (libbtbr.so)"
                        else -> ""
                    } +
                    (if (bootOnline) ", direct-online" else "") +
                    ", online ${if ((_settings.value[OnlineStatus.MODE] ?: 0) == 0) "Dragon Net" else "PC"})",
            ).let {
                val targetActivity = when (game) {
                    Game.BT4 -> com.dfdx047.dragonrage.engine.Bt4Activity::class.java
                    Game.BTBR -> com.dfdx047.dragonrage.engine.BtbrActivity::class.java
                    else -> com.dfdx047.dragonrage.engine.GameActivity::class.java
                }
                getApplication<android.app.Application>().startActivity(
                    android.content.Intent(getApplication(), targetActivity)
                        .putExtra(com.dfdx047.dragonrage.engine.GameActivity.EXTRA_BOOT_ONLINE, bootOnline)
                        .addFlags(android.content.Intent.FLAG_ACTIVITY_NEW_TASK),
                )
            }
        }
    }

    /** A "Play" icon for the home screen: it starts the game without opening the launcher (PlayShortcutActivity). */
    fun createPlayShortcut() {
        val app = getApplication<Application>()
        if (!androidx.core.content.pm.ShortcutManagerCompat.isRequestPinShortcutSupported(app)) {
            say(str(R.string.shortcut_unsupported))
            return
        }
        val info = androidx.core.content.pm.ShortcutInfoCompat.Builder(app, "play-pinned")
            .setShortLabel(str(R.string.app_name))
            .setLongLabel(str(R.string.shortcut_play_long))
            .setIcon(androidx.core.graphics.drawable.IconCompat.createWithResource(app, R.mipmap.ic_launcher))
            .setIntent(
                android.content.Intent(app, com.dfdx047.dragonrage.PlayShortcutActivity::class.java)
                    .setAction(android.content.Intent.ACTION_VIEW),
            )
            .build()
        if (androidx.core.content.pm.ShortcutManagerCompat.requestPinShortcut(app, info, null)) say(str(R.string.shortcut_asked))
    }

    // ---- helpers

    private fun str(id: Int, vararg args: Any): String = getApplication<Application>().getString(id, *args)

    private fun say(text: String) {
        _messages.tryEmit(text)
    }

    private fun setDetail(text: String) {
        _busy.value = _busy.value?.copy(detail = text)
    }

    private fun work(title: String, failTitle: Int = 0, block: suspend () -> Unit) {
        if (_busy.value != null) {
            say(str(R.string.msg_wait))
            return
        }
        viewModelScope.launch(Dispatchers.IO) {
            _busy.value = Busy(title)
            try {
                block()
            } catch (e: CancellationException) {
                throw e
            } catch (e: Exception) {
                diary.fail("work", "\"$title\" failed", e)
                val why = e.message ?: "${str(R.string.msg_error)}: ${e.javaClass.simpleName}"
                if (failTitle != 0) failed(failTitle, why) else say(why)
            } finally {
                _busy.value = null
            }
        }
    }

    companion object {
        private const val FRAME_SKIP_BACK = "dr_fskip_back"

        /** The view model of one game (MainActivity keeps one per game: switching does not mix their folders). */
        fun factory(app: Application, game: Game) = object : androidx.lifecycle.ViewModelProvider.Factory {
            @Suppress("UNCHECKED_CAST")
            override fun <T : androidx.lifecycle.ViewModel> create(modelClass: Class<T>): T = AppViewModel(app, game) as T
        }
    }
}

package com.dfdx047.dragonrage.engine

import android.app.Activity
import android.content.ClipData
import android.content.ClipboardManager
import android.os.Handler
import android.os.Looper
import android.view.ViewGroup
import android.view.inputmethod.InputMethodManager
import android.widget.Toast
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
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.Button
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.platform.ViewCompositionStrategy
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardCapitalization
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.setViewTreeLifecycleOwner
import androidx.lifecycle.setViewTreeViewModelStoreOwner
import androidx.savedstate.setViewTreeSavedStateRegistryOwner
import com.dfdx047.dragonrage.data.Bt2Online
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.GamePaths
import com.dfdx047.dragonrage.data.LauncherInputMode
import com.dfdx047.dragonrage.data.UiPrefs
import com.dfdx047.dragonrage.ui.components.LauncherController
import com.dfdx047.dragonrage.ui.components.LocalLauncherController
import com.dfdx047.dragonrage.ui.components.LocalLauncherUi
import com.dfdx047.dragonrage.ui.components.gamepadFocusRing
import com.dfdx047.dragonrage.ui.theme.DragonRageTheme
import java.io.File
import java.util.UUID

/**
 * 100% Jetpack Compose overlay for BT2's Online Mode screens (Scouter Green theme).
 * Preserves the exact file protocol in <bt2Root>/user/:
 * online_name, online_local, online_role, online_peer, online_link, online_nat, online_back, online_restart, online_match.
 * Responsive across 16:9, Ultrawide (20:9/21:9), and 1:1 (RG Cube).
 */
class Bt2OnlineOverlay(private val activity: Activity, private val paths: GamePaths) {
    private val handler = Handler(Looper.getMainLooper())
    private val dir = File(paths.bt2Root, "user")
    private val file = File(dir, "online_name")
    private val who = UUID.randomUUID().toString().replace("-", "").take(16)
    private val owner = OverlayLifecycleOwner()

    private data class PanelState(
        val visible: Boolean = false,
        val title: String = "",
        val code: String = "",
        val detail: String = "",
        val spinner: Boolean = false,
        val error: Boolean = false,
    )

    private var nameText by mutableStateOf("")
    private var showNameBox by mutableStateOf(false)
    private var panelState by mutableStateOf(PanelState())
    private var joinDialogSession by mutableStateOf<Session?>(null)
    private var matchP1 by mutableStateOf("")
    private var matchP2 by mutableStateOf("")
    private var showMatchNames by mutableStateOf(false)

    private inner class Session(val kind: Int) {
        @Volatile var cancelled = false
        @Volatile var peerName = ""
        @Volatile var shown = ""
        @Volatile var room: Bt2Online.Room? = null
        val base = Bt2Online.url(paths)
    }

    private var layout: ViewGroup? = null
    private var composeView: ComposeView? = null
    private var session: Session? = null
    private var matchShown = ""
    @Volatile private var paused = false

    private val tick = object : Runnable {
        override fun run() {
            update()
            handler.postDelayed(this, 250)
        }
    }

    /** The name the player chose, or null when none was typed yet. */
    fun name(): String? = runCatching { file.readText().trim() }.getOrNull()?.takeIf { it.isNotEmpty() }

    fun start(into: ViewGroup) {
        layout = into
        if (nameText.isEmpty()) nameText = name().orEmpty()
        ensureComposeAttached(into)
        paused = false
        handler.removeCallbacks(tick)
        handler.post(tick)
    }

    fun pause() {
        paused = true
        handler.removeCallbacks(tick)
    }

    fun stop() {
        handler.removeCallbacks(tick)
        endSession()
        showNameBox = false
        showMatchNames = false
        panelState = PanelState()
        joinDialogSession = null
        composeView?.let { v -> runCatching { (v.parent as? ViewGroup)?.removeView(v) } }
        composeView = null
    }

    private fun ensureComposeAttached(parent: ViewGroup) {
        if (composeView != null) return
        activity.window.decorView.apply {
            setViewTreeLifecycleOwner(owner)
            setViewTreeSavedStateRegistryOwner(owner)
            setViewTreeViewModelStoreOwner(owner)
        }
        val controller = (activity as? GameActivity)?.overlayController ?: LauncherController()
        val uiPrefs = UiPrefs.get(activity)
        val cv = ComposeView(activity).apply {
            setViewTreeLifecycleOwner(owner)
            setViewTreeSavedStateRegistryOwner(owner)
            setViewTreeViewModelStoreOwner(owner)
            setViewCompositionStrategy(ViewCompositionStrategy.DisposeOnDetachedFromWindow)
            // Do NOT intercept touches/focus on the full-screen canvas unless a Compose child handles them.
            isClickable = false
            isFocusable = false
            setContent {
                val rawUi by uiPrefs.state.collectAsStateWithLifecycle()
                val (sharedTheme, sharedDynamic) = remember { UiPrefs.readSharedTheme(activity) }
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
                    DragonRageTheme(mode = sharedTheme, dynamicColor = sharedDynamic, game = Game.BT2) {
                        Bt2OnlineComposeContent()
                    }
                }
            }
        }
        composeView = cv
        parent.addView(cv, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
    }

    @Composable
    private fun Bt2OnlineComposeContent() {
        val scheme = MaterialTheme.colorScheme
        val focusManager = LocalFocusManager.current

        Box(modifier = Modifier.fillMaxSize().safeDrawingPadding()) {
            // 1. Online match P1 & P2 name badges under top health bars (safe margins for 16:9, Ultrawide, 1:1)
            if (showMatchNames && (matchP1.isNotEmpty() || matchP2.isNotEmpty())) {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .align(Alignment.TopCenter)
                        .padding(horizontal = 16.dp, vertical = 48.dp),
                    horizontalArrangement = Arrangement.SpaceBetween,
                ) {
                    if (matchP1.isNotEmpty()) {
                        MatchNameBadge(text = matchP1, accent = scheme.primary)
                    } else {
                        Spacer(Modifier.size(1.dp))
                    }
                    if (matchP2.isNotEmpty()) {
                        MatchNameBadge(text = matchP2, accent = scheme.secondary)
                    }
                }
            }

            // 2. Top-right online name input pill (states 1 & 2)
            if (showNameBox) {
                Surface(
                    modifier = Modifier
                        .align(Alignment.TopEnd)
                        .padding(top = 8.dp, end = 12.dp)
                        .widthIn(min = 160.dp, max = 230.dp),
                    shape = RoundedCornerShape(16.dp),
                    color = Color(0xDC081712),
                    border = BorderStroke(1.5.dp, scheme.primary.copy(alpha = 0.85f)),
                    shadowElevation = 8.dp,
                ) {
                    OutlinedTextField(
                        value = nameText,
                        onValueChange = { raw ->
                            val filtered = raw.filter { it.code in 0x20..0x7e }.take(MAX_NAME)
                            nameText = filtered
                            save(filtered)
                        },
                        singleLine = true,
                        placeholder = {
                            Text(
                                Bt2Online.tr("Your online name", "Seu nome online", "Tu nombre en línea"),
                                fontSize = 12.sp,
                                color = Color(0xAA9ED8B8),
                                maxLines = 1,
                                overflow = TextOverflow.Ellipsis,
                            )
                        },
                        textStyle = TextStyle(
                            color = Color.White,
                            fontSize = 13.sp,
                            fontWeight = FontWeight.Bold,
                        ),
                        keyboardOptions = KeyboardOptions(
                            keyboardType = KeyboardType.Text,
                            imeAction = ImeAction.Done,
                            autoCorrectEnabled = false,
                        ),
                        keyboardActions = KeyboardActions(
                            onDone = {
                                focusManager.clearFocus()
                                commit()
                            }
                        ),
                        colors = OutlinedTextFieldDefaults.colors(
                            focusedBorderColor = Color.Transparent,
                            unfocusedBorderColor = Color.Transparent,
                            cursorColor = scheme.primary,
                            focusedTextColor = Color.White,
                            unfocusedTextColor = Color.White,
                        ),
                        modifier = Modifier.fillMaxWidth(),
                    )
                }
            }

            // 3. Status / room code card (states 11..16)
            val p = panelState
            if (p.visible && joinDialogSession == null) {
                Surface(
                    modifier = Modifier
                        .align(Alignment.CenterStart)
                        .padding(start = 24.dp, end = 24.dp)
                        .widthIn(min = 240.dp, max = 420.dp)
                        .clickable(enabled = p.code.isNotEmpty()) {
                            if (p.code.isNotEmpty()) {
                                (activity.getSystemService(Activity.CLIPBOARD_SERVICE) as? ClipboardManager)
                                    ?.setPrimaryClip(ClipData.newPlainText("sala", p.code))
                                Toast.makeText(
                                    activity,
                                    Bt2Online.tr("Code copied", "Código copiado", "Código copiado"),
                                    Toast.LENGTH_SHORT,
                                ).show()
                            }
                        },
                    shape = RoundedCornerShape(20.dp),
                    color = Color(0xE6081812),
                    border = BorderStroke(1.8.dp, if (p.error) scheme.error else scheme.primary),
                    shadowElevation = 12.dp,
                ) {
                    Column(
                        modifier = Modifier.padding(horizontal = 18.dp, vertical = 16.dp),
                        horizontalAlignment = Alignment.CenterHorizontally,
                        verticalArrangement = Arrangement.spacedBy(8.dp),
                    ) {
                        Text(
                            text = p.title,
                            fontSize = 17.sp,
                            fontWeight = FontWeight.Bold,
                            color = if (p.error) Color(0xFFFF968C) else Color.White,
                            textAlign = TextAlign.Center,
                        )
                        if (p.code.isNotEmpty()) {
                            Text(
                                text = p.code,
                                fontSize = 36.sp,
                                fontWeight = FontWeight.ExtraBold,
                                fontFamily = FontFamily.Monospace,
                                letterSpacing = 4.sp,
                                color = Color(0xFFFFD640),
                                textAlign = TextAlign.Center,
                            )
                        }
                        if (p.spinner) {
                            CircularProgressIndicator(
                                modifier = Modifier.size(30.dp),
                                color = scheme.primary,
                                strokeWidth = 3.dp,
                            )
                        }
                        if (p.detail.isNotEmpty()) {
                            Text(
                                text = p.detail,
                                fontSize = 13.sp,
                                color = Color(0xFFD2EEDB),
                                textAlign = TextAlign.Center,
                                lineHeight = 18.sp,
                            )
                        }
                    }
                }
            }

            // 4. Join Room modal dialog (state 12) - Scouter Green Jetpack Compose modal
            val activeJoin = joinDialogSession
            if (activeJoin != null) {
                var typedCode by remember(activeJoin) { mutableStateOf("") }
                val requester = remember { FocusRequester() }
                LaunchedEffect(activeJoin) {
                    runCatching { requester.requestFocus() }
                }
                fun submitJoin() {
                    val code = typedCode.trim().uppercase()
                    joinDialogSession = null
                    hideKeyboardAndRestoreFocus()
                    if (code.isEmpty() || activeJoin.cancelled) {
                        back()
                        return
                    }
                    say(
                        Bt2Online.tr("Joining room $code…", "Entrando na sala $code…", "Entrando en la sala $code…"),
                        spinner = true,
                    )
                    Thread { runCatching { work(activeJoin, code) } }.start()
                }
                fun cancelJoin() {
                    joinDialogSession = null
                    hideKeyboardAndRestoreFocus()
                    back()
                }

                Box(
                    modifier = Modifier
                        .fillMaxSize()
                        .background(Color.Black.copy(alpha = 0.68f))
                        .clickable(onClick = ::cancelJoin),
                    contentAlignment = Alignment.Center,
                ) {
                    Surface(
                        modifier = Modifier
                            .padding(20.dp)
                            .widthIn(min = 280.dp, max = 380.dp)
                            .clickable(enabled = false, onClick = {}),
                        shape = RoundedCornerShape(20.dp),
                        color = Color(0xF5091B14),
                        border = BorderStroke(1.8.dp, scheme.primary),
                        shadowElevation = 14.dp,
                    ) {
                        Column(
                            modifier = Modifier.padding(18.dp),
                            verticalArrangement = Arrangement.spacedBy(12.dp),
                            horizontalAlignment = Alignment.CenterHorizontally,
                        ) {
                            Text(
                                text = Bt2Online.tr("Join a room", "Entrar em uma sala", "Entrar en una sala"),
                                fontSize = 17.sp,
                                fontWeight = FontWeight.Bold,
                                color = Color.White,
                            )
                            OutlinedTextField(
                                value = typedCode,
                                onValueChange = { raw ->
                                    typedCode = raw.uppercase().filter { it.isLetterOrDigit() }.take(8)
                                },
                                singleLine = true,
                                placeholder = {
                                    Text(
                                        Bt2Online.tr("Room code", "Código da sala", "Código de la sala"),
                                        color = Color(0x99A5D6B7),
                                        textAlign = TextAlign.Center,
                                        modifier = Modifier.fillMaxWidth(),
                                    )
                                },
                                textStyle = TextStyle(
                                    color = Color(0xFFFFD640),
                                    fontSize = 24.sp,
                                    fontWeight = FontWeight.Bold,
                                    fontFamily = FontFamily.Monospace,
                                    textAlign = TextAlign.Center,
                                    letterSpacing = 3.sp,
                                ),
                                keyboardOptions = KeyboardOptions(
                                    capitalization = KeyboardCapitalization.Characters,
                                    keyboardType = KeyboardType.Ascii,
                                    imeAction = ImeAction.Done,
                                    autoCorrectEnabled = false,
                                ),
                                keyboardActions = KeyboardActions(onDone = { submitJoin() }),
                                colors = OutlinedTextFieldDefaults.colors(
                                    focusedBorderColor = scheme.primary,
                                    unfocusedBorderColor = scheme.primary.copy(alpha = 0.5f),
                                    cursorColor = scheme.primary,
                                ),
                                modifier = Modifier.fillMaxWidth().focusRequester(requester),
                            )
                            Row(
                                modifier = Modifier.fillMaxWidth(),
                                horizontalArrangement = Arrangement.spacedBy(10.dp),
                            ) {
                                OutlinedButton(
                                    onClick = ::cancelJoin,
                                    modifier = Modifier.weight(1f).height(40.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                                    contentPadding = PaddingValues(horizontal = 10.dp, vertical = 0.dp),
                                ) {
                                    Text(Bt2Online.tr("Cancel", "Cancelar", "Cancelar"), fontSize = 13.sp)
                                }
                                Button(
                                    onClick = ::submitJoin,
                                    modifier = Modifier.weight(1f).height(40.dp).gamepadFocusRing(RoundedCornerShape(10.dp)),
                                    contentPadding = PaddingValues(horizontal = 10.dp, vertical = 0.dp),
                                ) {
                                    Text(Bt2Online.tr("Join", "Entrar", "Entrar"), fontSize = 13.sp)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    @Composable
    private fun MatchNameBadge(text: String, accent: Color) {
        Surface(
            shape = RoundedCornerShape(10.dp),
            color = Color(0xB8081812),
            border = BorderStroke(1.2.dp, accent.copy(alpha = 0.85f)),
            modifier = Modifier.widthIn(max = 180.dp),
        ) {
            Text(
                text = text,
                color = Color.White,
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.padding(horizontal = 10.dp, vertical = 4.dp),
            )
        }
    }

    private fun update() {
        checkRestart()
        showMatch()
        val state = runCatching { Bt2Bridge.nativeStats().getOrElse(3) { 0L } }.getOrDefault(0L).toInt()
        when (state) {
            1, 2 -> {
                endSession()
                showNameBox = true
            }
            11, 12, 13 -> {
                if (showNameBox) {
                    showNameBox = false
                    commit()
                }
                if (session?.kind != state - 10) begin(state - 10)
            }
            14, 15, 16 -> {
                if (showNameBox) {
                    showNameBox = false
                    commit()
                }
                showLine(state)
            }
            else -> {
                endSession()
                if (showNameBox) {
                    showNameBox = false
                    commit()
                }
            }
        }
    }

    private fun checkRestart() {
        val restartFile = File(dir, "online_restart")
        if (!restartFile.isFile) return
        val what = runCatching { restartFile.readText().trim() }.getOrDefault("")
        restartFile.delete()
        (activity as? Bt2GameActivity)?.restartEngine(what == "session")
    }

    private fun showMatch() {
        val lines = runCatching { File(dir, "online_match").readLines() }.getOrNull()
        val text = lines?.joinToString("\n").orEmpty()
        if (text == matchShown) return
        matchShown = text
        if (lines == null || lines.size < 2) {
            showMatchNames = false
            matchP1 = ""
            matchP2 = ""
            return
        }
        matchP1 = lines.firstOrNull { it.startsWith("p1=") }?.substring(3).orEmpty()
        matchP2 = lines.firstOrNull { it.startsWith("p2=") }?.substring(3).orEmpty()
        showMatchNames = true
    }

    private fun begin(kind: Int) {
        endSession()
        commit()
        val s = Session(kind).also { session = it }
        when (kind) {
            1 -> say(Bt2Online.tr("Creating the room…", "Criando a sala…", "Creando la sala…"), spinner = true)
            2 -> say(
                Bt2Online.tr("Join a room", "Entrar em uma sala", "Entrar en una sala"),
                detail = Bt2Online.tr("Type the code your friend gave you.", "Digite o código que seu amigo passou.", "Escribe el código que te dio tu amigo."),
            )
            else -> say(
                Bt2Online.tr("Looking for an opponent…", "Procurando um oponente…", "Buscando un oponente…"),
                detail = Bt2Online.tr("Whoever is looking with the same game shows up here.", "Quem estiver procurando com o mesmo jogo aparece aqui.", "Quien esté buscando con el mismo juego aparece aquí."),
                spinner = true,
            )
        }
        if (kind == 2) {
            joinDialogSession = s
        } else {
            Thread { runCatching { work(s) } }.start()
        }
    }

    private fun localAddresses(s: Session): List<String>? {
        repeat(60) {
            if (s.cancelled) return null
            val lines = runCatching { File(dir, "online_local").readLines().map { it.trim() }.filter { it.isNotEmpty() } }.getOrNull()
            if (lines != null && lines.isNotEmpty()) return lines.takeIf { it[0] != "error" }
            Thread.sleep(100)
        }
        return null
    }

    private fun putFile(name: String, text: String) {
        runCatching {
            dir.mkdirs()
            val aside = File(dir, "$name.tmp")
            aside.writeText(text)
            if (!aside.renameTo(File(dir, name))) File(dir, name).writeText(text)
        }
    }

    private fun work(s: Session, typedCode: String? = null) {
        val playerName = name() ?: ""
        val mine = localAddresses(s)
        if (mine == null) {
            if (!s.cancelled) say(
                Bt2Online.tr("The game could not open its network connection.", "O jogo não conseguiu abrir a conexão de rede.", "El juego no pudo abrir la conexión de red."),
                detail = Bt2Online.tr("Check that the device has internet and press △ to go back.", "Confira se o celular está com internet e aperte △ para voltar.", "Comprueba que el equipo tiene internet y pulsa △ para volver."),
                error = true,
            )
            return
        }
        try {
            while (paused && !s.cancelled) Thread.sleep(100)
            if (s.cancelled) return
            val first = when (s.kind) {
                1 -> Bt2Online.host(s.base, playerName, mine)
                2 -> Bt2Online.join(s.base, typedCode ?: return, playerName, mine)
                else -> Bt2Online.quick(s.base, playerName, who, mine)
            }
            s.room = first
            if (s.cancelled) return
            first.peer?.let { return connected(s, it) }
            if (s.kind == 1) say(
                Bt2Online.tr("Room created!", "Sala criada!", "¡Sala creada!"),
                code = first.code,
                detail = Bt2Online.tr("Give this code to a friend (tap to copy).\nWaiting for them to join…", "Passe este código para um amigo (toque para copiar).\nAguardando ele entrar…", "Pasa este código a un amigo (toca para copiar).\nEsperando a que entre…"),
                spinner = true,
            )
            var room = first
            var since = System.currentTimeMillis()
            while (!s.cancelled) {
                while (paused && !s.cancelled) Thread.sleep(100)
                if (s.cancelled) break
                val peer = Bt2Online.poll(s.base, room)
                peer?.let { return connected(s, it) }
                if (s.kind == 3 && System.currentTimeMillis() - since > 9 * 60_000) {
                    Bt2Online.leave(s.base, room)
                    while (paused && !s.cancelled) Thread.sleep(100)
                    if (s.cancelled) break
                    room = Bt2Online.quick(s.base, playerName, who, mine).also { s.room = it }
                    since = System.currentTimeMillis()
                    room.peer?.let { return connected(s, it) }
                } else if (s.kind != 3 && System.currentTimeMillis() - since >= 10 * 60_000) {
                    if (!s.cancelled) say(
                        Bt2Online.tr("Room expired.", "A sala expirou.", "La sala caducó."),
                        detail = "http=0 error=timeout",
                        error = true,
                    )
                    return
                }
                Thread.sleep(1000)
            }
        } catch (e: Bt2Online.Failure) {
            if (!s.cancelled) say(
                Bt2Online.explain(e.why),
                detail = "http=${e.httpStatus} error=${e.errorField}\n" + Bt2Online.tr("Press △ to go back.", "Aperte △ para voltar.", "Pulsa △ para volver."),
                error = true,
            )
        }
    }

    private fun connected(s: Session, peer: Bt2Online.Peer) {
        if (s.cancelled) return
        s.peerName = peer.name
        val code = s.room?.code ?: ""
        putFile("online_role", if (s.room?.hosting == true) "host\n" else "guest\n")
        putFile("online_peer", (listOf(peer.name, code) + peer.addrs).joinToString("\n") + "\n")
        say(Bt2Online.tr("Connecting to ${peer.name}…", "Conectando com ${peer.name}…", "Conectando con ${peer.name}…"), spinner = true)
    }

    private fun showLine(state: Int) {
        val s = session ?: return
        val rtt = if (state == 14) runCatching { File(dir, "online_link").readText().substringAfter("rtt=").trim().toInt() }.getOrDefault(-1) else -1
        val text = "$state/${rtt / 5}"
        if (s.shown == text) return
        s.shown = text
        when (state) {
            15 -> say(Bt2Online.tr("Connecting to ${s.peerName}…", "Conectando com ${s.peerName}…", "Conectando con ${s.peerName}…"), spinner = true)
            14 -> say(
                Bt2Online.tr("Connected!", "Conectado!", "¡Conectado!"),
                detail = Bt2Online.tr("Opponent: ${s.peerName}", "Oponente: ${s.peerName}", "Oponente: ${s.peerName}") +
                    if (rtt >= 0) Bt2Online.tr("\nDelay: $rtt ms", "\nAtraso: $rtt ms", "\nRetraso: $rtt ms") else "",
            )
            else -> say(
                Bt2Online.tr("Could not connect to ${s.peerName}.", "Não foi possível conectar com ${s.peerName}.", "No se pudo conectar con ${s.peerName}."),
                detail = failureReason() + Bt2Online.tr("\nPress △ to go back.", "\nAperte △ para voltar.", "\nPulsa △ para volver."),
                error = true,
            )
        }
    }

    private fun failureReason(): String = when (runCatching { File(dir, "online_nat").readText().trim() }.getOrNull()) {
        else -> if (peerSymmetric()) {
            Bt2Online.tr("The other player's network (probably mobile data) does not take direct connections. Ask them to try on Wi-Fi.", "A rede da outra pessoa (provavelmente dados móveis) não aceita conexão direta. Peça para ela tentar no Wi-Fi.", "La red de la otra persona (probablemente datos móviles) no acepta conexión directa. Pídele que pruebe con Wi-Fi.")
        } else {
            otherReason()
        }
    }

    private fun peerSymmetric(): Boolean {
        val lines = runCatching { File(dir, "online_peer").readLines() }.getOrNull()?.drop(2).orEmpty()
        return lines.mapNotNull { it.trim().takeIf { l -> Regex("""[0-9.]+:\d+""").matches(l) } }
            .groupBy({ it.substringBefore(':') }, { it.substringAfter(':') })
            .any { it.value.distinct().size > 1 }
    }

    private fun otherReason(): String = when (runCatching { File(dir, "online_nat").readText().trim() }.getOrNull()) {
        "symmetric" -> Bt2Online.tr("Your network (probably the carrier's mobile data) does not take direct connections with another network. Try on Wi-Fi.", "A sua rede (provavelmente os dados móveis da operadora) não aceita conexão direta com outra rede. Tente no Wi-Fi.", "Tu red (probablemente los datos móviles de la operadora) no acepta conexión directa con otra red. Prueba con Wi-Fi.")
        "no-address" -> Bt2Online.tr("The other player could not find their address on the internet. Ask them to change network (Wi-Fi or data) and try again.", "A outra pessoa não conseguiu descobrir o endereço dela na internet. Peça para ela trocar de rede (Wi-Fi ou dados) e tentar de novo.", "La otra persona no pudo averiguar su dirección en internet. Pídele que cambie de red (Wi-Fi o datos) y lo intente de nuevo.")
        else -> Bt2Online.tr("It may be either player's network (some Wi-Fi and mobile data block direct connections). Try changing from Wi-Fi to data, or the other way.", "Pode ser a rede de um dos dois (alguns Wi-Fi e dados móveis bloqueiam conexão direta). Tente trocar de Wi-Fi para dados, ou o contrário.", "Puede ser la red de cualquiera de los dos (algunos Wi-Fi y datos móviles bloquean la conexión directa). Prueba a cambiar de Wi-Fi a datos, o al revés.")
    }

    private fun endSession() {
        joinDialogSession = null
        val s = session ?: return
        s.cancelled = true
        session = null
        s.room?.let { room -> Thread { Bt2Online.leave(s.base, room) }.start() }
        handler.post { panelState = PanelState() }
        runCatching { File(dir, "online_peer").delete() }
    }

    private fun back() {
        runCatching { dir.mkdirs(); File(dir, "online_back").writeText("1") }
    }

    private fun say(title: String, code: String = "", detail: String = "", spinner: Boolean = false, error: Boolean = false) {
        handler.post {
            panelState = PanelState(
                visible = true,
                title = title,
                code = code,
                detail = detail,
                spinner = spinner,
                error = error,
            )
        }
    }

    private fun hideKeyboardAndRestoreFocus() {
        val token = composeView?.windowToken ?: activity.window?.decorView?.windowToken
        if (token != null) {
            (activity.getSystemService(Activity.INPUT_METHOD_SERVICE) as? InputMethodManager)?.hideSoftInputFromWindow(token, 0)
        }
        (activity as? GameActivity)?.restoreSurfaceFocus() ?: layout?.requestFocus()
    }

    private fun commit() {
        save(nameText)
        hideKeyboardAndRestoreFocus()
    }

    private fun save(value: String) {
        val text = value.trim()
        if (text == name().orEmpty()) return
        runCatching {
            file.parentFile?.mkdirs()
            file.writeText(text)
        }
    }

    private companion object {
        const val MAX_NAME = 16
    }
}

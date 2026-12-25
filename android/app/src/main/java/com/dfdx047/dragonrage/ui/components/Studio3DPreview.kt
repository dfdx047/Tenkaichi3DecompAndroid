package com.dfdx047.dragonrage.ui.components

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Color as AndroidColor
import android.opengl.GLES30
import android.opengl.GLSurfaceView
import android.os.Handler
import android.os.Looper
import java.nio.ByteBuffer
import java.nio.ByteOrder
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Add
import androidx.compose.material.icons.rounded.Public
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material.icons.rounded.Remove
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import com.dfdx047.dragonrage.ui.theme.Dbz
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10
import kotlin.math.abs

/**
 * JNI bridge to libstudiopreview.so (OpenGL ES 3.0 real PS2 .pak 3D showroom renderer).
 */
object StudioPreviewNative {
    @Volatile
    var loaded: Boolean = false
        private set

    init {
        loaded = runCatching {
            System.loadLibrary("studiopreview")
            true
        }.getOrDefault(false)
    }

    @JvmStatic external fun nativeOnSurfaceCreated()
    @JvmStatic external fun nativeOnSurfaceChanged(width: Int, height: Int)
    @JvmStatic external fun nativeOnDrawFrame()

    @JvmStatic external fun nativeSetCharacter(
        gameDataDir: String,
        gameId: String,
        bodyId: Int,
        hairId: Int,
        damaged: Boolean,
        customBodyPak: String,
        hairRgb: Int,
        outfitRgb: Int,
        accentRgb: Int,
        auraRgb: Int,
        auraIntensity: Float,
        bodyScale: Float,
        poseIdx: Int,
    )

    @JvmStatic external fun nativeSetStage(
        gameDataDir: String,
        gameId: String,
        stageId: Int,
        customPakPath: String,
        skyMode: Int,
        ambientRgb: Int,
        weatherMode: Int,
        arenaScale: Float,
    )

    @JvmStatic external fun nativeOrbit(dYaw: Float, dPitch: Float)
    @JvmStatic external fun nativeSetCamera(yawDeg: Float, pitchDeg: Float, zoom: Float)
    @JvmStatic external fun nativeAddZoom(delta: Float)
    @JvmStatic external fun nativeSetViewportOffset(offsetX: Float, offsetY: Float)
    @JvmStatic external fun nativeZoomDelta(delta: Float)
}

@SuppressLint("ViewConstructor")
private class InteractiveStudioGLView(context: Context) : GLSurfaceView(context) {
    private var lastX = 0f
    private var lastY = 0f
    private var dragging = false
    private val scaleDetector = ScaleGestureDetector(
        context,
        object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
            override fun onScale(detector: ScaleGestureDetector): Boolean {
                if (StudioPreviewNative.loaded) {
                    StudioPreviewNative.nativeZoomDelta((detector.scaleFactor - 1f) * 1.55f)
                }
                return true
            }
        },
    )

    @Volatile var pendingSnapshot: ((Bitmap?) -> Unit)? = null
    private var glW = 0
    private var glH = 0

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 8, 16, 0)
        preserveEGLContextOnPause = true
        setRenderer(
            object : Renderer {
                override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
                    if (StudioPreviewNative.loaded) StudioPreviewNative.nativeOnSurfaceCreated()
                }

                override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
                    glW = width
                    glH = height
                    if (StudioPreviewNative.loaded) StudioPreviewNative.nativeOnSurfaceChanged(width, height)
                }

                override fun onDrawFrame(gl: GL10?) {
                    if (StudioPreviewNative.loaded) StudioPreviewNative.nativeOnDrawFrame()
                    val cb = pendingSnapshot
                    if (cb != null && glW > 64 && glH > 64) {
                        pendingSnapshot = null
                        val bmp = runCatching {
                            val side = minOf(glW, glH)
                            val cx = (glW / 2) - (side / 2)
                            val cy = (glH / 2) - (side / 2)
                            val buf = ByteBuffer.allocateDirect(side * side * 4).order(ByteOrder.nativeOrder())
                            GLES30.glReadPixels(cx.coerceAtLeast(0), cy.coerceAtLeast(0), side, side, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, buf)
                            val raw = IntArray(side * side)
                            buf.asIntBuffer().get(raw)
                            // Flip vertically & convert ABGR -> ARGB
                            val pixels = IntArray(side * side)
                            for (y in 0 until side) {
                                val srcRow = (side - 1 - y) * side
                                val dstRow = y * side
                                for (x in 0 until side) {
                                    val px = raw[srcRow + x]
                                    val r = px and 0xFF
                                    val g = (px ushr 8) and 0xFF
                                    val b = (px ushr 16) and 0xFF
                                    pixels[dstRow + x] = (0xFF shl 24) or (r shl 16) or (g shl 8) or b
                                }
                            }
                            val full = Bitmap.createBitmap(pixels, side, side, Bitmap.Config.ARGB_8888)
                            Bitmap.createScaledBitmap(full, 256, 256, true).also { if (it != full) full.recycle() }
                        }.getOrNull()
                        Handler(Looper.getMainLooper()).post { cb(bmp) }
                    }
                }
            },
        )
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        scaleDetector.onTouchEvent(event)
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                parent?.requestDisallowInterceptTouchEvent(true)
                lastX = event.x
                lastY = event.y
                dragging = true
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                if (dragging && !scaleDetector.isInProgress && event.pointerCount == 1) {
                    val dx = event.x - lastX
                    val dy = event.y - lastY
                    lastX = event.x
                    lastY = event.y
                    if (StudioPreviewNative.loaded) {
                        StudioPreviewNative.nativeOrbit(dx * 0.42f, dy * 0.30f)
                    }
                }
                return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                dragging = false
                parent?.requestDisallowInterceptTouchEvent(false)
                return true
            }
        }
        return super.onTouchEvent(event)
    }

    override fun onGenericMotionEvent(event: MotionEvent): Boolean {
        if ((event.source and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK &&
            event.action == MotionEvent.ACTION_MOVE && StudioPreviewNative.loaded
        ) {
            var handled = false
            val rx = event.getAxisValue(MotionEvent.AXIS_Z)
            val ry = event.getAxisValue(MotionEvent.AXIS_RZ)
            if (abs(rx) > 0.14f || abs(ry) > 0.14f) {
                StudioPreviewNative.nativeOrbit(rx * 4.5f, ry * 3.0f)
                handled = true
            }
            val l2 = maxOf(event.getAxisValue(MotionEvent.AXIS_LTRIGGER), event.getAxisValue(MotionEvent.AXIS_BRAKE))
            val r2 = maxOf(event.getAxisValue(MotionEvent.AXIS_RTRIGGER), event.getAxisValue(MotionEvent.AXIS_GAS))
            if (l2 > 0.15f) {
                StudioPreviewNative.nativeZoomDelta(-l2 * 0.06f)
                handled = true
            }
            if (r2 > 0.15f) {
                StudioPreviewNative.nativeZoomDelta(r2 * 0.06f)
                handled = true
            }
            if (handled) return true
        }
        return super.onGenericMotionEvent(event)
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent?): Boolean {
        if (StudioPreviewNative.loaded) {
            when (keyCode) {
                KeyEvent.KEYCODE_BUTTON_THUMBR -> { // R3 resets camera
                    StudioPreviewNative.nativeSetCamera(20f, 12f, 1.0f)
                    return true
                }
                KeyEvent.KEYCODE_BUTTON_L2 -> {
                    StudioPreviewNative.nativeZoomDelta(-0.15f)
                    return true
                }
                KeyEvent.KEYCODE_BUTTON_R2 -> {
                    StudioPreviewNative.nativeZoomDelta(0.15f)
                    return true
                }
            }
        }
        return super.onKeyDown(keyCode, event)
    }
}

private fun parseRgbInt(hex: String, defaultVal: Int = 0): Int {
    if (hex.isBlank()) return defaultVal
    return runCatching { AndroidColor.parseColor(hex) and 0x00FFFFFF }.getOrDefault(defaultVal)
}

private fun skyPresetToIndex(preset: String): Int = when {
    preset.contains("Pôr", ignoreCase = true) || preset.contains("Entardecer", ignoreCase = true) -> 1
    preset.contains("Noite", ignoreCase = true) -> 2
    preset.contains("Cósmico", ignoreCase = true) || preset.contains("Espaço", ignoreCase = true) -> 3
    preset.contains("Tempestade", ignoreCase = true) || preset.contains("Tormenta", ignoreCase = true) -> 4
    else -> 0
}

private fun weatherPresetToIndex(preset: String): Int = when {
    preset.contains("Chuva", ignoreCase = true) -> 1
    preset.contains("Neve", ignoreCase = true) || preset.contains("Neblina", ignoreCase = true) -> 2
    preset.contains("Poeira", ignoreCase = true) || preset.contains("Areia", ignoreCase = true) -> 3
    preset.contains("Raios", ignoreCase = true) || preset.contains("Brasas", ignoreCase = true) -> 4
    else -> 0
}

/**
 * Full-Screen Infinite Cyclorama 3D Showroom (occupies 100% of screen behind floating Studio UI).
 * Supports touch 360° orbit + 2-finger pinch zoom + right stick orbit + L2/R2 zoom + R3 reset.
 */
@Composable
fun FullScreenStudio3DShowroom(
    isStageMode: Boolean,
    gameDataDir: String,
    gameId: String,
    bodyId: Int,
    hairId: Int,
    damaged: Boolean,
    customBodyPak: String = "",
    hairColorHex: String,
    outfitColorHex: String,
    accentColorHex: String,
    auraColorHex: String,
    auraIntensityPct: Int,
    bodyScalePct: Int,
    poseIdx: Int,
    stageDiscIndex: Int,
    stageCustomPak: String,
    skyPreset: String,
    lightingHex: String,
    weatherPreset: String,
    arenaBoundsPct: Int,
    viewportOffsetX: Float,
    viewportOffsetY: Float,
    snapshotRequestTick: Int = 0,
    onSnapshotCaptured: ((Bitmap?) -> Unit)? = null,
    modifier: Modifier = Modifier,
) {
    val glViewRef = remember { arrayOfNulls<InteractiveStudioGLView>(1) }

    LaunchedEffect(snapshotRequestTick) {
        if (snapshotRequestTick > 0 && onSnapshotCaptured != null) {
            glViewRef[0]?.pendingSnapshot = onSnapshotCaptured
        }
    }

    LaunchedEffect(
        isStageMode, gameDataDir, gameId,
        bodyId, hairId, damaged, customBodyPak, hairColorHex, outfitColorHex, accentColorHex, auraColorHex, auraIntensityPct, bodyScalePct, poseIdx,
        stageDiscIndex, stageCustomPak, skyPreset, lightingHex, weatherPreset, arenaBoundsPct,
    ) {
        if (!StudioPreviewNative.loaded) return@LaunchedEffect
        if (isStageMode) {
            StudioPreviewNative.nativeSetStage(
                gameDataDir = gameDataDir,
                gameId = gameId,
                stageId = stageDiscIndex,
                customPakPath = stageCustomPak,
                skyMode = skyPresetToIndex(skyPreset),
                ambientRgb = parseRgbInt(lightingHex, 0xFFFFFF),
                weatherMode = weatherPresetToIndex(weatherPreset),
                arenaScale = arenaBoundsPct / 100f,
            )
        } else {
            StudioPreviewNative.nativeSetCharacter(
                gameDataDir = gameDataDir,
                gameId = gameId,
                bodyId = bodyId,
                hairId = hairId,
                damaged = damaged,
                customBodyPak = customBodyPak,
                hairRgb = parseRgbInt(hairColorHex, 0),
                outfitRgb = parseRgbInt(outfitColorHex, 0),
                accentRgb = parseRgbInt(accentColorHex, 0),
                auraRgb = parseRgbInt(auraColorHex, 0xFACC15),
                auraIntensity = auraIntensityPct / 100f,
                bodyScale = bodyScalePct / 100f,
                poseIdx = poseIdx,
            )
        }
    }

    LaunchedEffect(viewportOffsetX, viewportOffsetY) {
        if (StudioPreviewNative.loaded) {
            StudioPreviewNative.nativeSetViewportOffset(viewportOffsetX, viewportOffsetY)
        }
    }

    Box(modifier = modifier.fillMaxSize().background(Color(0xFF0A0E18))) {
        if (StudioPreviewNative.loaded) {
            AndroidView(
                factory = { ctx -> InteractiveStudioGLView(ctx).also { glViewRef[0] = it } },
                modifier = Modifier.fillMaxSize(),
            )
        } else {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                Text(
                    "Preview 3D indisponível nesta arquitetura",
                    style = MaterialTheme.typography.bodySmall,
                    color = Color.White.copy(alpha = 0.7f),
                )
            }
        }
    }
}

/** Discreet floating camera controls (- / + / Reset) + 3D hint pill anchored over the free showroom space. */
@Composable
fun Studio3DCameraHud(
    isStageMode: Boolean,
    accentColor: Color,
    modifier: Modifier = Modifier,
) {
    var zoomLevel by remember { mutableFloatStateOf(1.0f) }
    Row(
        modifier = modifier,
        horizontalArrangement = Arrangement.spacedBy(6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Surface(
            color = Color.Black.copy(alpha = 0.52f),
            shape = RoundedCornerShape(10.dp),
            border = BorderStroke(1.dp, accentColor.copy(alpha = 0.42f)),
        ) {
            Row(
                Modifier.padding(horizontal = 9.dp, vertical = 5.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(5.dp),
            ) {
                Icon(Icons.Rounded.Public, null, tint = accentColor, modifier = Modifier.size(14.dp))
                Text(
                    text = if (isStageMode) "Maquete 3D · Arraste 360° · Pinça/L2-R2" else "3D Livre · Arraste 360° · Pinça/L2-R2",
                    style = MaterialTheme.typography.labelSmall,
                    fontWeight = FontWeight.SemiBold,
                    color = Color.White.copy(alpha = 0.92f),
                )
            }
        }
        Surface(color = Color.Black.copy(alpha = 0.56f), shape = CircleShape, border = BorderStroke(1.dp, Color.White.copy(alpha = 0.2f))) {
            IconButton(
                onClick = {
                    zoomLevel = (zoomLevel - 0.18f).coerceIn(0.55f, 2.4f)
                    if (StudioPreviewNative.loaded) StudioPreviewNative.nativeZoomDelta(-0.18f)
                },
                modifier = Modifier.size(34.dp),
            ) {
                Icon(Icons.Rounded.Remove, "Zoom Out", tint = Color.White, modifier = Modifier.size(17.dp))
            }
        }
        Surface(color = Color.Black.copy(alpha = 0.56f), shape = CircleShape, border = BorderStroke(1.dp, Color.White.copy(alpha = 0.2f))) {
            IconButton(
                onClick = {
                    zoomLevel = (zoomLevel + 0.18f).coerceIn(0.55f, 2.4f)
                    if (StudioPreviewNative.loaded) StudioPreviewNative.nativeZoomDelta(0.18f)
                },
                modifier = Modifier.size(34.dp),
            ) {
                Icon(Icons.Rounded.Add, "Zoom In", tint = Dbz.SaiyanGold, modifier = Modifier.size(17.dp))
            }
        }
        Surface(color = Color.Black.copy(alpha = 0.56f), shape = CircleShape, border = BorderStroke(1.dp, Color.White.copy(alpha = 0.2f))) {
            IconButton(
                onClick = {
                    zoomLevel = 1.0f
                    if (StudioPreviewNative.loaded) {
                        StudioPreviewNative.nativeSetCamera(if (isStageMode) 35f else 20f, if (isStageMode) 20f else 10f, 1.0f)
                    }
                },
                modifier = Modifier.size(34.dp),
            ) {
                Icon(Icons.Rounded.Refresh, "Resetar Câmera", tint = Dbz.KiBlue, modifier = Modifier.size(17.dp))
            }
        }
    }
}

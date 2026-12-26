package com.dfdx047.dragonrage.data

import android.opengl.EGL14
import android.opengl.EGLConfig
import android.opengl.GLES30
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.roundToInt

/**
 * Real offscreen GPU micro-benchmark (EGL14 + OpenGL ES 3.0 PBuffer, ~1.0s) that measures shader ALU,
 * alpha-blended overdraw and tile-memory bandwidth directly on the device GPU. Used by Graphics -> Auto-Profile
 * to recommend an optimal internal resolution (scale4), backend (Vulkan vs OpenGL ES 3.2) and preset even for
 * unknown or thermally-throttled GPUs, while keeping manual tuning completely free.
 */
object GpuBenchmark {
    data class Result(
        val gpuName: String,
        val avgFrameMs: Double,
        val score: Int,
        val recommendedRenderer: Int, // Renderer.VULKAN or Renderer.OPENGL
        val recommendedScale4: Int,
        val recommendedPreset: GpuProfiles.Preset,
        val recommendedLite: Boolean,
        val recommendedFastPostFx: Boolean = false,
        val recommendedDrs: Boolean = false,
        val error: String? = null,
    )

    private const val VERT_SRC = """#version 300 es
layout(location = 0) in vec2 aPos;
out vec2 vUv;
void main() {
    vUv = aPos * 0.5 + 0.5;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
"""

    private const val FRAG_SRC = """#version 300 es
precision mediump float;
in vec2 vUv;
uniform float uPhase;
uniform sampler2D uPrev;
out vec4 oCol;
void main() {
    vec2 p = vUv * 6.0 - 3.0;
    vec3 prev = texture(uPrev, vUv).rgb;
    float acc = (prev.r + prev.g + prev.b) * 0.05;
    for (int i = 0; i < 16; i++) {
        float fi = float(i) * 0.37 + uPhase;
        vec2 q = vec2(sin(p.x * 1.9 + fi), cos(p.y * 1.7 - fi));
        acc += dot(q, q) * 0.0625 / (0.25 + length(p - q));
    }
    vec3 col = mix(prev, vec3(acc * 0.9, acc * 0.55 + 0.15 * sin(uPhase), 0.3 + 0.5 * acc), 0.65);
    oCol = vec4(col, 0.35);
}
"""

    suspend fun run(fallbackGpuName: String): Result = withContext(Dispatchers.Default) {
        val dpy = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
        if (dpy == EGL14.EGL_NO_DISPLAY) return@withContext fallbackResult(fallbackGpuName, "EGL display unavailable")
        val ver = IntArray(2)
        if (!EGL14.eglInitialize(dpy, ver, 0, ver, 1)) {
            return@withContext fallbackResult(fallbackGpuName, "EGL init failed")
        }
        var surf = EGL14.EGL_NO_SURFACE
        var ctx = EGL14.EGL_NO_CONTEXT
        try {
            val cfgAttribs = intArrayOf(
                EGL14.EGL_SURFACE_TYPE, EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT or 0x00000040, // EGL_OPENGL_ES3_BIT_KHR
                EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8, EGL14.EGL_BLUE_SIZE, 8, EGL14.EGL_ALPHA_SIZE, 8,
                EGL14.EGL_NONE,
            )
            val cfgs = arrayOfNulls<EGLConfig>(1)
            val numCfg = IntArray(1)
            if (!EGL14.eglChooseConfig(dpy, cfgAttribs, 0, cfgs, 0, 1, numCfg, 0) || numCfg[0] <= 0 || cfgs[0] == null) {
                return@withContext fallbackResult(fallbackGpuName, "No EGL ES3 config")
            }
            val ctxAttribs = intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION, 3, EGL14.EGL_NONE)
            ctx = EGL14.eglCreateContext(dpy, cfgs[0], EGL14.EGL_NO_CONTEXT, ctxAttribs, 0)
            if (ctx == EGL14.EGL_NO_CONTEXT) {
                return@withContext fallbackResult(fallbackGpuName, "EGL ES3 context failed")
            }
            val size = 512
            val surfAttribs = intArrayOf(EGL14.EGL_WIDTH, size, EGL14.EGL_HEIGHT, size, EGL14.EGL_NONE)
            surf = EGL14.eglCreatePbufferSurface(dpy, cfgs[0], surfAttribs, 0)
            if (surf == EGL14.EGL_NO_SURFACE || !EGL14.eglMakeCurrent(dpy, surf, surf, ctx)) {
                return@withContext fallbackResult(fallbackGpuName, "EGL PBuffer failed")
            }

            val gpuName = (GLES30.glGetString(GLES30.GL_RENDERER) ?: "").ifBlank { fallbackGpuName }
            val prog = buildProgram(VERT_SRC, FRAG_SRC)
            if (prog == 0) return@withContext fallbackResult(gpuName, "Shader compile failed")
            val uPhase = GLES30.glGetUniformLocation(prog, "uPhase")
            val uPrev = GLES30.glGetUniformLocation(prog, "uPrev")

            val quad = floatArrayOf(-1f, -1f, 1f, -1f, -1f, 1f, 1f, -1f, 1f, 1f, -1f, 1f)
            val vb = ByteBuffer.allocateDirect(quad.size * 4).order(ByteOrder.nativeOrder()).asFloatBuffer()
            vb.put(quad).position(0)
            val vbo = IntArray(1)
            GLES30.glGenBuffers(1, vbo, 0)
            GLES30.glBindBuffer(GLES30.GL_ARRAY_BUFFER, vbo[0])
            GLES30.glBufferData(GLES30.GL_ARRAY_BUFFER, quad.size * 4, vb, GLES30.GL_STATIC_DRAW)

            // Ping-pong FBOs so every pass depends on the previous pass's rasterized pixels (prevents TBDR dead-draw culling)
            val tex = IntArray(2)
            val fbo = IntArray(2)
            GLES30.glGenTextures(2, tex, 0)
            GLES30.glGenFramebuffers(2, fbo, 0)
            for (k in 0..1) {
                GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, tex[k])
                GLES30.glTexImage2D(GLES30.GL_TEXTURE_2D, 0, GLES30.GL_RGBA8, size, size, 0, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, null)
                GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MIN_FILTER, GLES30.GL_LINEAR)
                GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_MAG_FILTER, GLES30.GL_LINEAR)
                GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_S, GLES30.GL_CLAMP_TO_EDGE)
                GLES30.glTexParameteri(GLES30.GL_TEXTURE_2D, GLES30.GL_TEXTURE_WRAP_T, GLES30.GL_CLAMP_TO_EDGE)
                GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, fbo[k])
                GLES30.glFramebufferTexture2D(GLES30.GL_FRAMEBUFFER, GLES30.GL_COLOR_ATTACHMENT0, GLES30.GL_TEXTURE_2D, tex[k], 0)
                GLES30.glClearColor(0.1f, 0.1f, 0.1f, 1.0f)
                GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT)
            }

            GLES30.glViewport(0, 0, size, size)
            GLES30.glEnable(GLES30.GL_BLEND)
            GLES30.glBlendFunc(GLES30.GL_SRC_ALPHA, GLES30.GL_ONE_MINUS_SRC_ALPHA)
            GLES30.glUseProgram(prog)
            GLES30.glUniform1i(uPrev, 0)
            GLES30.glActiveTexture(GLES30.GL_TEXTURE0)
            GLES30.glEnableVertexAttribArray(0)
            GLES30.glVertexAttribPointer(0, 2, GLES30.GL_FLOAT, false, 8, 0)

            val readBuf = ByteBuffer.allocateDirect(4)
            var ping = 0
            // Warm-up passes (wake GPU clocks)
            repeat(8) { w ->
                val dst = ping xor 1
                GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, fbo[dst])
                GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, tex[ping])
                GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT)
                repeat(6) { layer ->
                    GLES30.glUniform1f(uPhase, w * 0.2f + layer * 0.4f)
                    GLES30.glDrawArrays(GLES30.GL_TRIANGLES, 0, 6)
                }
                ping = dst
            }
            GLES30.glReadPixels(size / 2, size / 2, 1, 1, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, readBuf)
            GLES30.glFinish()

            // Timed measurement: ~40 frames or max 1.1s of 10-layer overdraw (mimics BT3 fight aura/glow passes)
            val t0 = System.nanoTime()
            var frames = 0
            val maxFrames = 42
            val maxNs = 1_100_000_000L
            while (frames < maxFrames && (System.nanoTime() - t0) < maxNs) {
                val dst = ping xor 1
                GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, fbo[dst])
                GLES30.glBindTexture(GLES30.GL_TEXTURE_2D, tex[ping])
                GLES30.glClear(GLES30.GL_COLOR_BUFFER_BIT)
                for (layer in 0 until 10) {
                    GLES30.glUniform1f(uPhase, frames * 0.17f + layer * 0.31f)
                    GLES30.glDrawArrays(GLES30.GL_TRIANGLES, 0, 6)
                }
                ping = dst
                GLES30.glFlush()
                frames++
            }
            // Force TBDR tile resolve of the final chained output before stopping the clock
            GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, fbo[ping])
            GLES30.glReadPixels(size / 2, size / 2, 1, 1, GLES30.GL_RGBA, GLES30.GL_UNSIGNED_BYTE, readBuf)
            GLES30.glFinish()
            val elapsedMs = (System.nanoTime() - t0) / 1_000_000.0
            val avgMs = (elapsedMs / frames.coerceAtLeast(1)).coerceAtLeast(0.1)

            GLES30.glBindFramebuffer(GLES30.GL_FRAMEBUFFER, 0)
            GLES30.glDeleteFramebuffers(2, fbo, 0)
            GLES30.glDeleteTextures(2, tex, 0)
            GLES30.glDeleteBuffers(1, vbo, 0)
            GLES30.glDeleteProgram(prog)

            // Higher score = faster GPU (reference: ~2.0 ms -> ~5000 pts flagship, ~8 ms -> ~1250 mid, ~22 ms -> ~450 low)
            val score = (10_000.0 / avgMs).roundToInt().coerceIn(50, 50_000)
            val isMali = Renderer.isMali(gpuName)
            val knownProfile = GpuProfiles.profile(gpuName)
            // Pick scale4 & preset combining real benchmark throughput with known device tuning
            val (scale4, preset, lite) = when {
                avgMs <= 3.5 -> Triple(12, GpuProfiles.Preset.QUALITY, false)    // 3x (flagship Adreno 740/830, Immortalis)
                avgMs <= 6.5 -> Triple(8, GpuProfiles.Preset.QUALITY, false)     // 2x (Adreno 650/730, Mali-G710/G720)
                avgMs <= 11.5 -> Triple(6, GpuProfiles.Preset.BALANCED, false)   // 1.5x (Mali-G57 MC4 / G615 / Adreno 630)
                avgMs <= 18.0 -> Triple(4, GpuProfiles.Preset.LOW_END_60, false) // 1x 60 FPS Low-End (Adreno 610-619 / SD665 / Mali-G57/G68)
                else -> Triple(4, GpuProfiles.Preset.ULTRA_LITE, true)           // 1x Lite (Mali-G52 / weak GPU)
            }
            val fastPost = avgMs > 3.5 || GpuProfiles.wantsFastPostFx(gpuName) || (knownProfile?.fastPostFx == true)
            val useDrs = preset == GpuProfiles.Preset.LOW_END_60
            // Vulkan is faster on Adreno, Xclipse, and modern Mali with our tile/auxless/area opts;
            // keep OpenGL ES recommendation only on known weak Mali-G52 / Midgard chips if Vulkan is slower.
            val lower = gpuName.lowercase()
            val preferGl = isMali && (lower.contains("g52") || lower.contains("g31") || lower.contains("mali-t"))
            val recRenderer = if (preferGl) Renderer.OPENGL else Renderer.VULKAN
            // Respect known measured cap if chip is known weak
            val finalScale4 = if (knownProfile != null && knownProfile.lite && scale4 > 4) 4 else scale4
            Result(
                gpuName = gpuName,
                avgFrameMs = avgMs,
                score = score,
                recommendedRenderer = recRenderer,
                recommendedScale4 = finalScale4,
                recommendedPreset = preset,
                recommendedLite = lite,
                recommendedFastPostFx = fastPost,
                recommendedDrs = useDrs,
            )
        } finally {
            EGL14.eglMakeCurrent(dpy, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT)
            if (surf != EGL14.EGL_NO_SURFACE) EGL14.eglDestroySurface(dpy, surf)
            if (ctx != EGL14.EGL_NO_CONTEXT) EGL14.eglDestroyContext(dpy, ctx)
            EGL14.eglTerminate(dpy)
        }
    }

    private fun fallbackResult(gpuName: String, err: String): Result {
        val p = GpuProfiles.profile(gpuName)
        return Result(
            gpuName = gpuName.ifBlank { "?" },
            avgFrameMs = 0.0,
            score = 0,
            recommendedRenderer = if (Renderer.isMali(gpuName)) Renderer.OPENGL else Renderer.VULKAN,
            recommendedScale4 = p?.scale4 ?: 6,
            recommendedPreset = if (p?.lite == true) GpuProfiles.Preset.ULTRA_LITE else GpuProfiles.Preset.BALANCED,
            recommendedLite = p?.lite == true,
            error = err,
        )
    }

    private fun buildProgram(vsSrc: String, fsSrc: String): Int {
        val vs = compile(GLES30.GL_VERTEX_SHADER, vsSrc)
        val fs = compile(GLES30.GL_FRAGMENT_SHADER, fsSrc)
        if (vs == 0 || fs == 0) {
            if (vs != 0) GLES30.glDeleteShader(vs)
            if (fs != 0) GLES30.glDeleteShader(fs)
            return 0
        }
        val prog = GLES30.glCreateProgram()
        GLES30.glAttachShader(prog, vs)
        GLES30.glAttachShader(prog, fs)
        GLES30.glLinkProgram(prog)
        val ok = IntArray(1)
        GLES30.glGetProgramiv(prog, GLES30.GL_LINK_STATUS, ok, 0)
        GLES30.glDeleteShader(vs)
        GLES30.glDeleteShader(fs)
        if (ok[0] == 0) {
            GLES30.glDeleteProgram(prog)
            return 0
        }
        return prog
    }

    private fun compile(type: Int, src: String): Int {
        val sh = GLES30.glCreateShader(type)
        GLES30.glShaderSource(sh, src)
        GLES30.glCompileShader(sh)
        val ok = IntArray(1)
        GLES30.glGetShaderiv(sh, GLES30.GL_COMPILE_STATUS, ok, 0)
        if (ok[0] == 0) {
            GLES30.glDeleteShader(sh)
            return 0
        }
        return sh
    }
}

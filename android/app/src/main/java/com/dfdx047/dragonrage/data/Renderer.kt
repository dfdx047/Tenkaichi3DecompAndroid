package com.dfdx047.dragonrage.data

import android.opengl.EGL14
import android.opengl.EGLConfig
import android.opengl.GLES20
import android.util.Log
import java.io.File

/**
 * Which renderer the game starts with. The engine reads "gpu_api" from its settings (0 Vulkan, 1 OpenGL ES 3.2); the
 * player's choice is "dr_renderer" (0 automatic, 1 Vulkan, 2 OpenGL ES). Automatic: Vulkan (0.6.0; 0.5.0 chose OpenGL
 * ES for Mali, but a Mali-G52's fights ran at 2 to 3 pictures a second there against about 40 with Vulkan). OpenGL ES
 * stays for GPUs whose Vulkan driver fails.
 */
object Renderer {
    const val AUTO = 0
    const val VULKAN = 1
    const val OPENGL = 2

    /** The GPU's name (as its OpenGL ES driver gives it, e.g. "Mali-G68 MC4"), found once and kept in the game folder. */
    fun gpuName(paths: GamePaths): String {
        val cache = File(paths.root, "gpu_name.txt")
        runCatching { cache.readText().trim() }.getOrNull()?.takeIf { it.isNotEmpty() }?.let { return it }
        val name = queryGlRenderer() ?: return ""
        runCatching { cache.writeText(name + "\n") }
        return name
    }

    fun isMali(gpu: String) = gpu.contains("Mali", ignoreCase = true)

    /** PowerVR B-Series (BXM/BXE) Vulkan drivers on MediaTek crash inside vulkan.mtk.so during gameplay;
     *  OpenGL ES 3.2 runs cleanly on the same hardware. */
    fun isPowerVrVulkanBroken(gpu: String): Boolean {
        if (!gpu.contains("PowerVR", ignoreCase = true)) return false
        return gpu.contains("B-Series", ignoreCase = true) ||
            gpu.contains("BXM", ignoreCase = true) ||
            gpu.contains("BXE", ignoreCase = true)
    }

    /** Adreno 600..612 (e.g. Adreno 610 on Xiaomi Mi A3 / Snapdragon 665): Qualcomm's stock Vulkan driver
     *  spends 12-14 ms per frame in vkQueuePresentKHR (dropping 1x fights to 21-25 FPS), while OpenGL ES 3.2
     *  holds a locked 30.0 FPS (100% speed) at 1x in real battle. Only used in Automatic mode when no custom
     *  Vulkan driver (Turnip) is selected. */
    fun isWeakAdrenoPreferGl(gpu: String): Boolean {
        val n = gpu.lowercase().replace("(tm)", "").replace(Regex("\\s+"), " ").trim()
        if (!n.contains("adreno")) return false
        val num = Regex("""(\d{3})""").find(n)?.groupValues?.get(1)?.toIntOrNull() ?: return false
        return num in 600..612
    }

    /** The renderer the engine is to use: 1 = OpenGL ES, 0 = Vulkan. */
    fun gpuApi(choice: Int, gpu: String, hasCustomDriver: Boolean = false): Int = when (choice) {
        VULKAN -> 0
        OPENGL -> 1
        else -> when {
            hasCustomDriver -> 0
            isPowerVrVulkanBroken(gpu) -> 1
            isWeakAdrenoPreferGl(gpu) -> 1
            else -> 0
        }
    }

    /** Writes "gpu_api" from the choice and the GPU (the launcher on start and on a change; the game before it starts). */
    fun apply(settings: EngineSettings, paths: GamePaths, hasCustomDriver: Boolean = false) {
        val choice = settings.get(EngineSettings.RENDERER, AUTO)
        val api = gpuApi(choice, if (choice == AUTO) gpuName(paths) else "", hasCustomDriver)
        if (settings.get(EngineSettings.GPU_API, -1) != api) settings.set(EngineSettings.GPU_API, api)
    }

    /** GL_RENDERER from a small off-screen OpenGL ES context; null when none can be made. */
    private fun queryGlRenderer(): String? {
        val display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
        if (display == EGL14.EGL_NO_DISPLAY) return null
        val version = IntArray(2)
        if (!EGL14.eglInitialize(display, version, 0, version, 1)) return null
        val configs = arrayOfNulls<EGLConfig>(1)
        val count = IntArray(1)
        val attrs = intArrayOf(
            EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT, EGL14.EGL_SURFACE_TYPE, EGL14.EGL_PBUFFER_BIT,
            EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8, EGL14.EGL_BLUE_SIZE, 8, EGL14.EGL_NONE,
        )
        if (!EGL14.eglChooseConfig(display, attrs, 0, configs, 0, 1, count, 0) || count[0] < 1) return null
        val config = configs[0] ?: return null
        val context = EGL14.eglCreateContext(display, config, EGL14.EGL_NO_CONTEXT, intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, EGL14.EGL_NONE), 0)
        if (context == EGL14.EGL_NO_CONTEXT) return null
        val surface = EGL14.eglCreatePbufferSurface(display, config, intArrayOf(EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE), 0)
        return try {
            if (surface == EGL14.EGL_NO_SURFACE || !EGL14.eglMakeCurrent(display, surface, surface, context)) null
            else GLES20.glGetString(GLES20.GL_RENDERER)?.trim()
        } catch (t: Throwable) {
            Log.w("bt3", "GPU name could not be read", t)
            null
        } finally {
            EGL14.eglMakeCurrent(display, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT)
            if (surface != EGL14.EGL_NO_SURFACE) EGL14.eglDestroySurface(display, surface)
            EGL14.eglDestroyContext(display, context)
            // (the display is not terminated: the game's own OpenGL ES, in its process, initialises it again anyway)
        }
    }
}

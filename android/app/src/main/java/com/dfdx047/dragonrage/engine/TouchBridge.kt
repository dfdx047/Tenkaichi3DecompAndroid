package com.dfdx047.dragonrage.engine

import android.util.Log

/** The on-screen controller's line to the engine (functions in libmain.so, src/main/cpp/loader.c). */
object TouchBridge {
    /** Player 1's buttons (PS2 bits, 1 = pressed) and sticks (0..255, 128 = centre). */
    @JvmStatic external fun nativeSetPad(buttons: Int, lx: Int, ly: Int, rx: Int, ry: Int)

    /** The engine's own window (settings, online) is open. */
    @JvmStatic external fun nativeMenuOpen(): Boolean

    /** Player-side team size in battle; 0 = no active battle, -1 = active state could not be read reliably. */
    @JvmStatic external fun nativePlayerTeamSize(): Int

    /** A tap between the controls, in window pixels (native direct touch on BT3 and BT4 menus). */
    @JvmStatic external fun nativeTap(x: Int, y: Int)

    /** A direct drag/scroll gesture inside a menu list/grid, anchored at (ox, oy) with delta (dx, dy) in window pixels. */
    @JvmStatic external fun nativeScroll(ox: Int, oy: Int, dx: Int, dy: Int)

    private var tapMissing = false
    private var scrollMissing = false

    private var loggedTeamQueryFailure = false

    private var nativeMissing = false

    fun playerTeamSize(): Int = if (nativeMissing) -1 else try {
        nativePlayerTeamSize().coerceIn(-1, 5)
    } catch (t: UnsatisfiedLinkError) {
        // (the launcher's own process has no engine: ask once, not twice a second with an error each time)
        nativeMissing = true
        if (!loggedTeamQueryFailure) {
            loggedTeamQueryFailure = true
            Log.d("bt3", "touch roster: native engine not loaded in this process")
        }
        -1
    } catch (t: Throwable) {
        if (!loggedTeamQueryFailure) {
            loggedTeamQueryFailure = true
            Log.e("bt3", "touch roster: native team-size query failed", t)
        }
        -1
    }

    fun setPad(buttons: Int, lx: Int, ly: Int, rx: Int, ry: Int) {
        runCatching { nativeSetPad(buttons, lx, ly, rx, ry) }
    }

    fun tap(x: Int, y: Int) {
        if (tapMissing) return
        try {
            nativeTap(x, y)
        } catch (t: UnsatisfiedLinkError) {
            tapMissing = true
        }
    }

    fun scroll(ox: Int, oy: Int, dx: Int, dy: Int) {
        if (scrollMissing) return
        try {
            nativeScroll(ox, oy, dx, dy)
        } catch (t: UnsatisfiedLinkError) {
            scrollMissing = true
        }
    }

    fun menuOpen(): Boolean = runCatching { nativeMenuOpen() }.getOrDefault(false)
}

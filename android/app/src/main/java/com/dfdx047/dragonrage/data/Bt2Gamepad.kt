// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import com.dfdx047.dragonrage.ui.screens.GamepadMap
import java.io.File

/**
 * Physical gamepad bindings (Player 1 & Player 2 local multiplayer) and hotkeys for Budokai Tenkaichi 2.
 * Writes PS2 button mappings and deadzones directly into `<root>/bt2/user/settings` (read live by
 * PlayerSession on Bt2Bridge.reloadSettings()) and launcher/overlay hotkeys into `<root>/bt2/user/android`.
 */
class Bt2Gamepad(paths: GamePaths) {
    private val settingsFile = File(paths.bt2Root, "user/settings")
    private val androidFile = File(paths.bt2Root, "user/android")

    fun loadMap(): Map<String, Int> {
        val s = read(settingsFile)
        val a = read(androidFile)
        val out = linkedMapOf<String, Int>()
        for (act in GamepadMap.ACTIONS) {
            val k1 = "button_${act.key}"
            val k2 = "button_p2_${act.key}"
            s[k1]?.let { out["pad_p1_${act.key}"] = fromBt2Name(it) }
            s[k2]?.let { out["pad_p2_${act.key}"] = fromBt2Name(it) }
        }
        // Deadzone in BT2 is 0..80 (byte units out of 128), expose as 0..50% matching BT3/BT4 slider (default 10%)
        val dz1 = s["deadzone"]?.toIntOrNull()?.let { (it * 100 / 128).coerceIn(0, 50) } ?: 10
        val dz2 = s["deadzone_p2"]?.toIntOrNull()?.let { (it * 100 / 128).coerceIn(0, 50) } ?: 10
        out["deadzone_p1_ls"] = dz1
        out["deadzone_p2_ls"] = dz2
        // Fast-forward hotkey stored in BT2 settings
        s["fast_forward_button"]?.let { out["hk_fast"] = fromBt2Name(it) }
        // Overlay / launcher hotkeys stored in bt2/user/android
        for (hk in listOf("pad_overlay", "hk_fps", "hk_touch", "hk_quit")) {
            a[hk]?.toIntOrNull()?.let { out[hk] = it }
        }
        return out
    }

    fun set(key: String, value: Int) {
        when {
            key.startsWith("pad_p1_") -> {
                val action = key.removePrefix("pad_p1_")
                write(settingsFile, mapOf("button_$action" to toBt2Name(value)))
            }
            key.startsWith("pad_p2_") -> {
                val action = key.removePrefix("pad_p2_")
                write(settingsFile, mapOf("button_p2_$action" to toBt2Name(value)))
            }
            key == "deadzone_p1_ls" || key == "deadzone_p1_rs" -> {
                val dz = ((if (value < 0) 10 else value) * 128 / 100).coerceIn(0, 80)
                write(settingsFile, mapOf("deadzone" to dz.toString()))
            }
            key == "deadzone_p2_ls" || key == "deadzone_p2_rs" -> {
                val dz = ((if (value < 0) 10 else value) * 128 / 100).coerceIn(0, 80)
                write(settingsFile, mapOf("deadzone_p2" to dz.toString()))
            }
            key == "hk_fast" -> {
                write(settingsFile, mapOf("fast_forward_button" to toBt2Name(value), "fast_forward_toggle" to "1"))
            }
            key == "pad_overlay" || key.startsWith("hk_") -> {
                write(androidFile, mapOf(key to value.toString()))
            }
        }
    }

    private fun read(f: File): Map<String, String> = runCatching {
        f.readLines().mapNotNull { line ->
            val at = line.indexOf(" = ")
            if (at < 0) null else line.substring(0, at) to line.substring(at + 3)
        }.toMap()
    }.getOrDefault(emptyMap())

    private fun write(f: File, changes: Map<String, String>) {
        val lines = runCatching { f.readLines() }.getOrDefault(emptyList()).filter { it.isNotBlank() }.toMutableList()
        val left = changes.toMutableMap()
        for (i in lines.indices) {
            val k = lines[i].substringBefore(" = ", "")
            left.remove(k)?.let { lines[i] = "$k = $it" }
        }
        left.forEach { (k, v) -> lines += "$k = $v" }
        f.parentFile?.mkdirs()
        f.writeText(lines.joinToString("\n", postfix = "\n"))
    }

    companion object {
        fun toBt2Name(code: Int): String = when (code) {
            GamepadMap.SOUTH -> "south"
            GamepadMap.EAST -> "east"
            GamepadMap.WEST -> "west"
            GamepadMap.NORTH -> "north"
            GamepadMap.LB -> "left_shoulder"
            GamepadMap.RB -> "right_shoulder"
            GamepadMap.LT -> "left_trigger"
            GamepadMap.RT -> "right_trigger"
            GamepadMap.BACK -> "back"
            GamepadMap.START -> "start"
            GamepadMap.LSTICK -> "left_stick"
            GamepadMap.RSTICK -> "right_stick"
            GamepadMap.DPAD_UP -> "up"
            GamepadMap.DPAD_DOWN -> "down"
            GamepadMap.DPAD_LEFT -> "left"
            GamepadMap.DPAD_RIGHT -> "right"
            GamepadMap.GUIDE -> "guide"
            else -> "none"
        }

        fun fromBt2Name(name: String): Int = when (name.trim()) {
            "south" -> GamepadMap.SOUTH
            "east" -> GamepadMap.EAST
            "west" -> GamepadMap.WEST
            "north" -> GamepadMap.NORTH
            "left_shoulder" -> GamepadMap.LB
            "right_shoulder" -> GamepadMap.RB
            "left_trigger" -> GamepadMap.LT
            "right_trigger" -> GamepadMap.RT
            "back" -> GamepadMap.BACK
            "start" -> GamepadMap.START
            "left_stick" -> GamepadMap.LSTICK
            "right_stick" -> GamepadMap.RSTICK
            "up" -> GamepadMap.DPAD_UP
            "down" -> GamepadMap.DPAD_DOWN
            "left" -> GamepadMap.DPAD_LEFT
            "right" -> GamepadMap.DPAD_RIGHT
            "guide" -> GamepadMap.GUIDE
            else -> GamepadMap.UNBOUND
        }
    }
}

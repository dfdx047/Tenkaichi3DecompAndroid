// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.touch

import android.graphics.Color
import com.dfdx047.dragonrage.data.Game

/**
 * Each game's look for the on-screen controller's Dragon style (1.1), with the launcher's colours: BT3 the gold of its
 * menus on dark violet buttons, a Dragon Ball for the stick; BT4 the cyan and violet of god ki on hexagons, a ki sphere
 * for the stick; BT2 a scouter's green on rings with its marks, the scouter's lens for the stick. Only the drawing
 * changes: the places, sizes and what a touch does are the same in the three games.
 */
class PadTheme(
    val icon: Int,          // the icons and arrows
    val iconHot: Int,       // the same, pressed
    val rim: Int,           // the buttons' edge
    val orbLight: Int,      // the button's light top left …
    val orbDark: Int,       // … and dark edge
    val orbLightOn: Int,    // the same, pressed
    val orbDarkOn: Int,
    val frame: Frame,
    val knob: Knob,
) {
    enum class Frame { ROUND, HEX, SCOUTER }
    enum class Knob { DRAGON_BALL, KI_SPHERE, SCOUTER_LENS }

    companion object {
        val BT3 = PadTheme(
            icon = Color.rgb(255, 199, 92), iconHot = Color.rgb(255, 226, 140), rim = Color.rgb(196, 188, 214),
            orbLight = Color.rgb(78, 72, 102), orbDark = Color.rgb(20, 17, 32),
            orbLightOn = Color.rgb(108, 92, 70), orbDarkOn = Color.rgb(40, 30, 22),
            frame = Frame.ROUND, knob = Knob.DRAGON_BALL,
        )
        val BT4 = PadTheme(
            icon = Color.rgb(124, 222, 255), iconHot = Color.rgb(222, 196, 255), rim = Color.rgb(98, 196, 240),
            orbLight = Color.rgb(36, 58, 104), orbDark = Color.rgb(6, 10, 28),
            orbLightOn = Color.rgb(84, 56, 140), orbDarkOn = Color.rgb(18, 10, 44),
            frame = Frame.HEX, knob = Knob.KI_SPHERE,
        )
        val BT2 = PadTheme(
            icon = Color.rgb(150, 240, 118), iconHot = Color.rgb(222, 255, 168), rim = Color.rgb(96, 214, 136),
            orbLight = Color.rgb(30, 72, 48), orbDark = Color.rgb(4, 18, 10),
            orbLightOn = Color.rgb(64, 112, 46), orbDarkOn = Color.rgb(12, 32, 10),
            frame = Frame.SCOUTER, knob = Knob.SCOUTER_LENS,
        )
        val BTBR = PadTheme(
            icon = Color.rgb(255, 220, 74), iconHot = Color.rgb(74, 242, 161), rim = Color.rgb(44, 214, 132),
            orbLight = Color.rgb(22, 68, 56), orbDark = Color.rgb(6, 20, 24),
            orbLightOn = Color.rgb(76, 86, 24), orbDarkOn = Color.rgb(18, 34, 20),
            frame = Frame.HEX, knob = Knob.DRAGON_BALL,
        )

        fun of(game: Game): PadTheme = when (game) {
            Game.BT4 -> BT4
            Game.BT2 -> BT2
            Game.BTBR -> BTBR
            else -> BT3
        }
    }
}

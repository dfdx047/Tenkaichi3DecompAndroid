// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.touch

import com.dfdx047.dragonrage.R

/*
 * Special shortcuts (1.1): the smart special button and the hold-to-choose ring (TouchPadView, Ctl.SMART_SPECIAL /
 * Ctl.SPECIAL_RING). Each choice is played as a short MacroStep sequence by TouchPadView's MacroPlayer, in the order a
 * player does it on a real pad, so the game sees the combination as its own input:
 *
 * The game's reading (src/battle/btl_input.c, BtlInput_BuildCommands; docs/systems/combat.md "Controls"):
 *  - charge (L2) held + blast (Triangle) PRESSED this frame: technique slot 2 (Blast 2), with UP held slot 3 (the other
 *    Blast 2), with DOWN held slot 4 (the Ultimate). The Triangle has to be a new press on a frame where L2 and the
 *    direction are already held, so L2 goes first, then the direction, then the Triangle.
 *  - charge (L2) held + guard (Circle) pressed: skill slot 0 (Blast 1), with UP slot 1.
 *  - R3 tapped (released within 13 frames of its press, L3+R3 not held for 30 frames), no direction: transformation to
 *    the character's default form (inputs 99..103; a held direction picks targets 0..3 instead).
 * The directions are d-pad bits: the game takes the d-pad over the left stick (BtlInput_MergeStick).
 */

/** The timings of the shortcuts. Battle logic may run at 30 Hz: each step lasts at least two of its frames. */
object SpecialTiming {
    /** L2 alone, then L2 + the direction: ~5 frames at 60 Hz each, so the next press is a new edge. */
    const val SETUP_MS = 84
    /** The last step (L2 + direction + face button): ~8 frames at 60 Hz, then everything is let go. */
    const val FIRE_MS = 134
    /** The R3 tap of the transformation: well under the game's 13-frame tap limit. */
    const val TAP_MS = 100

    const val HOLD_DEFAULT_MS = 1500
    const val HOLD_MIN_MS = 600
    const val HOLD_MAX_MS = 3000
    const val DOUBLE_TAP_DEFAULT_MS = 250
    const val DOUBLE_TAP_MIN_MS = 150
    const val DOUBLE_TAP_MAX_MS = 450

    /** The longest press that still counts as a tap of the smart button: held longer and let go before the ring is
     *  full, nothing is sent (a hold that was given up). */
    fun tapMaxMs(holdMs: Int): Long = minOf(400, holdMs / 2).toLong()
}

/** One choice of the shortcuts and the steps it sends. [label]: the short name drawn on the ring. */
enum class SpecialMove(val face: Int, val dir: Int, val label: Int) {
    BLAST1(Ps2.CIRCLE, 0, R.string.sp11_move_blast1),
    BLAST2(Ps2.TRIANGLE, 0, R.string.sp11_move_blast2),
    BLAST2_ALT(Ps2.TRIANGLE, Ps2.UP, R.string.sp11_move_blast2_alt),
    ULTIMATE(Ps2.TRIANGLE, Ps2.DOWN, R.string.sp11_move_ultimate),
    TRANSFORM(Ps2.R3, 0, R.string.sp11_move_transform);

    /** The sequence: L2 alone, (L2 + direction), L2 + direction + face button, then all let go; or the R3 tap. */
    val steps: List<MacroStep> by lazy {
        if (this == TRANSFORM) {
            listOf(MacroStep(Ps2.R3, SpecialTiming.TAP_MS))
        } else buildList {
            add(MacroStep(Ps2.L2, SpecialTiming.SETUP_MS))
            if (dir != 0) add(MacroStep(Ps2.L2 or dir, SpecialTiming.SETUP_MS))
            add(MacroStep(Ps2.L2 or dir or face, SpecialTiming.FIRE_MS))
        }
    }

    companion object {
        /** The ring's choices, clockwise from the top. */
        val RING = listOf(BLAST2, BLAST2_ALT, ULTIMATE, TRANSFORM, BLAST1)
    }
}

package com.dfdx047.dragonrage.engine

import android.os.Bundle
import com.dfdx047.dragonrage.data.ActivityLog
import com.dfdx047.dragonrage.data.Game
import com.dfdx047.dragonrage.data.GamePaths

/**
 * DBSBT: Versão Brasileira (MaxBound Studios — Beta 5).
 * Runs the dedicated isolated native engine (libbtbr.so) inside its own Android process (":btbr")
 * and isolated game directory (btbr/), loading its own relocation/data tables from APK assets/btbr/.
 * Zero shared mutable state with BT2, BT3 or BT4.
 */
class BtbrActivity : GameActivity() {
    override fun gamePaths(): GamePaths = GamePaths(this, Game.BTBR)

    override val game: Game get() = Game.BTBR

    override val engineAssets: String get() = "btbr/"

    override fun onCreate(savedInstanceState: Bundle?) {
        val btbr = GamePaths(this, Game.BTBR)
        ActivityLog.init(btbr)
        runCatching {
            android.system.Os.setenv("DRAGONRAGE_BTBR", "1", true)
            android.system.Os.setenv("BT3_MODDED_DISC", "1", true)
        }
        super.onCreate(savedInstanceState)
    }
}

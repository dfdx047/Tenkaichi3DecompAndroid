// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import com.dfdx047.dragonrage.data.ActivityLog
import com.dfdx047.dragonrage.data.EngineSettings
import com.dfdx047.dragonrage.data.GamePaths
import com.dfdx047.dragonrage.data.OnlineStatus
import com.dfdx047.dragonrage.engine.EngineBridge
import com.dfdx047.dragonrage.engine.GameActivity

/**
 * The target of the "Play" shortcuts (the icon on the home screen, and the one in the app icon's long-press menu):
 * it shows nothing and starts the game at once. If the game is not installed yet, the launcher opens instead, so
 * that the person sees what is missing.
 */
class PlayShortcutActivity : Activity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val paths = GamePaths(this)
        val ready = paths.installedMarker.exists() && EngineBridge.isAvailable(this)
        val target = if (ready) GameActivity::class.java else MainActivity::class.java
        // the same line as the launcher's Play (AppViewModel.play), in BT3's diary: a start from here left none
        if (ready) runCatching {
            val es = EngineSettings(paths.settings)
            ActivityLog.of(paths).info("game", "started from the Play shortcut (renderer ${es.get(EngineSettings.RENDERER, 0)}, " +
                "online ${if (es.get(OnlineStatus.MODE, 0) == 0) "Dragon Net" else "PC"})")
        }
        startActivity(Intent(this, target).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
        finish()
    }
}

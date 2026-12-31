// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.content.ContentResolver
import android.net.Uri
import android.provider.OpenableColumns
import android.util.Log
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/**
 * The app's own diary: one line for everything the launcher does (installing the game from an ISO, texture packs,
 * mods, drivers, updates, the online check, starting the game) and the whole error when something fails. Kept in
 * app_activity.txt in the game folder (the newest 3000 lines), so it is still there after the app was closed, and
 * put in every exported log (LogExport). Also written to logcat with the tag "DragonRage".
 *
 * Each game has its own ([of]): the launcher holds every game's view model at once, and with one diary for the
 * process a line went to the game whose tab loaded last (1.1.0: a BT4 start in BT3's app_activity.txt). BT2's is its
 * tab's log, bt2/user/activity.log (Bt2ViewModel), as its folder is BT3's. [info], [warn] and [fail] without a game
 * write to this process's ([init]: a game's own process, or the launcher's last game, which LogExport reads).
 */
object ActivityLog {
    private const val TAG = "DragonRage"
    private const val KEEP = 3000
    private var file: File? = null
    private val stamp = SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.ROOT)
    private var writes = 0

    fun init(paths: GamePaths) {
        file = fileOf(paths)
    }

    fun file(): File? = file

    /** The diary of the game [paths] belong to ([game]: another of the same folder, BT2 for BT3's paths). */
    fun of(paths: GamePaths, game: Game = paths.game): Diary = Diary(fileOf(paths, game))

    private fun fileOf(paths: GamePaths, game: Game = paths.game): File =
        if (game == Game.BT2) File(paths.bt2Root, "user/activity.log") else File(paths.root, "app_activity.txt")

    /** One game's diary: its lines go to its file whichever game the process's own is. */
    class Diary(val file: File) {
        fun info(area: String, text: String) = ActivityLog.write(file, "I", area, text)
        fun warn(area: String, text: String) = ActivityLog.write(file, "W", area, text)
        fun fail(area: String, text: String, e: Throwable? = null) = ActivityLog.fail(file, area, text, e)
    }

    fun info(area: String, text: String) = write(file, "I", area, text)

    fun warn(area: String, text: String) = write(file, "W", area, text)

    fun fail(area: String, text: String, e: Throwable? = null) = fail(file, area, text, e)

    private fun fail(f: File?, area: String, text: String, e: Throwable?) {
        write(f, "E", area, if (e == null) text else "$text: ${e.javaClass.name}: ${e.message}")
        if (e != null) write(f, "E", area, Log.getStackTraceString(e).trimEnd().lines().take(40).joinToString("\n    ", "    "))
    }

    /** A picked file's name and size as the system gives them ("name.iso, 4.1 GB"), for the log. */
    fun describe(resolver: ContentResolver, uri: Uri): String = runCatching {
        resolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE), null, null, null)?.use { c ->
            if (!c.moveToFirst()) return@use null
            val name = c.getString(0) ?: "?"
            val size = if (c.isNull(1)) -1L else c.getLong(1)
            "\"$name\", " + (if (size >= 0) "$size bytes" else "size unknown") + ", ${uri.authority}"
        }
    }.getOrNull() ?: uri.toString()

    @Synchronized
    private fun write(f: File?, level: String, area: String, text: String) {
        when (level) {
            "E" -> Log.e(TAG, "[$area] $text")
            "W" -> Log.w(TAG, "[$area] $text")
            else -> Log.i(TAG, "[$area] $text")
        }
        if (f == null) return
        runCatching {
            f.parentFile?.mkdirs()
            f.appendText("${stamp.format(Date())} $level [$area] $text\n")
            if (++writes % 200 == 0 && f.length() > 600_000) {
                val lines = f.readLines()
                if (lines.size > KEEP) f.writeText(lines.takeLast(KEEP).joinToString("\n", postfix = "\n"))
            }
        }
    }

    /** The newest lines, for an exported log. */
    fun tail(lines: Int): List<String> = runCatching { file?.readLines()?.takeLast(lines) }.getOrNull() ?: emptyList()

    /** The newest lines of one game's diary. */
    fun tail(paths: GamePaths, lines: Int): List<String> =
        runCatching { fileOf(paths).takeIf { it.exists() }?.readLines()?.takeLast(lines) }.getOrNull() ?: emptyList()
}

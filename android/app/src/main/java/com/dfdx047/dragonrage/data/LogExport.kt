package com.dfdx047.dragonrage.data

import android.content.ContentValues
import android.content.Context
import android.net.Uri
import android.os.Build
import android.os.Environment
import android.provider.MediaStore
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/**
 * One text file for a bug report, saved in Downloads: the device, the game's own log of its last run (bt3_log.txt,
 * with a crash report when it crashed) and the app's log from the system (logcat: the app may read its own lines,
 * the launcher's and the game's, which run as the same app; the crash buffer has the system's report of a crash).
 */
class LogExport(private val context: Context, private val paths: GamePaths) {

    fun build(): String = buildString {
        val pm = context.packageManager
        val version = runCatching { pm.getPackageInfo(context.packageName, 0).versionName }.getOrNull() ?: "?"
        appendLine("Dragon Rage log  ${SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.ROOT).format(Date())}")
        appendLine("app ${context.packageName} $version")
        appendLine("device ${Build.MANUFACTURER} ${Build.MODEL} (${Build.DEVICE}), Android ${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT})")
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) appendLine("SoC ${Build.SOC_MANUFACTURER} ${Build.SOC_MODEL}")
        appendLine("hardware ${Build.HARDWARE}, board ${Build.BOARD}, ABIs ${Build.SUPPORTED_ABIS.joinToString()}")
        val mem = android.app.ActivityManager.MemoryInfo()
        (context.getSystemService(Context.ACTIVITY_SERVICE) as android.app.ActivityManager).getMemoryInfo(mem)
        appendLine("memory ${mem.totalMem / (1024 * 1024)} MB")
        appendLine("game data: " + (runCatching { paths.installedMarker.readText().replace('\n', ' ') }.getOrNull() ?: "not installed"))
        appendLine()
        appendLine("===== app_activity.txt (what the app did: installs, packs, mods, drivers, updates, errors) =====")
        val activity = ActivityLog.tail(paths, 1500) // (this game's own diary, not the last tab opened)
        if (activity.isEmpty()) appendLine("(empty)") else activity.forEach { appendLine(it) }
        appendLine()
        appendLine("===== the game folder =====")
        runCatching {
            paths.root.listFiles()?.sortedBy { it.name }?.forEach { f ->
                if (f.isDirectory) {
                    val all = f.walkTopDown().filter { it.isFile }.toList()
                    appendLine("${f.name}/  ${all.size} files, ${all.sumOf { it.length() } / (1024 * 1024)} MB")
                    if (f.name == "textures" || f.name == "textures_off" || f.name == "modlib" || f.name == "mods") {
                        f.listFiles()?.filter { it.isDirectory }?.sortedBy { it.name }?.forEach { appendLine("    ${it.name}/") }
                    }
                    if (f.name == "stages" || f.name == "songs") { // an added stage or song can be what crashed
                        f.listFiles()?.filter { it.isFile }?.sortedBy { it.name.lowercase() }?.forEach { s ->
                            val problem = if (f.name == "stages" && s.extension.equals("unk", true)) Mods.stageProblem(s) else null
                            appendLine("    ${s.name}  ${s.length()} bytes" + when (problem) {
                                StageProblem.WII -> "  (left out by the game: a Wii/big-endian stage)"
                                StageProblem.BAD -> "  (left out by the game: not a stage file it can read)"
                                null -> ""
                            })
                        }
                    }
                } else {
                    appendLine("${f.name}  ${f.length()} bytes")
                }
            }
        }.onFailure { appendLine("(could not be listed: ${it.message})") }
        runCatching { // the files the mods switched on put in place of the disc's (Mods.apply)
            val used = paths.mods.walkTopDown().filter { it.isFile }.map { it.relativeTo(paths.mods).path }.sorted().toList()
            if (used.isNotEmpty()) {
                appendLine("--- mod files in use (gamedata/mods)")
                used.take(200).forEach { appendLine("    $it") }
                if (used.size > 200) appendLine("    (${used.size - 200} more)")
            }
        }.onFailure { appendLine("(mod files could not be listed: ${it.message})") }
        for (name in listOf("bt3_settings.txt", "bt3_env.txt", "match_url.txt", "dragonnet_url.txt")) {
            val f = File(paths.root, name)
            if (f.exists()) {
                appendLine("--- $name")
                runCatching { f.readLines().take(200).forEach { appendLine(redactLine(it)) } }
            }
        }
        appendLine()
        appendLine("===== lobby_log.txt (lobby diagnostics) =====")
        val lobbyLog = File(paths.root, "lobby_log.txt")
        if (lobbyLog.exists()) {
            val (lines, skippedBytes) = runCatching { readTailLines(lobbyLog, 1000, 192 * 1024) }.getOrDefault(emptyList<String>() to 0L)
            if (skippedBytes > 0L) appendLine("(earlier ${skippedBytes / 1024} KB left out)")
            lines.forEach { appendLine(redactLine(it)) }
        } else {
            appendLine("(none: the game has not written lobby diagnostics yet)")
        }
        appendLine()
        appendLine("===== bt3_log.txt (the game's last run) =====")
        val log = File(paths.root, "bt3_log.txt")
        if (log.exists()) {
            /* (as every other part: a file that cannot be read is said so, and the report still goes out;
               read only the tail so a multi-megabyte log never triggers OutOfMemoryError on low-RAM devices) */
            runCatching { readTailLines(log, 3000, 512 * 1024) }.onSuccess { (lines, skippedBytes) ->
                if (skippedBytes > 0L) appendLine("(earlier ${skippedBytes / 1024} KB left out)")
                lines.forEach { appendLine(redactLine(it)) }
            }.onFailure { appendLine("(could not be read: ${it.message})") }
        } else {
            appendLine("(none: the game has not been started yet)")
        }
        for ((name, label) in listOf("bt3_log.1.txt" to "the run before", "bt3_log.2.txt" to "two runs before")) {
            val f = File(paths.root, name)
            if (!f.exists()) continue
            appendLine()
            appendLine("===== $name ($label, ${java.text.DateFormat.getDateTimeInstance().format(Date(f.lastModified()))}) =====")
            val (lines, skippedBytes) = runCatching { readTailLines(f, 600, 192 * 1024) }.getOrDefault(emptyList<String>() to 0L)
            if (skippedBytes > 0L) appendLine("(earlier ${skippedBytes / 1024} KB left out)")
            lines.forEach { appendLine(redactLine(it)) }
        }
        appendLine()
        appendLine("===== logcat (this app) =====")
        append(logcat("main,system,crash", 4000).lineSequence().joinToString("\n") { redactLine(it) })
        appendLine()
    }

    private fun readTailLines(file: File, maxLines: Int, maxBytes: Int): Pair<List<String>, Long> {
        val total = file.length()
        if (total <= 0L) return emptyList<String>() to 0L
        val start = (total - maxBytes.toLong()).coerceAtLeast(0L)
        val toRead = (total - start).toInt()
        val buf = ByteArray(toRead)
        java.io.RandomAccessFile(file, "r").use { raf ->
            raf.seek(start)
            var off = 0
            while (off < toRead) {
                val n = raf.read(buf, off, toRead - off)
                if (n <= 0) break
                off += n
            }
            val text = String(buf, 0, off, Charsets.UTF_8)
            val raw = text.lines()
            val trimmed = if (start > 0L && raw.size > 1) raw.drop(1) else raw
            val tail = if (trimmed.size > maxLines) trimmed.takeLast(maxLines) else trimmed
            return tail to start
        }
    }

    private fun redactLine(line: String): String {
        val trimmed = line.trimStart()
        val eq = trimmed.indexOf('=')
        if (eq > 0) {
            val key = trimmed.substring(0, eq).trim().lowercase(Locale.ROOT)
            if (key == "bt4_profile_key" || key == "bt4_profile_id" ||
                key.contains("secret") || key.contains("token") ||
                key.contains("password") || key.contains("recovery")) {
                return "${trimmed.substring(0, eq)}=[REDACTED]"
            }
        }
        var out = SENSITIVE_JSON_RE.replace(line, "\"$1\":\"[REDACTED]\"")
        out = SENSITIVE_HEADER_RE.replace(out, "$1[REDACTED]")
        out = RECOVERY_CODE_RE.replace(out, "[REDACTED-RECOVERY]")
        return out
    }

    private fun logcat(buffers: String, lines: Int): String = runCatching {
        val p = ProcessBuilder("logcat", "-d", "-v", "threadtime", "-b", buffers, "-t", lines.toString()).redirectErrorStream(true).start()
        val out = p.inputStream.bufferedReader().readText()
        p.waitFor()
        out
    }.getOrElse { "(logcat could not be read: ${it.message})\n" }

    /** Writes the report to Downloads; returns its address (for sharing) and its name.
     *  The report is made first, the file after: a report that could not be made left an empty file in Downloads before.
     *  The file is marked pending while it is written and unmarked after (MediaStore then records its real size: without
     *  it some phones kept the size 0, and apps that go by it, Discord, refused the file as empty). A file that could
     *  not be written is removed, never left empty. */
    fun saveToDownloads(): Pair<Uri, String> {
        val bytes = build().toByteArray()
        val name = "DragonRage-log-" + SimpleDateFormat("yyyyMMdd-HHmmss", Locale.ROOT).format(Date()) + ".txt"
        val resolver = context.contentResolver
        val values = ContentValues().apply {
            put(MediaStore.Downloads.DISPLAY_NAME, name)
            put(MediaStore.Downloads.MIME_TYPE, "text/plain")
            put(MediaStore.Downloads.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS)
            put(MediaStore.MediaColumns.IS_PENDING, 1)
        }
        val uri = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values)
            ?: throw IllegalStateException("Downloads is not available")
        try {
            val out = resolver.openOutputStream(uri) ?: throw IllegalStateException("the file in Downloads could not be opened")
            out.use { it.write(bytes) }
            resolver.update(uri, ContentValues().apply { put(MediaStore.MediaColumns.IS_PENDING, 0) }, null, null)
        } catch (e: Exception) {
            runCatching { resolver.delete(uri, null, null) }
            throw e
        }
        return uri to name
    }

    companion object {
        private val SENSITIVE_JSON_RE = Regex(
            "\"(secret|token|recovery|password|host_key|join_key|refresh_token|access_token|credential|admin)\"\\s*:\\s*\"[^\"]*\"",
            RegexOption.IGNORE_CASE,
        )
        private val SENSITIVE_HEADER_RE = Regex(
            "(Authorization:\\s*Bearer\\s+|X-BT3-Sign:\\s*)[A-Za-z0-9._~+/=-]+",
            RegexOption.IGNORE_CASE,
        )
        private val RECOVERY_CODE_RE = Regex("\\b[2-9A-HJ-NP-Z]{4}-[2-9A-HJ-NP-Z]{4}-[2-9A-HJ-NP-Z]{4}-[2-9A-HJ-NP-Z]{4}\\b")
    }
}

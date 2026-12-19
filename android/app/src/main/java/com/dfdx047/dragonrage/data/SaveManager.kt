package com.dfdx047.dragonrage.data

import android.app.Application
import android.net.Uri
import com.dfdx047.dragonrage.R
import java.io.File
import java.io.IOException
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.zip.ZipEntry
import java.util.zip.ZipInputStream
import java.util.zip.ZipOutputStream
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch

/**
 * A game's saves (its memory cards) out to one .zip and back, for a reinstall from scratch or another phone (1.1).
 * The same for the three games, each on its own folder: BT3 <root>/saves, BT4 <root>/bt4/saves, BT2 <root>/bt2/saves.
 *
 * Export: every file of the folder, and a small manifest naming the game ([MANIFEST]), so a BT2 backup is never put
 * into BT3. Import: the zip is checked (no entry outside the folder, a save inside, the manifest's game), unpacked
 * beside the folder, and only then the folder in use is moved to saves_backup/<date> and the new one put in its
 * place: nothing is lost, and the last [KEEP] automatic copies can be restored from the Saves page.
 */
class SaveManager(
    private val app: Application,
    val saves: File,
    private val gameId: String,
    private val scope: CoroutineScope,
    private val say: (String) -> Unit,
) {
    data class Entry(val name: String, val size: Long, val modified: Long)
    data class Backup(val dir: File, val label: String, val files: Int, val bytes: Long)

    private val backupRoot = File(saves.parentFile, "saves_backup")
    private val diary = ActivityLog.of(GamePaths(app, Game.of(gameId))) // (this game's, not the last-loaded tab's)

    private val _files = MutableStateFlow<List<Entry>>(emptyList())
    val files: StateFlow<List<Entry>> = _files.asStateFlow()
    private val _backups = MutableStateFlow<List<Backup>>(emptyList())
    val backups: StateFlow<List<Backup>> = _backups.asStateFlow()
    private val _busy = MutableStateFlow(false)
    val busy: StateFlow<Boolean> = _busy.asStateFlow()

    /** The name a new export is offered under (the system's "save as" asks with it). */
    fun exportName(): String =
        "DragonRage-${gameId.uppercase()}-saves-" + SimpleDateFormat("yyyy-MM-dd-HHmm", Locale.ROOT).format(Date()) + ".zip"

    fun refresh() = scope.launch(Dispatchers.IO) { reload() }

    private fun reload() {
        _files.value = walk(saves).map { (rel, f) -> Entry(rel, f.length(), f.lastModified()) }.sortedBy { it.name.lowercase() }
        _backups.value = backupRoot.listFiles()?.filter { it.isDirectory }?.sortedByDescending { it.name }?.map { d ->
            val all = walk(d)
            Backup(d, d.name, all.size, all.sumOf { it.second.length() })
        }.orEmpty()
    }

    /** Every file under [dir], with its path from [dir] ("/" between folders). */
    private fun walk(dir: File): List<Pair<String, File>> =
        if (!dir.isDirectory) emptyList()
        else dir.walkTopDown().filter { it.isFile && !it.name.endsWith(".tmp") }.map { it.relativeTo(dir).invariantSeparatorsPath to it }.toList()

    fun export(to: Uri) = work {
        val all = walk(saves)
        if (all.isEmpty()) throw IOException(app.getString(R.string.saves_none_to_export))
        app.contentResolver.openOutputStream(to)?.use { raw ->
            ZipOutputStream(raw.buffered()).use { zip ->
                zip.putNextEntry(ZipEntry(MANIFEST))
                zip.write("game=$gameId\nfiles=${all.size}\napp=Dragon Rage\n".toByteArray())
                zip.closeEntry()
                for ((rel, f) in all) {
                    zip.putNextEntry(ZipEntry("saves/$rel").apply { time = f.lastModified() })
                    f.inputStream().use { it.copyTo(zip) }
                    zip.closeEntry()
                }
            }
        } ?: throw IOException(app.getString(R.string.err_open_file))
        diary.info("saves", "$gameId: exported ${all.size} files")
        say(app.getString(R.string.saves_exported, all.size))
    }

    fun import(from: Uri) = work {
        val stage = File(saves.parentFile, "saves_import").apply { deleteRecursively(); mkdirs() }
        try {
            var manifestGame: String? = null
            var count = 0
            app.contentResolver.openInputStream(from)?.use { raw ->
                ZipInputStream(raw.buffered()).use { zip ->
                    while (true) {
                        val e = zip.nextEntry ?: break
                        val name = e.name.replace('\\', '/')
                        if (name == MANIFEST) {
                            manifestGame = zip.readBytes().decodeToString().lineSequence()
                                .firstOrNull { it.startsWith("game=") }?.substringAfter("game=")?.trim()
                            continue
                        }
                        if (e.isDirectory) continue
                        // a zip of ours keeps the files under saves/; one made by hand may have them at its top
                        val rel = name.removePrefix("saves/")
                        if (rel.isEmpty() || rel.startsWith("/") || rel.split('/').any { it == ".." } || rel.contains(':')) {
                            throw IOException(app.getString(R.string.err_zip_entry, name))
                        }
                        val out = File(stage, rel)
                        if (!out.canonicalPath.startsWith(stage.canonicalPath + File.separator)) throw IOException(app.getString(R.string.err_zip_entry, name))
                        out.parentFile?.mkdirs()
                        out.outputStream().use { zip.copyTo(it) }
                        count++
                    }
                }
            } ?: throw IOException(app.getString(R.string.err_open_file))
            val other = manifestGame
            if (other != null && other != gameId) throw IOException(app.getString(R.string.saves_wrong_game, other.uppercase(), gameId.uppercase()))
            if (count == 0) throw IOException(app.getString(R.string.saves_zip_empty))
            val kept = keepCurrent()
            if (saves.exists() && !saves.deleteRecursively()) throw IOException(app.getString(R.string.msg_error))
            if (!stage.renameTo(saves)) {
                stage.copyRecursively(saves, overwrite = true)
                stage.deleteRecursively()
            }
            diary.info("saves", "$gameId: imported $count files (the previous ones kept in ${kept?.name ?: "-"})")
            say(app.getString(R.string.saves_imported, count))
        } finally {
            stage.deleteRecursively()
        }
    }

    fun restore(b: Backup) = work {
        // The backup is copied aside FIRST: keepCurrent() below may prune the oldest backup, which can be this one
        // (with KEEP backups, restoring the oldest deleted it and left the saves folder empty).
        val stage = File(saves.parentFile, "saves_restore").apply { deleteRecursively(); mkdirs() }
        try {
            if (walk(b.dir).isEmpty()) throw IOException(app.getString(R.string.saves_zip_empty))
            b.dir.copyRecursively(stage, overwrite = true)
            val kept = keepCurrent()
            if (saves.exists() && !saves.deleteRecursively()) throw IOException(app.getString(R.string.msg_error))
            if (!stage.renameTo(saves)) {
                stage.copyRecursively(saves, overwrite = true)
            }
            diary.info("saves", "$gameId: restored ${b.label} (the previous ones kept in ${kept?.name ?: "-"})")
            say(app.getString(R.string.saves_restored, b.label))
        } finally {
            stage.deleteRecursively()
        }
    }

    fun delete(b: Backup) = work {
        b.dir.deleteRecursively()
    }

    /** The saves in use copied to saves_backup/<date> (when there are any); the oldest past [KEEP] go. */
    private fun keepCurrent(): File? {
        if (walk(saves).isEmpty()) return null
        val dir = File(backupRoot, SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", Locale.ROOT).format(Date()))
        saves.copyRecursively(dir, overwrite = true)
        backupRoot.listFiles()?.filter { it.isDirectory }?.sortedByDescending { it.name }?.drop(KEEP)?.forEach { it.deleteRecursively() }
        return dir
    }

    private fun work(block: () -> Unit) {
        if (_busy.value) return
        _busy.value = true
        scope.launch(Dispatchers.IO) {
            try {
                block()
            } catch (e: Exception) {
                diary.fail("saves", "$gameId: failed", e)
                say(e.message ?: app.getString(R.string.msg_error))
            } finally {
                reload()
                _busy.value = false
            }
        }
    }

    companion object {
        const val MANIFEST = "dragonrage-saves.txt"
        const val KEEP = 5
    }
}

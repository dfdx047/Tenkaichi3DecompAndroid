package com.dfdx047.dragonrage.data

import android.content.ContentResolver
import android.content.Context
import android.net.Uri
import android.os.StatFs
import android.util.Log
import com.dfdx047.dragonrage.R
import java.io.File
import java.io.FileInputStream
import java.io.InputStream
import java.io.SequenceInputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Collections
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/** Thrown when the user picks only one part of a split archive (e.g. .zip.001 alone without .zip.002). */
class SplitZipIncompleteException(message: String) : IllegalArgumentException(message)

data class TexturePack(
    val name: String,
    val enabled: Boolean,
    val textures: Int,
    val bytes: Long,
    val dir: File,
)

/**
 * Texture packs made for the game under PCSX2. The engine reads every `.dds` / `.png` named
 * `<texture hash>-[<palette hash>-]<bits>` at any depth below `textures/` (port/src/gs/gs_texpack.c), so a
 * pack is simply a folder there; switched off, it moves to `textures_off/`.
 *
 * Supports both single `.zip` archives and multi-part split archives (`.zip.001` + `.zip.002` ...)
 * streamed directly into `textures/` with zero temporary merged copy.
 */
class TexturePacks(private val context: Context, private val paths: GamePaths, private val resolver: ContentResolver) {

    fun freeSpaceBytes(): Long = runCatching {
        paths.root.mkdirs()
        StatFs(paths.root.path).availableBytes
    }.getOrElse { paths.root.usableSpace }

    fun list(): List<TexturePack> {
        fun scan(dir: File, enabled: Boolean) = dir.listFiles { f -> f.isDirectory }.orEmpty().map { d ->
            var count = 0
            var bytes = 0L
            d.walkTopDown().filter { it.isFile }.forEach {
                bytes += it.length()
                if (isReplacement(it.name)) count++
            }
            TexturePack(d.name, enabled, count, bytes, d)
        }
        return (scan(paths.textures, true) + scan(paths.texturesOff, false)).sortedBy { it.name.lowercase() }
    }

    /** Unpacks a single zip or a multi-part split zip (.zip.001, .zip.002, ...). */
    suspend fun import(uri: Uri, onProgress: (String) -> Unit): TexturePack = importMany(listOf(uri), onProgress)

    suspend fun importMany(uris: List<Uri>, onProgress: (String) -> Unit): TexturePack = withContext(Dispatchers.IO) {
        if (uris.isEmpty()) throw IllegalArgumentException(context.getString(R.string.err_open_file))
        if (uris.size == 1) {
            val uri = uris[0]
            val fileName = resolver.displayName(uri)
            if (Regex("""\.(zip|7z|rar)\.\d+""", RegexOption.IGNORE_CASE).containsMatchIn(fileName)) {
                throw SplitZipIncompleteException(context.getString(R.string.err_split_zip_pick_all))
            }
            val isZip = resolver.openInputStream(uri)?.use { it.read() == 'P'.code && it.read() == 'K'.code }
                ?: throw IllegalStateException(context.getString(R.string.err_open_file))
            if (!isZip) throw IllegalArgumentException(context.getString(R.string.err_zip_only))
            checkRoom(zipUnpackedSize { resolver.openFileDescriptor(uri, "r")?.let { android.os.ParcelFileDescriptor.AutoCloseInputStream(it).channel } })
            return@withContext importFrom(
                cleanPackName(fileName),
                { resolver.openInputStream(uri) ?: throw IllegalStateException(context.getString(R.string.err_open_file)) },
                onProgress,
            )
        }

        // Multi-part split zip (.zip.001, .zip.002, ...): sort by part number/name so stream order is exact!
        val sorted = uris.map { it to resolver.displayName(it) }.sortedWith(compareBy({ splitPartIndex(it.second) }, { it.second.lowercase() }))
        val firstUri = sorted.first().first
        val firstName = sorted.first().second
        if (Regex("""\.(zip|7z|rar)\.\d+""", RegexOption.IGNORE_CASE).containsMatchIn(firstName) && splitPartIndex(firstName) > 1) {
            throw SplitZipIncompleteException(context.getString(R.string.err_split_zip_pick_all))
        }
        val isZip = resolver.openInputStream(firstUri)?.use { it.read() == 'P'.code && it.read() == 'K'.code }
            ?: throw IllegalStateException(context.getString(R.string.err_open_file))
        if (!isZip) throw IllegalArgumentException(context.getString(R.string.err_zip_only))

        // Estimate exact uncompressed size from the final part's ZIP Central Directory when available
        val unpacked = splitZipUnpackedSizeUris(sorted.map { it.first })
        checkRoom(unpacked)
        Log.i("bt3", "texture split import: ${sorted.size} parts (${sorted.joinToString { it.second }}), unpacked=${unpacked?.let { formatBytes(it) } ?: "unknown"}")

        importFrom(
            cleanPackName(firstName),
            { openSequentialUris(sorted.map { it.first }) },
            onProgress,
        )
    }

    /** Unpacks already-downloaded split files (.zip.001, .zip.002, ...) directly into textures/. */
    suspend fun importSplitFiles(rawName: String, partFiles: List<File>, onProgress: (String) -> Unit): TexturePack = withContext(Dispatchers.IO) {
        val sorted = partFiles.sortedWith(compareBy({ splitPartIndex(it.name) }, { it.name.lowercase() }))
        val unpacked = splitZipUnpackedSizeFiles(sorted)
        checkRoom(unpacked)
        importFrom(
            cleanPackName(rawName),
            { openSequentialFiles(sorted) },
            onProgress,
        )
    }

    private fun openSequentialUris(uris: List<Uri>): InputStream {
        val streams = uris.map { u ->
            resolver.openInputStream(u) ?: throw IllegalStateException(context.getString(R.string.err_open_file))
        }
        return object : SequenceInputStream(Collections.enumeration(streams)) {
            override fun close() {
                var firstErr: Throwable? = null
                for (s in streams) {
                    runCatching { s.close() }.onFailure { if (firstErr == null) firstErr = it }
                }
                runCatching { super.close() }
                if (firstErr != null) throw firstErr
            }
        }
    }

    private fun openSequentialFiles(files: List<File>): InputStream {
        val streams = files.map { FileInputStream(it) }
        return object : SequenceInputStream(Collections.enumeration(streams)) {
            override fun close() {
                var firstErr: Throwable? = null
                for (s in streams) {
                    runCatching { s.close() }.onFailure { if (firstErr == null) firstErr = it }
                }
                runCatching { super.close() }
                if (firstErr != null) throw firstErr
            }
        }
    }

    /**
     * Reads the EOCD + Central Directory from the final split part to calculate the exact uncompressed size
     * (e.g. BT4-HD-Light-v1.0.zip.001 + .002 -> 48,740 entries = 18.45 GiB / 19.81 GB).
     */
    private fun splitZipUnpackedSizeUris(parts: List<Uri>): Long? = runCatching {
        val sizes = parts.map { u ->
            resolver.openFileDescriptor(u, "r")?.use { it.statSize } ?: return@runCatching null
        }
        if (sizes.any { it <= 0L }) return@runCatching null
        val prevBytes = sizes.dropLast(1).sum()
        val lastSize = sizes.last()
        resolver.openFileDescriptor(parts.last(), "r")?.use { pfd ->
            val ch = FileInputStream(pfd.fileDescriptor).channel
            parseSplitCentralDirUnpacked(ch, prevBytes, lastSize)
        }
    }.getOrNull()

    private fun splitZipUnpackedSizeFiles(parts: List<File>): Long? = runCatching {
        if (parts.isEmpty()) return@runCatching null
        val prevBytes = parts.dropLast(1).sumOf { it.length() }
        val last = parts.last()
        FileInputStream(last).channel.use { ch ->
            parseSplitCentralDirUnpacked(ch, prevBytes, last.length())
        }
    }.getOrNull()

    private fun parseSplitCentralDirUnpacked(ch: java.nio.channels.FileChannel, prevBytes: Long, lastSize: Long): Long? {
        val tailLen = minOf(lastSize, 65557L).toInt()
        val tailBuf = ByteBuffer.allocate(tailLen)
        ch.position(lastSize - tailLen)
        while (tailBuf.hasRemaining()) if (ch.read(tailBuf) <= 0) break
        val tail = tailBuf.array()
        var eocd = -1
        for (i in tail.size - 22 downTo 0) {
            if (tail[i] == 0x50.toByte() && tail[i + 1] == 0x4B.toByte() && tail[i + 2] == 0x05.toByte() && tail[i + 3] == 0x06.toByte()) {
                eocd = i
                break
            }
        }
        if (eocd < 0) return null
        val eb = ByteBuffer.wrap(tail, eocd, 22).order(ByteOrder.LITTLE_ENDIAN)
        val cdSize = eb.getInt(12).toLong() and 0xFFFFFFFFL
        val cdOfs = eb.getInt(16).toLong() and 0xFFFFFFFFL
        val cdStartInLast = cdOfs - prevBytes
        if (cdStartInLast < 0 || cdStartInLast + cdSize > lastSize || cdSize > 64L * 1024 * 1024) return null
        val cdBuf = ByteBuffer.allocate(cdSize.toInt())
        ch.position(cdStartInLast)
        while (cdBuf.hasRemaining()) if (ch.read(cdBuf) <= 0) break
        val cd = cdBuf.array()
        val cb = ByteBuffer.wrap(cd).order(ByteOrder.LITTLE_ENDIAN)
        var pos = 0
        var sum = 0L
        while (pos + 46 <= cd.size) {
            if (cb.getInt(pos) != 0x02014B50) break
            val usize = cb.getInt(pos + 24).toLong() and 0xFFFFFFFFL
            val nlen = cb.getShort(pos + 28).toInt() and 0xFFFF
            val elen = cb.getShort(pos + 30).toInt() and 0xFFFF
            val clen = cb.getShort(pos + 32).toInt() and 0xFFFF
            sum += usize
            pos += 46 + nlen + elen + clen
        }
        return if (sum > 0L) sum else null
    }

    /**
     * Refuses a pack that cannot fit before anything is unpacked.
     * [unpacked] null (size not known in advance): checked while unpacking instead.
     */
    fun checkRoom(unpacked: Long?) {
        val free = freeSpaceBytes()
        Log.i("bt3", "texture import: ${if (unpacked == null) "unpacked size not known in advance" else "takes ${formatBytes(unpacked)} unpacked"}, ${formatBytes(free)} free")
        if (unpacked != null && unpacked + (64L shl 20) > free) {
            throw IllegalArgumentException(context.getString(R.string.err_no_space, formatBytes(unpacked), formatBytes(free)))
        }
    }

    /** The same from any stream (a downloaded file); [rawName] becomes the pack's folder name. */
    suspend fun importStream(rawName: String, input: InputStream, onProgress: (String) -> Unit): TexturePack =
        importOnce(rawName, input, Charsets.UTF_8, onProgress)

    /**
     * Imports from a source that can be opened again: zips made on Windows often name their files in the old DOS
     * encoding, which Java refuses as UTF-8 ("MALFORMED"); then it is read once more in that encoding.
     */
    suspend fun importFrom(rawName: String, open: () -> InputStream, onProgress: (String) -> Unit): TexturePack = try {
        open().use { importOnce(rawName, it, Charsets.UTF_8, onProgress) }
    } catch (e: IllegalArgumentException) {
        if (e.message?.contains("MALFORMED", ignoreCase = true) != true) throw e
        Log.w("bt3", "texture import: the zip's names are not UTF-8; reading them as CP437")
        open().use { importOnce(rawName, it, java.nio.charset.Charset.forName("IBM437"), onProgress) }
    }

    private suspend fun importOnce(
        rawName: String,
        input: InputStream,
        charset: java.nio.charset.Charset,
        onProgress: (String) -> Unit,
    ): TexturePack = withContext(Dispatchers.IO) {
        val name = safeName(rawName)
        val stagingRoot = File(paths.root, ".import").also { it.mkdirs() }
        stagingRoot.listFiles().orEmpty().forEach {
            Log.w("bt3", "texture import: removing what an unfinished import left: ${it.name}, ${formatBytes(it.sizeDeep())}")
            it.deleteRecursively()
        }
        val staging = uniqueChild(stagingRoot, name)
        staging.mkdirs()
        Log.i("bt3", "texture import: \"$rawName\" into ${paths.textures}")
        var unpacked = 0L
        try {
            var found = 0
            val others = mutableListOf<String>()
            val firstNames = mutableListOf<String>()
            val files = try {
                unzip(input, staging, onBytes = { unpacked = it; onProgress(context.getString(R.string.progress_extracting, formatBytes(it))) }, charset = charset) { rel ->
                    val file = rel.substringAfterLast('/').trim()
                    if (firstNames.size < 3) firstNames += rel
                    if (isReplacement(file)) found++ else if (others.size < 3 && (file.endsWith(".png", true) || file.endsWith(".dds", true))) others += file
                }
            } catch (e: java.util.zip.ZipException) {
                Log.w("bt3", "texture import: the zip cannot be read", e)
                val m = e.message.orEmpty()
                if (m.contains("compression method", true) || m.contains("DEFLATED", true) || m.contains("encrypt", true)) {
                    throw IllegalArgumentException(context.getString(R.string.err_zip_method))
                }
                throw e
            }
            Log.i("bt3", "texture import: $files files, $found replacement textures" + (if (others.isEmpty()) "" else ", other images: ${others.joinToString()}") +
                ", first entries: ${firstNames.joinToString(" | ")}")
            if (files == 0) throw IllegalArgumentException(context.getString(R.string.err_zip_empty))
            if (found == 0) {
                val msg = context.getString(R.string.err_no_textures)
                throw IllegalArgumentException(if (others.isEmpty()) msg else msg + " " + context.getString(R.string.err_no_textures_seen, others.joinToString()))
            }
            paths.textures.mkdirs()
            val dest = uniqueChild(paths.textures, name)
            if (!staging.renameTo(dest)) {
                staging.copyRecursively(dest, overwrite = true)
            }
            val pack = list().firstOrNull { it.dir.canonicalPath == dest.canonicalPath }
                ?: throw IllegalStateException(context.getString(R.string.err_open_file))
            Log.i("bt3", "texture import: \"${pack.name}\" ready, ${pack.textures} textures, ${formatBytes(pack.bytes)}")
            pack
        } catch (e: Exception) {
            if (e !is kotlinx.coroutines.CancellationException) Log.w("bt3", "texture import failed: ${e.message}", e)
            if (e.isNoSpace()) throw IllegalArgumentException(context.getString(R.string.err_no_space_during, formatBytes(unpacked)), e)
            throw e
        } finally {
            staging.deleteRecursively()
        }
    }

    suspend fun setEnabled(pack: TexturePack, enabled: Boolean) = withContext(Dispatchers.IO) {
        if (pack.enabled == enabled) return@withContext
        val dest = uniqueChild(if (enabled) paths.textures else paths.texturesOff, pack.name)
        if (!pack.dir.renameTo(dest)) {
            pack.dir.copyRecursively(dest, overwrite = true)
            pack.dir.deleteRecursively()
        }
    }

    suspend fun delete(pack: TexturePack) = withContext(Dispatchers.IO) { pack.dir.deleteRecursively() }

    companion object {
        private val NAME = Regex("^[0-9a-fA-F]+-([0-9a-fA-F]+-)?[0-9a-fA-F]+\\.(dds|png)$", RegexOption.IGNORE_CASE)
        fun isReplacement(fileName: String) = NAME.matches(fileName)

        fun splitPartIndex(name: String): Int {
            Regex("""\.(\d{3})$""").find(name)?.groupValues?.get(1)?.toIntOrNull()?.let { return it }
            Regex("""part[_\s-]*(\d+)""", RegexOption.IGNORE_CASE).find(name)?.groupValues?.get(1)?.toIntOrNull()?.let { return it }
            return 0
        }

        fun cleanPackName(fileName: String): String =
            fileName.replace(Regex("""\.zip\.\d{3}$""", RegexOption.IGNORE_CASE), "")
                .replace(Regex("""\.zip$""", RegexOption.IGNORE_CASE), "")
                .ifBlank { "TexturePack" }
    }
}

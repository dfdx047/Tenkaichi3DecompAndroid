// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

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
        fun scan(dir: File, enabled: Boolean) = dir.listFiles { f -> f.isDirectory && !f.name.startsWith(".") }.orEmpty().map { d ->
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

    /** Persistent resume directory for an in-progress extraction (survives exit/cancel without corrupting files). */
    private fun resumeStagingDir(packName: String): File {
        paths.textures.mkdirs()
        return File(paths.textures, ".unpacking_${safeName(packName)}").apply { mkdirs() }
    }

    /** Returns names of any unfinished pack extractions sitting ready to resume. */
    fun pendingResumes(): List<String> =
        paths.textures.listFiles { f -> f.isDirectory && f.name.startsWith(".unpacking_") }
            .orEmpty().map { it.name.removePrefix(".unpacking_") }

    private fun readMagic(uri: Uri): ByteArray? = runCatching {
        resolver.openInputStream(uri)?.use { ins ->
            val buf = ByteArray(8)
            val n = ins.read(buf)
            if (n >= 4) buf.copyOf(n) else null
        }
    }.getOrNull()

    private fun isZipMagic(m: ByteArray?) = m != null && m.size >= 2 && m[0] == 0x50.toByte() && m[1] == 0x4B.toByte()
    private fun isRarMagic(m: ByteArray?) = m != null && m.size >= 4 &&
        m[0] == 0x52.toByte() && m[1] == 0x61.toByte() && m[2] == 0x72.toByte() && m[3] == 0x21.toByte()

    private fun formatNeonProgress(doneBytes: Long, totalBytes: Long, doneFiles: Long, totalFiles: Long, skipped: Long): String {
        val pct = if (totalBytes > 0L) " (${((doneBytes * 100L) / totalBytes).coerceIn(0, 100)}%)" else ""
        val tot = if (totalBytes > 0L) " / ${formatBytes(totalBytes)}" else ""
        val filesPart = if (totalFiles > 0L) " · $doneFiles/$totalFiles arq." else if (doneFiles > 0L) " · $doneFiles arq." else ""
        val resumePart = if (skipped > 0L) " · $skipped retomados" else ""
        return "NEON: ${formatBytes(doneBytes)}$tot$pct$filesPart$resumePart"
    }

    /** Unpacks a single .zip/.rar or a multi-part split .zip.001 + .zip.002 using ARM64 NEON native extractor with crash-safe resume & validation. */
    suspend fun import(uri: Uri, onProgress: (String) -> Unit): TexturePack = importMany(listOf(uri), onProgress)

    suspend fun importMany(uris: List<Uri>, onProgress: (String) -> Unit): TexturePack = withContext(Dispatchers.IO) {
        if (uris.isEmpty()) throw IllegalArgumentException(context.getString(R.string.err_open_file))
        if (uris.size == 1) {
            val uri = uris[0]
            val fileName = resolver.displayName(uri)
            if (Regex("""\.(zip|7z|rar)\.\d+""", RegexOption.IGNORE_CASE).containsMatchIn(fileName)) {
                throw SplitZipIncompleteException(context.getString(R.string.err_split_zip_pick_all))
            }
            val magic = readMagic(uri) ?: throw IllegalStateException(context.getString(R.string.err_open_file))
            val packName = cleanPackName(fileName)

            // Native ARM64 NEON SMP RAR4 & RAR5 extraction (fixes BT3 MediaFire .rar directly!)
            if (isRarMagic(magic)) {
                return@withContext importNativeRarUri(packName, uri, onProgress)
            }
            if (!isZipMagic(magic)) throw IllegalArgumentException(context.getString(R.string.err_zip_only))

            val staging = resumeStagingDir(packName)
            val alreadyBytes = staging.sizeDeep()
            val unpacked = zipUnpackedSize { resolver.openFileDescriptor(uri, "r")?.let { android.os.ParcelFileDescriptor.AutoCloseInputStream(it).channel } }
            checkRoom(unpacked?.let { (it - alreadyBytes).coerceAtLeast(0L) })

            if (NativeTexExtractor.available) {
                val pfd = resolver.openFileDescriptor(uri, "r")
                if (pfd != null) {
                    val sz = pfd.statSize
                    if (sz > 0L) {
                        val nativePack = try {
                            extractZipNativeAndFinalize(packName, intArrayOf(pfd.fd), longArrayOf(sz), staging, onProgress)
                        } finally {
                            runCatching { pfd.close() }
                        }
                        if (nativePack != null) return@withContext nativePack
                    } else {
                        runCatching { pfd.close() }
                    }
                }
            }
            return@withContext importFrom(
                packName,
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
        val magic = readMagic(firstUri) ?: throw IllegalStateException(context.getString(R.string.err_open_file))
        if (!isZipMagic(magic)) throw IllegalArgumentException(context.getString(R.string.err_zip_only))

        val packName = cleanPackName(firstName)
        val staging = resumeStagingDir(packName)
        val alreadyBytes = staging.sizeDeep()
        val unpacked = splitZipUnpackedSizeUris(sorted.map { it.first })
        checkRoom(unpacked?.let { (it - alreadyBytes).coerceAtLeast(0L) })
        Log.i("bt3", "texture split import: ${sorted.size} parts (${sorted.joinToString { it.second }}), unpacked=${unpacked?.let { formatBytes(it) } ?: "unknown"}")

        if (NativeTexExtractor.available) {
            val pfds = sorted.mapNotNull { resolver.openFileDescriptor(it.first, "r") }
            if (pfds.size == sorted.size && pfds.all { it.statSize > 0L }) {
                val nativePack = try {
                    extractZipNativeAndFinalize(
                        packName,
                        pfds.map { it.fd }.toIntArray(),
                        pfds.map { it.statSize }.toLongArray(),
                        staging,
                        onProgress,
                    )
                } finally {
                    pfds.forEach { runCatching { it.close() } }
                }
                if (nativePack != null) return@withContext nativePack
            } else {
                pfds.forEach { runCatching { it.close() } }
            }
        }

        importFrom(
            packName,
            { openSequentialUris(sorted.map { it.first }) },
            onProgress,
        )
    }

    /** Unpacks already-downloaded split files (.zip.001, .zip.002, ...) directly into textures/ via ARM64 NEON multi-threaded extractor. */
    suspend fun importSplitFiles(rawName: String, partFiles: List<File>, onProgress: (String) -> Unit): TexturePack = withContext(Dispatchers.IO) {
        val sorted = partFiles.sortedWith(compareBy({ splitPartIndex(it.name) }, { it.name.lowercase() }))
        val packName = cleanPackName(rawName)
        val staging = resumeStagingDir(packName)
        val alreadyBytes = staging.sizeDeep()
        val unpacked = splitZipUnpackedSizeFiles(sorted)
        checkRoom(unpacked?.let { (it - alreadyBytes).coerceAtLeast(0L) })

        if (NativeTexExtractor.available) {
            val pfds = sorted.map { android.os.ParcelFileDescriptor.open(it, android.os.ParcelFileDescriptor.MODE_READ_ONLY) }
            val nativePack = try {
                extractZipNativeAndFinalize(
                    packName,
                    pfds.map { it.fd }.toIntArray(),
                    sorted.map { it.length() }.toLongArray(),
                    staging,
                    onProgress,
                )
            } finally {
                pfds.forEach { runCatching { it.close() } }
            }
            if (nativePack != null) return@withContext nativePack
        }

        importFrom(
            packName,
            { openSequentialFiles(sorted) },
            onProgress,
        )
    }

    /** Native ARM64 NEON multi-threaded ZIP / Split-ZIP extractor with crash-safe resume + final validation. Returns null only if compression needs Commons Compress fallback. */
    private suspend fun extractZipNativeAndFinalize(
        packName: String,
        fds: IntArray,
        sizes: LongArray,
        staging: File,
        onProgress: (String) -> Unit,
    ): TexturePack? {
        val ctx = kotlin.coroutines.coroutineContext
        val cb = object : NativeTexExtractor.ProgressCallback {
            override fun onProgress(doneBytes: Long, totalBytes: Long, doneFiles: Long, totalFiles: Long, skippedResumed: Long): Boolean {
                onProgress(formatNeonProgress(doneBytes, totalBytes, doneFiles, totalFiles, skippedResumed))
                return ctx[kotlinx.coroutines.Job]?.isActive != false
            }
        }
        onProgress("Iniciando extração acelerada (ARM NEON)...")
        val res = NativeTexExtractor.extractZipFds(fds, sizes, staging.absolutePath, cb)
        return handleNativeResult(packName, staging, res, onProgress, allowFallback = true)
    }

    /** Native ARM64 NEON SMP RAR4/RAR5 extractor (fixes BT3 MediaFire .rar directly!) with crash-safe resume + final validation. */
    private suspend fun importNativeRarUri(packName: String, uri: Uri, onProgress: (String) -> Unit): TexturePack {
        if (!NativeTexExtractor.available) {
            throw IllegalArgumentException(context.getString(R.string.err_zip_only))
        }
        val staging = resumeStagingDir(packName)
        val pfd = resolver.openFileDescriptor(uri, "r")
            ?: throw IllegalStateException(context.getString(R.string.err_open_file))
        val ctx = kotlin.coroutines.coroutineContext
        val cb = object : NativeTexExtractor.ProgressCallback {
            override fun onProgress(doneBytes: Long, totalBytes: Long, doneFiles: Long, totalFiles: Long, skippedResumed: Long): Boolean {
                onProgress(formatNeonProgress(doneBytes, totalBytes, doneFiles, totalFiles, skippedResumed))
                return ctx[kotlinx.coroutines.Job]?.isActive != false
            }
        }
        onProgress("Extraindo RAR nativo (ARM NEON)...")
        val res = try {
            NativeTexExtractor.extractRarFd(pfd.fd, staging.absolutePath, cb)
        } finally {
            runCatching { pfd.close() }
        }
        return handleNativeResult(packName, staging, res, onProgress, allowFallback = false)
            ?: throw IllegalArgumentException(context.getString(R.string.err_zip_method))
    }

    private fun handleNativeResult(
        packName: String,
        staging: File,
        res: NativeTexExtractor.Result,
        onProgress: (String) -> Unit,
        allowFallback: Boolean,
    ): TexturePack? {
        when (res.status) {
            -2 -> {
                if (allowFallback) {
                    Log.i("bt3", "native zip returned unsupported method (-2); falling back to Commons Compress")
                    return null
                }
                throw IllegalArgumentException(context.getString(R.string.err_zip_method))
            }
            -3 -> throw IllegalArgumentException(context.getString(R.string.err_no_space_during, formatBytes(res.totalBytes)))
            -4 -> throw kotlinx.coroutines.CancellationException("Extração pausada; progresso preservado para retomada.")
            -5 -> throw IllegalStateException("Validação final detectou ${res.failedCount} arquivo(s) corrompido(s). Tente importar novamente para reparar automaticamente.")
            0 -> {
                if (res.totalFiles <= 0L) throw IllegalArgumentException(context.getString(R.string.err_zip_empty))
                if (res.replacementTextures <= 0L) throw IllegalArgumentException(context.getString(R.string.err_no_textures))
                onProgress("Validado 100%: ${res.verifiedOk} arquivos íntegros (${res.replacementTextures} texturas)!")
                return finalizeVerifiedStaging(packName, staging)
            }
            else -> {
                if (allowFallback) {
                    Log.w("bt3", "native zip returned status ${res.status}; falling back to Commons Compress")
                    return null
                }
                throw IllegalArgumentException("Não foi possível ler o arquivo .rar (código ${res.status}). Verifique se o download terminou completo.")
            }
        }
    }

    private fun finalizeVerifiedStaging(packName: String, staging: File): TexturePack {
        // Clean any leftover .part temporary files before finalizing
        staging.walkTopDown().filter { it.isFile && it.name.endsWith(".part") }.forEach { it.delete() }
        paths.textures.mkdirs()
        val dest = uniqueChild(paths.textures, safeName(packName))
        if (!staging.renameTo(dest)) {
            staging.copyRecursively(dest, overwrite = true)
            staging.deleteRecursively()
        }
        val pack = list().firstOrNull { it.dir.canonicalPath == dest.canonicalPath }
            ?: throw IllegalStateException(context.getString(R.string.err_open_file))
        Log.i("bt3", "texture import verified & ready: \"${pack.name}\", ${pack.textures} textures, ${formatBytes(pack.bytes)}")
        return pack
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
        // Persistent resume staging directory inside textures/ (NEVER deleted if user exits mid-way!)
        val staging = resumeStagingDir(name)
        Log.i("bt3", "texture import (stream fallback): \"$rawName\" into ${staging.path}")
        var unpacked = 0L
        var lastTick = 0L
        try {
            var found = 0
            val others = mutableListOf<String>()
            val firstNames = mutableListOf<String>()
            val files = try {
                unzip(
                    input,
                    staging,
                    onBytes = {
                        unpacked = it
                        val now = android.os.SystemClock.elapsedRealtime()
                        if (now - lastTick >= 200L) {
                            lastTick = now
                            onProgress(context.getString(R.string.progress_extracting, formatBytes(it)))
                        }
                    },
                    charset = charset,
                ) { rel ->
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
            finalizeVerifiedStaging(name, staging)
        } catch (e: Exception) {
            if (e !is kotlinx.coroutines.CancellationException) Log.w("bt3", "texture import failed: ${e.message}", e)
            if (e.isNoSpace()) throw IllegalArgumentException(context.getString(R.string.err_no_space_during, formatBytes(unpacked)), e)
            throw e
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

    /** Total disk bytes used by all installed texture packs, unfinished `.unpacking_*` folders, and import temp cache. */
    fun totalUsedBytes(): Long {
        var total = 0L
        paths.textures.listFiles().orEmpty().forEach { total += it.sizeDeep() }
        paths.texturesOff.listFiles().orEmpty().forEach { total += it.sizeDeep() }
        val importCache = File(context.cacheDir, "import")
        if (importCache.exists()) total += importCache.sizeDeep()
        return total
    }

    /** True if there are any installed packs, unfinished extractions, or leftover import cache files to clean up. */
    fun hasAnyData(): Boolean {
        if (paths.textures.listFiles()?.isNotEmpty() == true) return true
        if (paths.texturesOff.listFiles()?.isNotEmpty() == true) return true
        val importCache = File(context.cacheDir, "import")
        return importCache.exists() && (importCache.listFiles()?.isNotEmpty() == true)
    }

    /** Deletes ALL texture packs (enabled & disabled), unfinished `.unpacking_*` folders, and import cache for this game. */
    suspend fun deleteAll(): Long = withContext(Dispatchers.IO) {
        val before = totalUsedBytes()
        paths.textures.listFiles().orEmpty().forEach { it.deleteRecursively() }
        paths.texturesOff.listFiles().orEmpty().forEach { it.deleteRecursively() }
        File(context.cacheDir, "import").deleteRecursively()
        before
    }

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

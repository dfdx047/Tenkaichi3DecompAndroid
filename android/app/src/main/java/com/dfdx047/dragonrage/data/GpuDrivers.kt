// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.content.ContentResolver
import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import java.io.File
import java.io.RandomAccessFile
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.security.MessageDigest
import java.util.zip.ZipInputStream
import org.json.JSONObject

/** A Vulkan driver imported from a zip / .adpkg (AdrenoTools package: meta.json, .so, optional file_redirect/). */
data class GpuDriver(
    val id: String,
    val name: String,
    val version: String,
    val library: String,
    val dir: File,
    val author: String = "",
    val sourceZipName: String = "",
    val family: String = "",
    val displayTitle: String = name,
)

/** Per-game Mesa/Turnip advanced options stored in <gameRoot>/selected_driver_opts.txt (or bt2/user/driver_opts.txt). */
data class DriverOptions(
    /** 0 = Padrão do Driver, 1 = Forçar SYSMEM, 2 = Forçar GMEM, 3 = SYSMEM + noconform. */
    val tuDebugMode: Int = 0,
) {
    fun tuDebugEnv(): String? = when (tuDebugMode) {
        1 -> "sysmem"
        2 -> "gmem"
        3 -> "sysmem,noconform"
        else -> null
    }

    companion object {
        const val TU_DEFAULT = 0
        const val TU_SYSMEM = 1
        const val TU_GMEM = 2
        const val TU_SYSMEM_NOCONFORM = 3

        fun load(file: File): DriverOptions {
            if (!file.isFile) return DriverOptions()
            var tu = 0
            runCatching {
                file.readLines().forEach { line ->
                    val t = line.trim()
                    if (t.startsWith("tu_debug=")) {
                        tu = t.substringAfter('=').trim().toIntOrNull()?.coerceIn(0, 3) ?: 0
                    }
                }
            }
            return DriverOptions(tuDebugMode = tu)
        }

        fun save(file: File, opts: DriverOptions) {
            runCatching {
                file.parentFile?.mkdirs()
                file.writeText("tu_debug=${opts.tuDebugMode.coerceIn(0, 3)}\n")
            }
        }
    }
}

/**
 * Shared library of custom Vulkan GPU drivers (Turnip, Kimchi, Mr. Purple, Steven, ARMSX2, PanVK, MaliSX2, RADV, Qualcomm)
 * stored in app private storage (`files/drivers/<id>/`), with **independent selection & options per game**:
 *   - BT3 / BTBR / BT4: `<paths.root>/selected_driver.txt` + `selected_driver_opts.txt`
 *   - BT2:              `<paths.bt2Root>/user/driver` + `user/driver_opts.txt`
 *
 * Legacy `files/drivers/selected` is migrated cleanly once per game when `selected_driver.txt` does not exist yet.
 */
class GpuDrivers(context: Context, private val resolver: ContentResolver) {
    private val appContext = context.applicationContext
    private val root = File(appContext.filesDir, "drivers")
    private val legacySelectedFile = File(root, "selected")

    companion object {
        private const val NONE_MARKER = "NONE"
        private const val DR_META = "dr_meta.json"
        private const val ELF_CLASS_64 = 2
        private const val ELF_DATA_LSB = 1
        private const val EM_AARCH64 = 183
        private const val SHT_STRTAB = 3
        private const val SHT_DYNSYM = 11

        private val AUX_LIBS = setOf(
            "libc++_shared.so",
            "libstdc++.so",
            "libz.so",
            "notgsl.so",
            "vkbgsl.so",
            "libadreno_utils.so",
            "libgsl.so",
            "libllvm-qcom.so",
            "libllvm-glnext.so",
            "libegl_adreno.so",
            "libglesv2_adreno.so",
        )

        private val VARIANT_REGEX = Regex(
            """(?:^|[^a-z0-9])(r\d{1,2}|v\d{1,2}|t\d{1,2}|gmem|sysmem|autotuner|a6xx|a7xx|a8xx|gen8|legacy|patched|nozink|malisx2|panvk|radv|kimchi|k11mch1|purple|steven|armsx2|banner|crueter|qualcomm)(?=$|[^a-z0-9])""",
            RegexOption.IGNORE_CASE,
        )

        private fun selectionFile(paths: GamePaths): File =
            if (paths.game == Game.BT2) File(paths.bt2Root, "user/driver")
            else File(paths.root, "selected_driver.txt")

        private fun optionsFile(paths: GamePaths): File =
            if (paths.game == Game.BT2) File(paths.bt2Root, "user/driver_opts.txt")
            else File(paths.root, "selected_driver_opts.txt")

        /** Restores write permissions recursively before deleting/updating a W^X read-only driver directory. */
        private fun makeWritableRecursively(f: File) {
            if (!f.exists()) return
            runCatching { f.setWritable(true, true) }
            if (f.isDirectory) {
                f.listFiles()?.forEach { makeWritableRecursively(it) }
            }
        }

        /** Enforces SELinux W^X-safe read-only permissions (0444) on all extracted .so files (Android 14/15/16+). */
        private fun applySelinuxReadOnly(dir: File) {
            if (!dir.exists()) return
            if (dir.isDirectory) {
                dir.listFiles()?.forEach { child ->
                    if (child.isDirectory) applySelinuxReadOnly(child)
                    else if (child.name.endsWith(".so", ignoreCase = true)) {
                        runCatching {
                            child.setReadable(true, false)
                            child.setWritable(false, false)
                        }
                    }
                }
            }
        }

        private fun isAuxLibrary(name: String): Boolean {
            val low = name.lowercase()
            if (low in AUX_LIBS) return true
            if (low.startsWith("libhook") || low.contains("mapper") || low.startsWith("libllvm") || low.startsWith("libclang")) return true
            return false
        }

        private fun scoreIcdCandidate(name: String): Int {
            val low = name.lowercase()
            if (isAuxLibrary(low)) return -1000
            return when {
                low.startsWith("vulkan.") -> 100
                low.startsWith("libvulkan_") || low.startsWith("libvulkan.") -> 90
                low.contains("turnip") || low.contains("panvk") || low.contains("freedreno") || low.contains("radv") -> 80
                low.contains("vulkan") -> 70
                low.contains("adreno") || low.contains("mali") || low.contains("panfrost") || low.contains("radeon") -> 60
                else -> 10
            }
        }

        /**
         * Validates that [soFile] is a valid ELF64 Little-Endian AArch64 shared library exporting
         * `vk_icdGetInstanceProcAddr` or `vkGetInstanceProcAddr`. Throws IllegalArgumentException on mismatch.
         */
        fun validateVulkanElf(soFile: File) {
            if (!soFile.isFile || soFile.length() < 64) {
                throw IllegalArgumentException("Arquivo .so inválido ou truncado (${soFile.name}).")
            }
            RandomAccessFile(soFile, "r").use { raf ->
                val ehdr = ByteArray(64)
                raf.readFully(ehdr)
                if (ehdr[0] != 0x7F.toByte() || ehdr[1] != 'E'.code.toByte() || ehdr[2] != 'L'.code.toByte() || ehdr[3] != 'F'.code.toByte()) {
                    throw IllegalArgumentException("${soFile.name} não é um binário ELF válido.")
                }
                val eiClass = ehdr[4].toInt() and 0xFF
                val eiData = ehdr[5].toInt() and 0xFF
                if (eiClass != ELF_CLASS_64 || eiData != ELF_DATA_LSB) {
                    throw IllegalArgumentException("${soFile.name} não é ELF64 little-endian (class=$eiClass, data=$eiData). Drivers 32-bit não são suportados.")
                }
                val bb = ByteBuffer.wrap(ehdr).order(ByteOrder.LITTLE_ENDIAN)
                val eMachine = bb.getShort(18).toInt() and 0xFFFF
                if (eMachine != EM_AARCH64) {
                    val arch = when (eMachine) {
                        62 -> "x86_64 (PC Linux)"
                        40 -> "ARM 32-bit"
                        3 -> "x86 32-bit"
                        else -> "machine=$eMachine"
                    }
                    throw IllegalArgumentException("${soFile.name} foi compilado para $arch em vez de ARM64 (AArch64).")
                }

                // Verify Vulkan ICD entrypoint symbol in .dynsym + .dynstr
                val eShoff = bb.getLong(40)
                val eShentsize = bb.getShort(58).toInt() and 0xFFFF
                val eShnum = bb.getShort(60).toInt() and 0xFFFF
                var foundEntrypoint = false
                if (eShoff > 0 && eShentsize >= 64 && eShnum in 1..4096 && eShoff + eShnum.toLong() * eShentsize <= raf.length()) {
                    data class SecHdr(val type: Int, val offset: Long, val size: Long, val link: Int, val entsize: Long)
                    val secs = ArrayList<SecHdr>(eShnum)
                    val sbuf = ByteArray(eShentsize)
                    for (i in 0 until eShnum) {
                        raf.seek(eShoff + i.toLong() * eShentsize)
                        raf.readFully(sbuf)
                        val sb = ByteBuffer.wrap(sbuf).order(ByteOrder.LITTLE_ENDIAN)
                        secs += SecHdr(
                            type = sb.getInt(4),
                            offset = sb.getLong(24),
                            size = sb.getLong(32),
                            link = sb.getInt(40),
                            entsize = sb.getLong(56),
                        )
                    }
                    for (sec in secs) {
                        if (sec.type != SHT_DYNSYM || sec.link !in secs.indices) continue
                        val strSec = secs[sec.link]
                        if (strSec.type != SHT_STRTAB || strSec.size <= 0 || strSec.size > 16L * 1024 * 1024) continue
                        val strTab = ByteArray(strSec.size.toInt())
                        raf.seek(strSec.offset)
                        raf.readFully(strTab)
                        val entSize = if (sec.entsize >= 24) sec.entsize else 24L
                        val symCount = (sec.size / entSize).toInt().coerceAtMost(200_000)
                        val symBuf = ByteArray(entSize.toInt())
                        for (s in 0 until symCount) {
                            raf.seek(sec.offset + s.toLong() * entSize)
                            raf.readFully(symBuf)
                            val stName = ByteBuffer.wrap(symBuf).order(ByteOrder.LITTLE_ENDIAN).getInt(0)
                            val stShndx = ByteBuffer.wrap(symBuf).order(ByteOrder.LITTLE_ENDIAN).getShort(6).toInt() and 0xFFFF
                            if (stShndx == 0 || stName <= 0 || stName >= strTab.size) continue
                            var end = stName
                            while (end < strTab.size && strTab[end] != 0.toByte()) end++
                            val name = String(strTab, stName, end - stName, Charsets.US_ASCII)
                            if (name == "vk_icdGetInstanceProcAddr" || name == "vkGetInstanceProcAddr" || name == "HMI") {
                                foundEntrypoint = true
                                break
                            }
                        }
                        if (foundEntrypoint) break
                    }
                } else {
                    // Stripped section headers fallback: scan binary for exact null-terminated symbol string
                    foundEntrypoint = scanBinaryForSymbol(raf, "vk_icdGetInstanceProcAddr") ||
                        scanBinaryForSymbol(raf, "vkGetInstanceProcAddr") ||
                        scanBinaryForSymbol(raf, "HMI")
                }
                if (!foundEntrypoint) {
                    throw IllegalArgumentException("${soFile.name} não exporta HMI, vk_icdGetInstanceProcAddr nem vkGetInstanceProcAddr (não é um driver Vulkan Android válido).")
                }
            }
        }

        private fun scanBinaryForSymbol(raf: RandomAccessFile, sym: String): Boolean {
            val needle = ("\u0000$sym\u0000").toByteArray(Charsets.US_ASCII)
            val chunk = ByteArray(65536)
            val len = raf.length()
            var pos = 0L
            while (pos < len) {
                raf.seek(pos)
                val r = raf.read(chunk)
                if (r <= 0) break
                if (indexOfBytes(chunk, r, needle) >= 0) return true
                pos += (r - needle.size).coerceAtLeast(1)
            }
            return false
        }

        private fun indexOfBytes(hay: ByteArray, hayLen: Int, needle: ByteArray): Int {
            outer@ for (i in 0..(hayLen - needle.size)) {
                for (j in needle.indices) {
                    if (hay[i + j] != needle[j]) continue@outer
                }
                return i
            }
            return -1
        }

        private fun shortBinaryHash(sourceName: String, soFile: File): String {
            val md = MessageDigest.getInstance("SHA-1")
            md.update(sourceName.lowercase().toByteArray(Charsets.UTF_8))
            md.update(0)
            val len = soFile.length()
            RandomAccessFile(soFile, "r").use { raf ->
                val headSize = minOf(len, 65536L).toInt()
                if (headSize > 0) {
                    val buf = ByteArray(headSize)
                    raf.seek(0)
                    raf.readFully(buf)
                    md.update(buf)
                }
                if (len > 65536L) {
                    val tailSize = minOf(len - 65536L, 65536L).toInt()
                    val buf = ByteArray(tailSize)
                    raf.seek(len - tailSize)
                    raf.readFully(buf)
                    md.update(buf)
                }
            }
            return md.digest().take(3).joinToString("") { "%02x".format(it) }
        }
    }

    fun list(): List<GpuDriver> =
        root.listFiles()?.filter { it.isDirectory && !it.name.startsWith(".") }?.mapNotNull { read(it) }
            ?.sortedBy { it.displayTitle.lowercase() } ?: emptyList()

    /** Ensures one-time migration from legacy global `files/drivers/selected` into per-game `selected_driver.txt`. */
    private fun ensurePerGameMigrated(paths: GamePaths): File {
        val f = selectionFile(paths)
        if (paths.game == Game.BT2 || f.exists()) return f
        val legacyId = runCatching { legacySelectedFile.readText().trim() }.getOrNull()?.takeIf { it.isNotEmpty() }
        val validLegacy = legacyId?.takeIf { id -> list().any { it.id == id } }
        runCatching {
            f.parentFile?.mkdirs()
            f.writeText(validLegacy ?: NONE_MARKER)
        }
        return f
    }

    fun selectedId(paths: GamePaths): String? {
        if (paths.game == Game.BT2) return Bt2Drivers.selectedId(paths)
        val f = ensurePerGameMigrated(paths)
        val raw = runCatching { f.readText().trim() }.getOrNull() ?: return null
        if (raw.isEmpty() || raw.equals(NONE_MARKER, ignoreCase = true)) return null
        return raw.takeIf { id -> File(root, id).isDirectory }
    }

    fun selected(paths: GamePaths): GpuDriver? {
        val id = selectedId(paths) ?: return null
        return list().firstOrNull { it.id == id }
    }

    /** Legacy fallback delegating to BT3 paths. Prefer [selected(GamePaths)]. */
    fun selected(): GpuDriver? = selected(GamePaths(appContext, Game.BT3))

    fun select(paths: GamePaths, id: String?) {
        if (paths.game == Game.BT2) {
            Bt2Drivers.select(paths, id)
            return
        }
        val f = selectionFile(paths)
        f.parentFile?.mkdirs()
        f.writeText(id?.takeIf { it.isNotBlank() } ?: NONE_MARKER)
    }

    /** Legacy fallback delegating to BT3 paths. Prefer [select(GamePaths, String?)]. */
    fun select(id: String?) = select(GamePaths(appContext, Game.BT3), id)

    /** Applies the chosen driver (or system default when null) to all 4 engines (BT3, BTBR, BT4, BT2). */
    fun selectAllGames(id: String?) {
        for (g in Game.entries) {
            select(GamePaths(appContext, g), id)
        }
    }

    fun options(paths: GamePaths): DriverOptions = DriverOptions.load(optionsFile(paths))

    fun saveOptions(paths: GamePaths, opts: DriverOptions) = DriverOptions.save(optionsFile(paths), opts)

    /** Deletes a driver from the shared library and reverts ONLY the games that were pointing to it. */
    fun delete(d: GpuDriver) {
        for (g in Game.entries) {
            val p = GamePaths(appContext, g)
            if (selectedId(p) == d.id) {
                select(p, null)
            }
        }
        if (runCatching { legacySelectedFile.readText().trim() }.getOrNull() == d.id) {
            runCatching { legacySelectedFile.delete() }
        }
        makeWritableRecursively(d.dir)
        d.dir.deleteRecursively()
    }

    /** Resolves real display name from Android SAF ContentResolver (instead of opaque `document:100004521`). */
    private fun queryDisplayName(uri: Uri): String? {
        runCatching {
            resolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
                if (c.moveToFirst()) {
                    val idx = c.getColumnIndex(OpenableColumns.DISPLAY_NAME)
                    if (idx >= 0) return c.getString(idx)?.takeIf { it.isNotBlank() }
                }
            }
        }
        return uri.lastPathSegment?.substringAfterLast('/')?.substringAfterLast(':')
    }

    /** Unpacks & validates a driver zip from SAF Uri; throws descriptive exception if invalid ELF/package. */
    fun import(uri: Uri): GpuDriver? {
        val displayName = queryDisplayName(uri)?.removeSuffix(".zip")?.removeSuffix(".adpkg")
        return importFrom(displayName, sourceAuthor = null, sourceFamily = null) { resolver.openInputStream(uri) }
    }

    /** Unpacks & validates a downloaded zip/.adpkg file, preserving optional source author & family metadata. */
    fun importFile(file: File, sourceAuthor: String? = null, sourceFamily: String? = null): GpuDriver? =
        importFrom(file.nameWithoutExtension, sourceAuthor = sourceAuthor, sourceFamily = sourceFamily) { file.inputStream() }

    private fun importFrom(
        sourceName: String? = null,
        sourceAuthor: String? = null,
        sourceFamily: String? = null,
        open: () -> java.io.InputStream?,
    ): GpuDriver? {
        root.mkdirs()
        val tmp = File(root, ".import_${System.nanoTime()}").also { it.mkdirs() }
        try {
            val inputStream = open() ?: return null
            inputStream.use { input ->
                ZipInputStream(input.buffered()).use { zip ->
                    while (true) {
                        val e = zip.nextEntry ?: break
                        if (e.isDirectory) continue
                        val rawPath = e.name.replace('\\', '/').trimStart('/')
                        if (rawPath.isEmpty() || rawPath.contains("..")) continue
                        val idxRedirect = rawPath.indexOf("file_redirect/")
                        if (idxRedirect >= 0) {
                            val rel = rawPath.substring(idxRedirect)
                            val out = File(tmp, rel)
                            out.parentFile?.mkdirs()
                            out.outputStream().use { zip.copyTo(it) }
                            continue
                        }
                        val name = rawPath.substringAfterLast('/')
                        if (name.isEmpty() || name.startsWith(".")) continue
                        if (!name.endsWith(".so", ignoreCase = true) && name != "meta.json") continue
                        File(tmp, name).outputStream().use { zip.copyTo(it) }
                    }
                }
            }

            val probe = read(tmp) ?: throw IllegalArgumentException("Nenhum driver Vulkan (.so) encontrado dentro do pacote.")
            val mainSo = File(tmp, probe.library)
            validateVulkanElf(mainSo)

            val metaJson = File(tmp, "meta.json").takeIf { it.exists() }
                ?.let { runCatching { JSONObject(it.readText()) }.getOrNull() }
            val metaName = metaJson?.optString("name")?.trim().orEmpty().ifEmpty { probe.name }
            val metaAuthor = metaJson?.optString("author")?.trim().orEmpty()
                .ifEmpty { metaJson?.optString("vendor")?.trim().orEmpty() }
                .ifEmpty { sourceAuthor.orEmpty() }
            val metaVer = metaJson?.optString("driverVersion")?.trim().orEmpty()
            val metaDesc = metaJson?.optString("description")?.trim().orEmpty()
            val cleanZip = sourceName.orEmpty().trim()

            // Collect variant & author tokens from source zip name + meta description
            val tokens = LinkedHashSet<String>()
            VARIANT_REGEX.findAll("$cleanZip $metaAuthor $metaDesc").forEach { m ->
                tokens += m.groupValues[1].lowercase()
            }
            val basePart = safeName(listOf(metaAuthor, metaName, metaVer).filter { it.isNotBlank() }.joinToString("-"))
                .lowercase().replace(' ', '_').take(48)
            val extraTags = tokens.filter { !basePart.contains(it) }.take(3)
            val hash6 = shortBinaryHash(cleanZip.ifEmpty { "$metaAuthor:$metaName:$metaVer:${probe.library}" }, mainSo)
            val id = buildString {
                append(basePart.ifBlank { "driver" })
                if (extraTags.isNotEmpty()) {
                    append('_')
                    append(extraTags.joinToString("_"))
                }
                append('_')
                append(hash6)
            }

            // Build human-readable differentiable display title
            val shortTag = tokens.firstOrNull { it.matches(Regex("""[rtv]\d{1,2}|gmem|sysmem|autotuner|a6xx|a7xx|a8xx|gen8|legacy|patched""")) }?.uppercase()
            val displayAuthor = sourceAuthor?.takeIf { it.isNotBlank() } ?: metaAuthor
            val displayTitle = buildString {
                append(metaName)
                if (displayAuthor.isNotBlank() && !metaName.contains(displayAuthor, ignoreCase = true)) {
                    append(" · ")
                    append(displayAuthor)
                }
                if (shortTag != null && !metaName.contains(shortTag, ignoreCase = true)) {
                    append(" (")
                    append(shortTag)
                    append(')')
                }
            }

            val drMeta = JSONObject().apply {
                put("displayTitle", displayTitle)
                put("author", displayAuthor)
                put("sourceZipName", cleanZip)
                put("family", sourceFamily.orEmpty())
                put("libraryName", probe.library)
            }
            File(tmp, DR_META).writeText(drMeta.toString(2))

            val dest = File(root, id)
            if (dest.exists()) {
                makeWritableRecursively(dest)
                dest.deleteRecursively()
            }
            if (!tmp.renameTo(dest)) {
                tmp.copyRecursively(dest, overwrite = true)
                makeWritableRecursively(tmp)
                tmp.deleteRecursively()
            }
            applySelinuxReadOnly(dest)
            return read(dest)
        } catch (t: Throwable) {
            makeWritableRecursively(tmp)
            tmp.deleteRecursively()
            throw t
        }
    }

    private fun read(dir: File): GpuDriver? {
        val meta = File(dir, "meta.json").takeIf { it.exists() }?.let { runCatching { JSONObject(it.readText()) }.getOrNull() }
        val drMeta = File(dir, DR_META).takeIf { it.exists() }?.let { runCatching { JSONObject(it.readText()) }.getOrNull() }

        val lib = drMeta?.optString("libraryName")?.takeIf { it.isNotEmpty() && File(dir, it).exists() }
            ?: meta?.optString("libraryName")?.takeIf { it.isNotEmpty() && File(dir, it).exists() }
            ?: dir.listFiles()
                ?.filter { it.isFile && it.name.endsWith(".so", ignoreCase = true) }
                ?.filter { !isAuxLibrary(it.name) }
                ?.sortedWith(compareByDescending<File> { scoreIcdCandidate(it.name) }.thenBy { it.name.lowercase() })
                ?.firstOrNull()?.name
            ?: return null

        val name = meta?.optString("name")?.takeIf { it.isNotEmpty() } ?: lib.removeSuffix(".so")
        val version = meta?.optString("driverVersion").orEmpty()
        val author = drMeta?.optString("author")?.takeIf { it.isNotEmpty() }
            ?: meta?.optString("author")?.takeIf { it.isNotEmpty() }
            ?: meta?.optString("vendor").orEmpty()
        val sourceZip = drMeta?.optString("sourceZipName").orEmpty()
        val family = drMeta?.optString("family").orEmpty()
        val displayTitle = drMeta?.optString("displayTitle")?.takeIf { it.isNotEmpty() }
            ?: if (author.isNotEmpty() && !name.contains(author, ignoreCase = true)) "$name · $author" else name

        return GpuDriver(
            id = dir.name,
            name = name,
            version = version,
            library = lib,
            dir = dir,
            author = author,
            sourceZipName = sourceZip,
            family = family,
            displayTitle = displayTitle,
        )
    }
}

/** Result of inspecting the game's last run log to verify whether the selected custom Vulkan driver actually loaded or fell back. */
data class DriverRunStatus(
    val ok: Boolean,
    val fallback: Boolean,
    val activeVulkanDriver: String,
    val detail: String,
    val openGlUsed: Boolean = false,
)

object DriverLogCheck {
    private val CUSTOM_HINT = Regex("""turnip|mesa|freedreno|purple|panvk|radv|malisx2|kimchi|steven|banner|armsx2""", RegexOption.IGNORE_CASE)

    fun inspect(logFile: File, selected: GpuDriver?): DriverRunStatus? {
        if (selected == null || !logFile.isFile) return null
        val lines = runCatching { logFile.useLines { it.take(180).toList() } }.getOrNull().orEmpty()
        if (lines.isEmpty()) return null

        // Check if the game ran on OpenGL ES (where Vulkan custom drivers cannot act)
        val rendererChosenLine = lines.firstOrNull { it.startsWith("bt3: renderer chosen:") }
        val ranOpenGl = (rendererChosenLine != null && rendererChosenLine.contains("OpenGL", ignoreCase = true)) ||
            (lines.any { it.contains("OpenGL ES", ignoreCase = true) && it.contains("bt3: GPU", ignoreCase = true) } &&
                lines.none { it.contains("bt3: GPU renderer: vulkan", ignoreCase = true) })

        val loadFailed = lines.firstOrNull {
            it.contains("could not be loaded: the system's driver is used", ignoreCase = true) ||
                it.contains("has no vkGetInstanceProcAddr: the system's driver is used", ignoreCase = true)
        }
        val customLoadedLine = lines.firstOrNull {
            it.startsWith("custom GPU driver:", ignoreCase = true)
        }
        val expectedPath = "${selected.id}/${selected.library}"
        val matchesSelected = (customLoadedLine != null && (customLoadedLine.contains(expectedPath, ignoreCase = true) || customLoadedLine.contains("/${selected.id}/", ignoreCase = true))) ||
            (loadFailed != null && (loadFailed.contains(expectedPath, ignoreCase = true) || loadFailed.contains("/${selected.id}/", ignoreCase = true)))

        if (ranOpenGl) {
            return DriverRunStatus(
                ok = false,
                fallback = false,
                activeVulkanDriver = "OpenGL ES 3.2",
                detail = "Na última execução este jogo rodou em OpenGL ES. Drivers personalizados (Turnip/PanVK/RADV) atuam somente com o renderizador em Vulkan.",
                openGlUsed = true,
            )
        }

        if (!matchesSelected) return null

        // Prefer explicit VkPhysicalDeviceDriverProperties line from loader.c / gs_gpu.c / BT2 GPU GS
        val vkPropsLine = lines.firstOrNull { it.startsWith("vk driver props:") }
        val gpuLine = lines.firstOrNull { it.startsWith("bt3: GPU:") }
        val bt2GpuLine = lines.firstOrNull { it.startsWith("GPU GS:") }
        val actualDriver = when {
            vkPropsLine != null -> {
                val nm = Regex("""name='([^']*)'""").find(vkPropsLine)?.groupValues?.get(1).orEmpty()
                val info = Regex("""info='([^']*)'""").find(vkPropsLine)?.groupValues?.get(1).orEmpty()
                listOf(nm, info).filter { it.isNotBlank() }.joinToString(" · ")
            }
            gpuLine != null -> gpuLine.substringAfter("driver ", "").trim().substringBefore("\n")
            bt2GpuLine != null -> bt2GpuLine.substringAfter("GPU GS:", "").trim()
            else -> ""
        }

        if (loadFailed != null) {
            return DriverRunStatus(
                ok = false,
                fallback = true,
                activeVulkanDriver = actualDriver.ifEmpty { "Driver padrão do sistema" },
                detail = "O driver selecionado (${selected.displayTitle}) não pôde ser carregado na última execução e o jogo usou o driver padrão do sistema.",
            )
        }

        val expectedOpenSource = CUSTOM_HINT.containsMatchIn(selected.name) ||
            CUSTOM_HINT.containsMatchIn(selected.displayTitle) ||
            CUSTOM_HINT.containsMatchIn(selected.id) ||
            CUSTOM_HINT.containsMatchIn(selected.library)
        val fellBackToStock = expectedOpenSource && actualDriver.isNotEmpty() && (
            (actualDriver.contains("Qualcomm", ignoreCase = true) && !actualDriver.contains("turnip", ignoreCase = true) && !actualDriver.contains("mesa", ignoreCase = true)) ||
                (actualDriver.contains("ARM", ignoreCase = true) && actualDriver.contains("Mali", ignoreCase = true) && !actualDriver.contains("PanVK", ignoreCase = true) && !actualDriver.contains("Mesa", ignoreCase = true))
            )

        if (fellBackToStock) {
            return DriverRunStatus(
                ok = false,
                fallback = true,
                activeVulkanDriver = actualDriver,
                detail = "Fallback detectado na última execução! O driver \"${selected.displayTitle}\" não conseguiu assumir a GPU e o jogo caiu para o driver padrão do sistema ($actualDriver). Experimente outra versão ou volte para o Padrão do sistema.",
            )
        }

        if (actualDriver.isNotEmpty()) {
            return DriverRunStatus(
                ok = true,
                fallback = false,
                activeVulkanDriver = actualDriver,
                detail = "Confirmado na última execução: $actualDriver",
            )
        }
        return null
    }
}

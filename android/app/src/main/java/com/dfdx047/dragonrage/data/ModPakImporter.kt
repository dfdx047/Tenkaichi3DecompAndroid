// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import org.apache.commons.compress.archivers.sevenz.SevenZFile
import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream
import java.io.RandomAccessFile
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.channels.FileChannel
import java.util.Locale
import java.util.zip.ZipInputStream

/**
 * Native 1-Click Modded Character Importer for DragonRage Studio (BT3, BT4, BTBR).
 * Replaces RAR + BT3_Modder.apk + Shizuku + Wi-Fi Debugging + external File Manager + manual enabled.txt/roster.txt edits!
 *
 * Streams .ISO / .CHD (via IsoImage / libchdr) and .AFS archives on demand WITHOUT extracting 4 GB discs,
 * detects character .pak models automatically ("Not all PAK are heroes" filter), extracts single .pak files
 * to temporary cache for live 3D Cyclorama preview, and installs directly as isolated Studio Addons.
 */
object ModPakImporter {

    enum class SourceKind { ISO_CHD, AFS, PAK, ARCHIVE_ZIP_7Z_RAR }

    data class PakCandidate(
        val id: String,
        val afsName: String,
        val afsOffsetInIso: Long,
        val entryIndex: Int,
        val rawName: String,
        val friendlyName: String,
        val sizeBytes: Long,
        val offsetInSource: Long,
        val likelyHero: Boolean,
        val suggestedBaseId: String,
        val sourceKind: SourceKind,
        val archiveEntryName: String = "",
        val localFilePath: String = "",
    )

    data class ScanSession(
        val displayName: String,
        val sourceKind: SourceKind,
        val sourceUri: Uri?,
        val localSourceFile: File?,
        val afsNames: List<String>,
        val candidates: List<PakCandidate>,
    )

    private val HERO_NAME_REGEX = Regex(
        """(?i)(^|[_/\-\s])(goku|vegeta|gohan|broly|trunks|piccolo|frieza|freezer|cell|buu|boo|gogeta|vegito|vegetto|bardock|cooler|janemba|tapion|zamasu|jiren|granola|granolah|moro|black|beerus|bills|whis|hit|kefla|caulifla|kale|goten|gotenks|krillin|kuririn|yamcha|tien|tenshinhan|chaozu|raditz|nappa|ginyu|recoome|burter|jeice|guldo|zarbon|dodoria|android|c17|c18|c16|c19|c20|gero|dabura|babidi|spopovich|videl|hercule|satan|pan|uub|ub|baby|super17|shenron|omega|syn|bojack|boujack|turles|slug|garlic|hirudegarn|chichi|roshi|muten|tao|arale|nam|king|cui|nail|saibaman|frieza|cabba|toppo|dyspo|beast|orange|gamma|ui|mui|ssj|ssg|ssb|ss4|ultra|ego)""",
    )

    private val NON_HERO_REGEX = Regex(
        """(?i)(_anm|_eff|_2p|_bgm|_se|_vo|_voice|_menu|_hud|_ui|_font|_stage|_map|_bg|_cam|_title|_load|_movie|_demo|_text|cursor|select|credit|opening|ending)\.pak$""",
    )

    private val CHAR_1P_PATTERN = Regex("""(?i)_([0-9])_1p(_dmg|d)?\.pak$""")
    private val CHAR_DMG_PATTERN = Regex("""(?i)_(dmg|damaged|d)_[0-9]?\.pak$|_1p\.pak$""")

    // Standard BT3 PZS3US1.AFS character model file IDs: MODEL_FILE = 0x590 (1424, 1-based), 10 files per fighter (0..3 clean, 4..7 damaged, 8 anim, 9 eff)
    private const val BT3_MODEL_FILE_1BASED = 0x590
    private const val BT3_FIGHTER_COUNT = 161

    // Exact 161 BT3 fighter names aligned 1:1 with port/src/plat_mods_names.inc (indices 0..160)
    private val BT3_COMMON_NAMES: List<String> = listOf(
        "Goku (Early)", "Goku (Med)", "Goku (Med) Super Saiyan",
        "Goku (End)", "Goku (End) Super Saiyan", "Goku (End) Super Saiyan 2", "Goku (End) Super Saiyan 3",
        "Goku (GT)", "Goku (GT) Super Saiyan", "Goku (GT) Super Saiyan 3", "Goku (GT) Super Saiyan 4",
        "Kid Goku", "Great Ape", "Kid Gohan", "Teen Gohan", "Teen Gohan Super Saiyan", "Teen Gohan Super Saiyan 2",
        "Gohan", "Gohan Super Saiyan", "Gohan Super Saiyan 2", "Great Saiyaman", "Ultimate Gohan",
        "Piccolo (Early)", "Piccolo (End)", "Nail", "Krillin", "Yamcha", "Tien", "Chiaotzu",
        "Vegeta (Scouter)", "Vegeta (Scouter) Great Ape", "Vegeta", "Vegeta Super Saiyan", "Super Vegeta",
        "Vegeta (2nd Form)", "Vegeta (2nd Form) Super Saiyan", "Vegeta (2nd Form) Super Saiyan 2",
        "Majin Vegeta", "Vegeta (2nd Form) Super Saiyan 4",
        "Trunks (Sword)", "Trunks (Sword) Super Saiyan", "Trunks", "Trunks Super Saiyan", "Super Trunks",
        "Kid Trunks", "Kid Trunks Super Saiyan", "Goten", "Goten Super Saiyan",
        "Gotenks", "Gotenks Super Saiyan", "Gotenks Super Saiyan 3",
        "Vegito", "Super Vegito", "Super Gogeta", "Gogeta Super Saiyan 4",
        "Mr Satan", "Videl", "Great Saiyaman 2", "Supreme Kai", "Kibito Kai",
        "Yajirobe", "Paikuhan", "Tapion", "Pan", "Uub", "Majuub",
        "Master Roshi", "Master Roshi Full Power", "Grandpa Gohan", "Namu", "Hatchan",
        "King Vegeta", "King Vegeta Great Ape", "Bardock", "Bardock Great Ape",
        "Celipa", "Celipa Great Ape", "Raditz", "Raditz Great Ape", "Saibamen",
        "Nappa", "Nappa Great Ape", "Zarbon", "Zarbon Transformed", "Dodoria", "Cui",
        "Ginyu", "Recoome", "Burter", "Jeice", "Guldo",
        "Frieza 1st Form", "Frieza 2nd Form", "Frieza 3rd Form", "Frieza Final Form", "Frieza 100% Power",
        "Mecha Frieza", "King Cold", "Appule", "Frieza Soldier",
        "Android 16", "Android 17", "Android 18", "Android 19", "Android 2",
        "Cell 1st Form", "Cell 2nd Form", "Perfect Cell", "Super Perfect Cell", "Cell Jr",
        "Babidi", "Dabura", "Majin Buu", "Evil Buu", "Super Buu",
        "Super Buu Gotenks Absorbed", "Super Buu Gohan Absorbed", "Kid Buu",
        "Garlic Jr", "Super Garlic Jr", "Wheelo", "Turles", "Turles Great Ape",
        "Slug", "Slug Giant", "Sauza", "Cooler", "Cooler Final Form", "Metal Cooler",
        "Android 13", "Android 13 Fusion", "Broly", "Broly Super Saiyan", "Broly Legendary Super Saiyan",
        "Zangya", "Bojack", "Bojack 100% Power", "Janemba", "Super Janemba", "Hildegarn",
        "Baby Vegeta", "Super Baby 1", "Super Baby 2", "Super Baby Great Ape",
        "Super 17", "Nuova Shenron", "Shin Shenron", "Omega Shenron",
        "Taopaipai", "Cyborg Tao", "General Blue", "Akuman", "Pilaf Machine", "Pilaf Machine Fusion",
        "Tambourine", "Demon King Piccolo", "Arale", "Chichi", "Spopovich",
        "Future Gohan", "Future Gohan Super Saiyan",
    )

    fun previewCacheDir(context: Context): File =
        File(context.cacheDir, "studio_pak_preview").also { it.mkdirs() }

    /** Clears all temporary .pak preview/staging files so zero junk remains on disk. */
    fun clearStagingCache(context: Context, gamePaths: GamePaths? = null) {
        runCatching {
            previewCacheDir(context).listFiles()?.forEach { it.deleteRecursively() }
        }
        // Also ensure zero temporary loose .pak staging files ever linger in mods/ root
        if (gamePaths != null) {
            runCatching {
                gamePaths.mods.listFiles { f ->
                    f.isFile && f.name.startsWith("studio_tmp_") && f.name.endsWith(".pak", ignoreCase = true)
                }?.forEach { it.delete() }
            }
        }
    }

    /** Scans a user-picked URI (.iso, .chd, .afs, .pak, .zip, .7z, .rar, .drmod) without extracting full ISOs. */
    fun scanUri(context: Context, uri: Uri): ScanSession {
        val name = queryDisplayName(context, uri)
        val ext = name.substringAfterLast('.', "").lowercase(Locale.ROOT)
        return when (ext) {
            "iso", "chd" -> scanIsoOrChdUri(context, uri, name)
            "afs" -> scanAfsUri(context, uri, name)
            "pak" -> scanLoosePakUri(context, uri, name)
            "zip", "drmod" -> scanZipUri(context, uri, name)
            "7z" -> scanSevenZUri(context, uri, name)
            "rar" -> scanRarFallbackUri(context, uri, name)
            else -> {
                // Magic-byte sniffing fallback
                val magic = ByteArray(8)
                context.contentResolver.openInputStream(uri)?.use { it.read(magic) }
                val sig4 = String(magic, 0, 4, Charsets.US_ASCII)
                val sig8 = String(magic, 0, 8, Charsets.US_ASCII)
                when {
                    sig8 == "MComprHD" -> scanIsoOrChdUri(context, uri, name)
                    sig4 == "AFS\u0000" -> scanAfsUri(context, uri, name)
                    sig4.startsWith("PK") -> scanZipUri(context, uri, name)
                    sig4 == "7z\u00BC\u00AF" -> scanSevenZUri(context, uri, name)
                    else -> {
                        // Try ISO9660 or loose PAK
                        runCatching { scanIsoOrChdUri(context, uri, name) }
                            .getOrElse { scanLoosePakUri(context, uri, name) }
                    }
                }
            }
        }
    }

    /** Scans an already-installed disc folder/AFS or local ISO/CHD/AFS file directly (fast 1-tap option). */
    fun scanInstalledDisc(context: Context, paths: GamePaths, game: Game): ScanSession {
        val discData = File(paths.gameData, "disc/DATA")
        val afsFiles = mutableListOf<File>()
        if (discData.isDirectory) {
            discData.listFiles { f -> f.isFile && f.name.endsWith(".AFS", ignoreCase = true) }
                ?.sortedBy { it.name }
                ?.let { afsFiles.addAll(it) }
        }
        // Fallback: check loose .iso/.chd in gameData
        val isoFile = paths.gameData.listFiles { f ->
            f.isFile && (f.name.endsWith(".iso", true) || f.name.endsWith(".chd", true))
        }?.firstOrNull()
        if (isoFile != null && afsFiles.isEmpty()) {
            return scanLocalIsoOrChd(isoFile)
        }
        // Check BT3/BT4 extracted pzs3us1/ or pzs4us1/ loose bins if no AFS files exist
        if (afsFiles.isEmpty()) {
            val looseDir = listOf("pzs3us1", "pzs4us1", "pak3br3").map { File(paths.gameData, it) }.firstOrNull { it.isDirectory }
            if (looseDir != null) {
                return scanLooseExtractedDir(looseDir, "${game.id.uppercase()} (${looseDir.name})")
            }
        }
        val candidates = mutableListOf<PakCandidate>()
        val afsNames = mutableListOf<String>()
        for (afs in afsFiles) {
            afsNames += afs.name
            RandomAccessFile(afs, "r").use { raf ->
                val ch = raf.channel
                parseAfsStream(
                    afsName = afs.name,
                    afsBaseOffset = 0L,
                    afsLength = ch.size(),
                    sourceKind = SourceKind.AFS,
                    localFilePath = afs.absolutePath,
                    readBytes = { off, len ->
                        val b = ByteArray(len)
                        var pos = 0
                        while (pos < len) {
                            val n = ch.read(ByteBuffer.wrap(b, pos, len - pos), off + pos)
                            if (n <= 0) break
                            pos += n
                        }
                        b
                    },
                    out = candidates,
                )
            }
        }
        return ScanSession(
            displayName = "${game.id.uppercase()} Disc AFS",
            sourceKind = SourceKind.AFS,
            sourceUri = null,
            localSourceFile = discData,
            afsNames = afsNames,
            candidates = candidates,
        )
    }

    private fun scanLooseExtractedDir(dir: File, label: String): ScanSession {
        val candidates = mutableListOf<PakCandidate>()
        val bins = dir.listFiles { f -> f.isFile && (f.name.endsWith(".bin", true) || f.name.endsWith(".pak", true)) }
            .orEmpty()
            .sortedBy { it.name }
        for (f in bins) {
            val num = f.nameWithoutExtension.toIntOrNull()
            val (hero, friendly, baseId) = if (num != null) classifyByBt3Index(num, f.name) else classifyByFilename(f.name, f.length())
            candidates += PakCandidate(
                id = "${dir.name}_${f.name}",
                afsName = dir.name,
                afsOffsetInIso = 0L,
                entryIndex = num ?: candidates.size,
                rawName = f.name,
                friendlyName = friendly,
                sizeBytes = f.length(),
                offsetInSource = 0L,
                likelyHero = hero,
                suggestedBaseId = baseId,
                sourceKind = SourceKind.PAK,
                localFilePath = f.absolutePath,
            )
        }
        return ScanSession(label, SourceKind.PAK, null, dir, listOf(dir.name), candidates)
    }

    private fun scanLocalIsoOrChd(file: File): ScanSession {
        val pfd = android.os.ParcelFileDescriptor.open(file, android.os.ParcelFileDescriptor.MODE_READ_ONLY)
        pfd.use {
            IsoImage.open(it).use { iso ->
                return scanIsoImage(iso, file.name, null, file)
            }
        }
    }

    private fun scanIsoOrChdUri(context: Context, uri: Uri, displayName: String): ScanSession {
        val pfd = context.contentResolver.openFileDescriptor(uri, "r")
            ?: throw IllegalStateException("Cannot open file descriptor for $displayName")
        pfd.use {
            IsoImage.open(it).use { iso ->
                return scanIsoImage(iso, displayName, uri, null)
            }
        }
    }

    private fun scanIsoImage(iso: IsoImage, displayName: String, uri: Uri?, localFile: File?): ScanSession {
        val afsEntries = iso.files.filter { it.path.uppercase(Locale.ROOT).endsWith(".AFS") }.sortedBy { it.path }
        val candidates = mutableListOf<PakCandidate>()
        val afsNames = mutableListOf<String>()
        for (afs in afsEntries) {
            val shortAfs = afs.path.substringAfterLast('/')
            afsNames += shortAfs
            parseAfsStream(
                afsName = shortAfs,
                afsBaseOffset = afs.offset,
                afsLength = afs.size,
                sourceKind = SourceKind.ISO_CHD,
                localFilePath = localFile?.absolutePath ?: "",
                readBytes = { off, len -> iso.read(afs.offset + off, len) },
                out = candidates,
            )
        }
        return ScanSession(
            displayName = displayName,
            sourceKind = SourceKind.ISO_CHD,
            sourceUri = uri,
            localSourceFile = localFile,
            afsNames = afsNames,
            candidates = candidates,
        )
    }

    private fun scanAfsUri(context: Context, uri: Uri, displayName: String): ScanSession {
        val pfd = context.contentResolver.openFileDescriptor(uri, "r")
            ?: throw IllegalStateException("Cannot open AFS descriptor for $displayName")
        val candidates = mutableListOf<PakCandidate>()
        pfd.use {
            FileInputStream(it.fileDescriptor).channel.use { ch ->
                parseAfsStream(
                    afsName = displayName,
                    afsBaseOffset = 0L,
                    afsLength = ch.size(),
                    sourceKind = SourceKind.AFS,
                    localFilePath = "",
                    readBytes = { off, len ->
                        val b = ByteArray(len)
                        var pos = 0
                        while (pos < len) {
                            val n = ch.read(ByteBuffer.wrap(b, pos, len - pos), off + pos)
                            if (n <= 0) break
                            pos += n
                        }
                        b
                    },
                    out = candidates,
                )
            }
        }
        return ScanSession(displayName, SourceKind.AFS, uri, null, listOf(displayName), candidates)
    }

    private fun scanLoosePakUri(context: Context, uri: Uri, displayName: String): ScanSession {
        val staged = File(previewCacheDir(context), "loose_${System.currentTimeMillis()}_${safeFileName(displayName)}")
        context.contentResolver.openInputStream(uri)?.use { inp ->
            FileOutputStream(staged).use { out -> inp.copyTo(out) }
        } ?: throw IllegalStateException("Cannot read $displayName")
        val valid = isValidCharacterPakFile(staged)
        val (_, friendly, baseId) = classifyByFilename(displayName, staged.length())
        val cand = PakCandidate(
            id = "loose_${staged.name}",
            afsName = "PAK",
            afsOffsetInIso = 0L,
            entryIndex = 0,
            rawName = displayName,
            friendlyName = friendly,
            sizeBytes = staged.length(),
            offsetInSource = 0L,
            likelyHero = valid,
            suggestedBaseId = baseId,
            sourceKind = SourceKind.PAK,
            localFilePath = staged.absolutePath,
        )
        return ScanSession(displayName, SourceKind.PAK, uri, staged, listOf("PAK"), listOf(cand))
    }

    private fun scanZipUri(context: Context, uri: Uri, displayName: String): ScanSession {
        val candidates = mutableListOf<PakCandidate>()
        context.contentResolver.openInputStream(uri)?.use { raw ->
            ZipInputStream(raw).use { zis ->
                var idx = 0
                while (true) {
                    val e = zis.nextEntry ?: break
                    if (!e.isDirectory && e.name.endsWith(".pak", ignoreCase = true)) {
                        val short = e.name.substringAfterLast('/')
                        val sz = if (e.size > 0) e.size else 512_000L
                        val (hero, friendly, baseId) = classifyByFilename(short, sz)
                        candidates += PakCandidate(
                            id = "zip_${idx}_$short",
                            afsName = displayName,
                            afsOffsetInIso = 0L,
                            entryIndex = idx,
                            rawName = short,
                            friendlyName = friendly,
                            sizeBytes = sz,
                            offsetInSource = 0L,
                            likelyHero = hero,
                            suggestedBaseId = baseId,
                            sourceKind = SourceKind.ARCHIVE_ZIP_7Z_RAR,
                            archiveEntryName = e.name,
                        )
                        idx++
                    }
                    zis.closeEntry()
                }
            }
        }
        return ScanSession(displayName, SourceKind.ARCHIVE_ZIP_7Z_RAR, uri, null, listOf(displayName), candidates)
    }

    private fun scanSevenZUri(context: Context, uri: Uri, displayName: String): ScanSession {
        val tmp = File(previewCacheDir(context), "arch_${System.currentTimeMillis()}.7z")
        context.contentResolver.openInputStream(uri)?.use { inp -> FileOutputStream(tmp).use { inp.copyTo(it) } }
        val candidates = mutableListOf<PakCandidate>()
        SevenZFile.builder().setFile(tmp).get().use { sz ->
            var idx = 0
            while (true) {
                val e = sz.nextEntry ?: break
                if (!e.isDirectory && e.name.endsWith(".pak", ignoreCase = true)) {
                    val short = e.name.substringAfterLast('/')
                    val (hero, friendly, baseId) = classifyByFilename(short, e.size)
                    candidates += PakCandidate(
                        id = "7z_${idx}_$short",
                        afsName = displayName,
                        afsOffsetInIso = 0L,
                        entryIndex = idx,
                        rawName = short,
                        friendlyName = friendly,
                        sizeBytes = e.size,
                        offsetInSource = 0L,
                        likelyHero = hero,
                        suggestedBaseId = baseId,
                        sourceKind = SourceKind.ARCHIVE_ZIP_7Z_RAR,
                        archiveEntryName = e.name,
                        localFilePath = tmp.absolutePath,
                    )
                    idx++
                }
            }
        }
        return ScanSession(displayName, SourceKind.ARCHIVE_ZIP_7Z_RAR, uri, tmp, listOf(displayName), candidates)
    }

    private fun scanRarFallbackUri(context: Context, uri: Uri, displayName: String): ScanSession {
        // Basic uncompressed/stored RAR4/RAR5 scanner + friendly hint if solid/compressed RAR5
        val tmp = File(previewCacheDir(context), "arch_${System.currentTimeMillis()}.rar")
        context.contentResolver.openInputStream(uri)?.use { inp -> FileOutputStream(tmp).use { inp.copyTo(it) } }
        val bytes = runCatching { tmp.readBytes() }.getOrDefault(ByteArray(0))
        // Scan for embedded ".pak" ASCII names inside RAR headers
        val text = String(bytes, Charsets.ISO_8859_1)
        val regex = Regex("""[A-Za-z0-9_\-\./\\]{2,64}\.pak""", RegexOption.IGNORE_CASE)
        val candidates = mutableListOf<PakCandidate>()
        var idx = 0
        for (m in regex.findAll(text)) {
            val short = m.value.substringAfterLast('/').substringAfterLast('\\')
            if (candidates.any { it.rawName.equals(short, true) }) continue
            val (hero, friendly, baseId) = classifyByFilename(short, 512_000L)
            candidates += PakCandidate(
                id = "rar_${idx}_$short",
                afsName = displayName,
                afsOffsetInIso = 0L,
                entryIndex = idx++,
                rawName = short,
                friendlyName = friendly,
                sizeBytes = 0L,
                offsetInSource = 0L,
                likelyHero = hero,
                suggestedBaseId = baseId,
                sourceKind = SourceKind.ARCHIVE_ZIP_7Z_RAR,
                archiveEntryName = m.value,
                localFilePath = tmp.absolutePath,
            )
        }
        return ScanSession(displayName, SourceKind.ARCHIVE_ZIP_7Z_RAR, uri, tmp, listOf(displayName), candidates)
    }

    /**
     * Parses a standard PS2 AFS archive ("AFS\0" header + TOC + optional 48-byte filename directory).
     * Runs in milliseconds even over a 4 GB ISO/CHD because it only reads the TOC (~40 KB)!
     */
    private fun parseAfsStream(
        afsName: String,
        afsBaseOffset: Long,
        afsLength: Long,
        sourceKind: SourceKind,
        localFilePath: String,
        readBytes: (offset: Long, length: Int) -> ByteArray,
        out: MutableList<PakCandidate>,
    ) {
        if (afsLength < 16) return
        val head = readBytes(0L, 16)
        if (head[0].toInt() != 'A'.code || head[1].toInt() != 'F'.code || head[2].toInt() != 'S'.code) {
            return // Non-standard/encrypted AFS (e.g. raw BTBR header without AFS0) skipped cleanly here
        }
        val hbb = ByteBuffer.wrap(head).order(ByteOrder.LITTLE_ENDIAN)
        val count = hbb.getInt(4)
        if (count <= 0 || count > 100_000) return

        // Read TOC entries + optional trailing filename table pointer (8 bytes after last entry)
        val tocBytesLen = (count + 1) * 8
        if (8L + tocBytesLen > afsLength) return
        val toc = readBytes(8L, tocBytesLen)
        val tbb = ByteBuffer.wrap(toc).order(ByteOrder.LITTLE_ENDIAN)

        // Optional filename directory table (stored right after the count entries, or before first file offset)
        val names = arrayOfNulls<String>(count)
        val dirOff = tbb.getInt(count * 8).toLong() and 0xFFFFFFFFL
        val dirSize = tbb.getInt(count * 8 + 4).toLong() and 0xFFFFFFFFL
        if (dirOff > 0 && dirSize >= count * 48L && dirOff + dirSize <= afsLength && dirSize <= 16L * 1024 * 1024) {
            val dirBuf = readBytes(dirOff, dirSize.toInt())
            for (i in 0 until count) {
                val base = i * 48
                var end = base
                val lim = minOf(base + 32, dirBuf.size)
                while (end < lim && dirBuf[end].toInt() != 0) end++
                val nm = String(dirBuf, base, (end - base).coerceAtLeast(0), Charsets.ISO_8859_1).trim()
                if (nm.isNotEmpty()) names[i] = nm
            }
        }

        val isUs1Like = afsName.contains("US1", true) || afsName.contains("EU1", true) || afsName.contains("JP1", true) || afsName.contains("BR3", true)
        for (i in 0 until count) {
            val entryOff = tbb.getInt(i * 8).toLong() and 0xFFFFFFFFL
            val entrySize = tbb.getInt(i * 8 + 4).toLong() and 0xFFFFFFFFL
            if (entryOff == 0L || entrySize < 4096L || entryOff + entrySize > afsLength) continue
            val rawName = names[i] ?: String.format(Locale.US, "%05d.pak", i)
            val (likelyHero, friendly, baseId) = if (names[i] != null) {
                classifyByFilename(rawName, entrySize)
            } else if (isUs1Like) {
                classifyByBt3Index(i, rawName)
            } else {
                Triple(entrySize in 120_000L..6_000_000L, "$afsName #$i", "goku_mid")
            }
            out += PakCandidate(
                id = "${afsName}_${i}_$rawName",
                afsName = afsName,
                afsOffsetInIso = afsBaseOffset,
                entryIndex = i,
                rawName = rawName,
                friendlyName = friendly,
                sizeBytes = entrySize,
                offsetInSource = afsBaseOffset + entryOff,
                likelyHero = likelyHero,
                suggestedBaseId = baseId,
                sourceKind = sourceKind,
                localFilePath = localFilePath,
            )
        }
    }

    /** Extracts ONLY the selected single .pak (~0.5–3 MB) into cache for instant 3D preview or Addon installation. */
    fun extractCandidateToFile(context: Context, session: ScanSession, cand: PakCandidate, dest: File): File {
        dest.parentFile?.mkdirs()
        when (cand.sourceKind) {
            SourceKind.PAK -> {
                val src = File(cand.localFilePath)
                if (src.isFile && src.canonicalPath != dest.canonicalPath) {
                    src.copyTo(dest, overwrite = true)
                }
            }
            SourceKind.ISO_CHD -> {
                if (session.localSourceFile != null && session.localSourceFile.isFile) {
                    val pfd = android.os.ParcelFileDescriptor.open(session.localSourceFile, android.os.ParcelFileDescriptor.MODE_READ_ONLY)
                    pfd.use { IsoImage.open(it).use { iso -> writeIsoSpan(iso, cand.offsetInSource, cand.sizeBytes, dest) } }
                } else {
                    val uri = session.sourceUri ?: throw IllegalStateException("Missing ISO/CHD URI")
                    val pfd = context.contentResolver.openFileDescriptor(uri, "r") ?: throw IllegalStateException("Cannot open ISO/CHD")
                    pfd.use { IsoImage.open(it).use { iso -> writeIsoSpan(iso, cand.offsetInSource, cand.sizeBytes, dest) } }
                }
            }
            SourceKind.AFS -> {
                if (cand.localFilePath.isNotBlank() && File(cand.localFilePath).isFile) {
                    RandomAccessFile(cand.localFilePath, "r").use { raf ->
                        writeChannelSpan(raf.channel, cand.offsetInSource, cand.sizeBytes, dest)
                    }
                } else {
                    val uri = session.sourceUri ?: throw IllegalStateException("Missing AFS URI")
                    val pfd = context.contentResolver.openFileDescriptor(uri, "r") ?: throw IllegalStateException("Cannot open AFS")
                    pfd.use { FileInputStream(it.fileDescriptor).channel.use { ch -> writeChannelSpan(ch, cand.offsetInSource, cand.sizeBytes, dest) } }
                }
            }
            SourceKind.ARCHIVE_ZIP_7Z_RAR -> {
                val lower = session.displayName.lowercase(Locale.ROOT)
                if (lower.endsWith(".7z") && cand.localFilePath.isNotBlank()) {
                    SevenZFile.builder().setFile(File(cand.localFilePath)).get().use { sz ->
                        while (true) {
                            val e = sz.nextEntry ?: break
                            if (e.name == cand.archiveEntryName) {
                                FileOutputStream(dest).use { out ->
                                    val buf = ByteArray(65536)
                                    while (true) {
                                        val n = sz.read(buf)
                                        if (n <= 0) break
                                        out.write(buf, 0, n)
                                    }
                                }
                                break
                            }
                        }
                    }
                } else if (lower.endsWith(".zip") || lower.endsWith(".drmod")) {
                    val uri = session.sourceUri ?: throw IllegalStateException("Missing ZIP URI")
                    context.contentResolver.openInputStream(uri)?.use { raw ->
                        ZipInputStream(raw).use { zis ->
                            while (true) {
                                val e = zis.nextEntry ?: break
                                if (e.name == cand.archiveEntryName) {
                                    FileOutputStream(dest).use { out -> zis.copyTo(out) }
                                    break
                                }
                                zis.closeEntry()
                            }
                        }
                    }
                } else {
                    throw IllegalStateException("Compressed RAR5 requires .zip/.7z/.iso/.afs/.pak format.")
                }
            }
        }
        return dest
    }

    /** Validates that a file is a real PS2 character model .pak (partCount in 24..128, non-empty part[2] & part[11]). */
    fun isValidCharacterPakFile(file: File): Boolean {
        if (!file.isFile || file.length() < 4096L) return false
        return runCatching {
            RandomAccessFile(file, "r").use { raf ->
                val head = ByteArray(minOf(file.length(), 1024L).toInt())
                raf.readFully(head)
                val bb = ByteBuffer.wrap(head).order(ByteOrder.LITTLE_ENDIAN)
                val n = bb.getInt(0)
                if (n < 24 || n > 256) return@runCatching false
                val tableEnd = 4 + (n + 1) * 4
                if (tableEnd > head.size || tableEnd > file.length()) return@runCatching false
                val o2 = bb.getInt(4 + 2 * 4).toLong() and 0xFFFFFFFFL
                val o3 = bb.getInt(4 + 3 * 4).toLong() and 0xFFFFFFFFL
                val o11 = bb.getInt(4 + 11 * 4).toLong() and 0xFFFFFFFFL
                val o12 = bb.getInt(4 + 12 * 4).toLong() and 0xFFFFFFFFL
                val part2Sz = o3 - o2
                val part11Sz = o12 - o11
                part2Sz >= 0x100 && part11Sz >= 0x100 && o12 <= file.length()
            }
        }.getOrDefault(false)
    }

    /**
     * Installs one extracted .pak candidate directly as an isolated Studio Addon character!
     * - Copies .pak into `<gameData>/mods/<slug>/imported_body.pak` (NEVER overwrites original fighters!)
     * - Writes warrior.txt (`studio_body_pak=imported_body.pak`), mod.txt (`mode=new`), studio.json
     * - Atomically updates enabled.txt AND roster.txt without duplicates
     * - Cleans any temporary staging .pak immediately
     */
    fun installCandidateAsAddon(
        context: Context,
        storage: StudioStorage,
        session: ScanSession,
        cand: PakCandidate,
    ): StudioCharacterSpec {
        val tmp = File(previewCacheDir(context), "import_${System.currentTimeMillis()}_${safeFileName(cand.rawName)}")
        extractCandidateToFile(context, session, cand, tmp)
        try {
            if (!isValidCharacterPakFile(tmp)) {
                throw IllegalArgumentException("Not a valid PS2 character model .pak (${cand.rawName})")
            }
            val cleanName = cand.friendlyName.ifBlank { cand.rawName.substringBeforeLast('.') }
            val draft = StudioCharacterSpec(
                name = "$cleanName (Addon)",
                baseFighterId = cand.suggestedBaseId,
                bodyFighterId = cand.suggestedBaseId,
                stanceId = cand.suggestedBaseId,
                combatStyleId = cand.suggestedBaseId,
                finishersId = cand.suggestedBaseId,
                voiceBaseId = cand.suggestedBaseId,
                importedBodyPak = "imported_body.pak",
            )
            // First create the isolated Addon directory and place imported_body.pak inside it
            val savedInitial = storage.saveCharacter(draft)
            val modDir = File(storage.paths.mods, savedInitial.id)
            val dstPak = File(modDir, "imported_body.pak")
            tmp.copyTo(dstPak, overwrite = true)
            // Re-save cleanly so warrior.txt + mod.txt + enabled.txt + roster.txt are 100% atomic with imported_body.pak
            val finalSpec = storage.saveCharacter(savedInitial.copy(importedBodyPak = "imported_body.pak"))
            return finalSpec
        } finally {
            tmp.delete()
            clearStagingCache(context, storage.paths)
        }
    }

    private fun writeIsoSpan(iso: IsoImage, offset: Long, size: Long, dest: File) {
        FileOutputStream(dest).use { out ->
            val buf = ByteArray(128 * 1024)
            var left = size
            var pos = offset
            while (left > 0) {
                val chunk = minOf(left, buf.size.toLong()).toInt()
                iso.readInto(pos, ByteBuffer.wrap(buf, 0, chunk))
                out.write(buf, 0, chunk)
                pos += chunk
                left -= chunk
            }
        }
    }

    private fun writeChannelSpan(ch: FileChannel, offset: Long, size: Long, dest: File) {
        FileOutputStream(dest).use { out ->
            val buf = ByteArray(128 * 1024)
            var left = size
            var pos = offset
            while (left > 0) {
                val chunk = minOf(left, buf.size.toLong()).toInt()
                val bb = ByteBuffer.wrap(buf, 0, chunk)
                while (bb.hasRemaining()) {
                    val n = ch.read(bb, pos)
                    if (n <= 0) break
                    pos += n
                }
                val got = bb.position()
                if (got <= 0) break
                out.write(buf, 0, got)
                left -= got
            }
        }
    }

    private fun classifyByFilename(rawName: String, sizeBytes: Long): Triple<Boolean, String, String> {
        val lower = rawName.lowercase(Locale.ROOT)
        if (NON_HERO_REGEX.containsMatchIn(lower)) {
            return Triple(false, rawName.substringBeforeLast('.'), "goku_mid")
        }
        val is1p = CHAR_1P_PATTERN.containsMatchIn(lower) || CHAR_DMG_PATTERN.containsMatchIn(lower)
        val hasHeroWord = HERO_NAME_REGEX.containsMatchIn(lower)
        val goodSize = sizeBytes == 0L || sizeBytes in 90_000L..8_000_000L
        val likelyHero = (is1p || hasHeroWord) && goodSize

        val pretty = rawName.substringBeforeLast('.')
            .replace(Regex("""_([0-9])_1p$""", RegexOption.IGNORE_CASE), " (Costume $1)")
            .replace("_1p", "", ignoreCase = true)
            .replace('_', ' ')
            .trim()
            .replaceFirstChar { it.uppercaseChar() }

        val suggestedBase = when {
            lower.contains("broly") -> "broly_lssj"
            lower.contains("vegeta") -> "vegeta_end"
            lower.contains("gohan") -> "gohan_adult"
            lower.contains("trunks") -> "trunks_sword"
            lower.contains("piccolo") -> "piccolo_end"
            lower.contains("frieza") || lower.contains("freezer") -> "frieza_final"
            lower.contains("cell") -> "cell_perfect"
            lower.contains("buu") || lower.contains("boo") -> "kid_buu"
            lower.contains("gogeta") -> "gogeta_ssj4"
            lower.contains("vegito") || lower.contains("vegetto") -> "vegito_ssj"
            else -> "goku_end"
        }
        return Triple(likelyHero, pretty.ifEmpty { rawName }, suggestedBase)
    }

    private fun classifyByBt3Index(index0: Int, rawName: String): Triple<Boolean, String, String> {
        val id1 = index0 + 1
        if (id1 >= BT3_MODEL_FILE_1BASED && id1 < BT3_MODEL_FILE_1BASED + BT3_FIGHTER_COUNT * 10) {
            val chara = (id1 - BT3_MODEL_FILE_1BASED) / 10
            val slot = (id1 - BT3_MODEL_FILE_1BASED) % 10
            if (slot in 0..7) {
                val fighterName = BT3_COMMON_NAMES.getOrNull(chara) ?: "Fighter #$chara"
                val cos = (slot % 4) + 1
                val dmgTag = if (slot >= 4) " Damaged" else ""
                val suggested = StudioCatalog.fighters.firstOrNull { it.bt3Id == chara }?.canonicalId ?: "goku_end"
                return Triple(true, "$fighterName · C$cos$dmgTag", suggested)
            }
        }
        return Triple(false, rawName, "goku_mid")
    }

    private fun queryDisplayName(context: Context, uri: Uri): String {
        runCatching {
            context.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
                if (c.moveToFirst()) return c.getString(0) ?: "mod.pak"
            }
        }
        return uri.lastPathSegment?.substringAfterLast('/') ?: "mod.pak"
    }

    private fun safeFileName(s: String): String =
        s.replace(Regex("""[^A-Za-z0-9._\-]"""), "_").take(48)
}

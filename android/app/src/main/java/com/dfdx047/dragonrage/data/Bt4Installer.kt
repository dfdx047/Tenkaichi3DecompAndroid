package com.dfdx047.dragonrage.data

import android.content.ContentResolver
import android.content.Context
import android.net.Uri
import com.dfdx047.dragonrage.R
import java.io.File
import java.io.FileInputStream
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.security.MessageDigest
import java.util.Locale
import java.util.concurrent.atomic.AtomicBoolean
import java.util.zip.CRC32
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/**
 * Budokai Tenkaichi 4 (BT4decomp): what its PC setup does (port/setup/native.cpp, step_data), for
 * Android. Team BT4's Beta 14 Rev2 image, English or Spanish (told apart by BIN/DBZ4.BIN's SHA-1, as the setup
 * does), is unpacked into bt4/gamedata in BT4decomp's layout:
 *   pzs4usN/NNNNN.bin  every entry of DATA/PZS4USN.AFS, cut by the sector table DBZ4.BIN holds for it
 *   disc/...           the loose files (SLUS_219.78, BIN/DBZ4.BIN, BIN/DBZP.BIN, the ADX and PSS of DATA/)
 * Each file is checked against the size and CRC-32 of plat_verify_tab[_eng].h (assets/bt4dec/verify_LANG.bin, made
 * from those headers), so a damaged image stops the install instead of a game that breaks later. It goes into
 * gamedata.part first and becomes gamedata/ only once all of it is there; .bt4-language tells the engine its
 * language (game_profile.c, base_language). The image is not needed afterwards.
 *
 * Both are in the app's private storage (GamePaths.bt4GameData), not on shared storage: there each of the 116,686
 * files went through FUSE and the install took about 18 minutes (GamePaths). What 1.0.2 left on shared storage is
 * deleted once the new copy is in place.
 */
class Bt4Installer(
    private val context: Context,
    private val paths: GamePaths,
    private val resolver: ContentResolver,
) {
    private val diary = ActivityLog.of(paths) // (BT4's own, not the launcher's last-loaded game's)

    fun currentState(): InstallState {
        if (!paths.installedMarker.exists()) return InstallState.NotInstalled
        val lines = paths.installedMarker.readText().lines()
        // An update from 1.0.x: the old BT4 engine left its own marker here (files=, bytes=, game=bt4: its runtime/data
        // and the image's address), with none of BT4decomp's files. Not installed for BT4decomp: the player imports the
        // image again (the install replaces gamedata/; the saves are elsewhere and stay).
        if (lines.none { it.startsWith("language=") } || !File(paths.gameData, "pzs4us0").isDirectory) {
            return InstallState.NotInstalled
        }
        // Earlier 1.1.0 builds formatted "%05d.bin" with the default Locale, producing Arabic-Indic digits (e.g.
        // "٠٠٠٠٤.bin") on Arabic/Persian/Urdu devices. Repair those filenames in the background once if needed.
        if (File(paths.gameData, "pzs4us1").isDirectory && !File(paths.gameData, "pzs4us1/00004.bin").exists()) {
            repairLocalizedFilenamesAsync(paths.gameData)
        }
        val files = lines.firstOrNull { it.startsWith("files=") }?.substringAfter('=')?.toIntOrNull() ?: 0
        val bytes = lines.firstOrNull { it.startsWith("bytes=") }?.substringAfter('=')?.toLongOrNull() ?: 0L
        return InstallState.Installed(files, bytes, game = Game.BT4)
    }

    private class Table(val counts: IntArray, val size: IntArray, val crc: IntArray)

    private fun table(language: String): Table {
        val raw = context.assets.open("bt4dec/verify_$language.bin").use { it.readBytes() }
        val b = ByteBuffer.wrap(raw).order(ByteOrder.LITTLE_ENDIAN)
        check(b.int == 0x56345442) { "verify table" } // "BT4V"
        val counts = IntArray(4) { b.int }
        val n = (raw.size - 20) / 8
        val size = IntArray(n)
        val crc = IntArray(n)
        for (i in 0 until n) { size[i] = b.int; crc[i] = b.int }
        return Table(counts, size, crc)
    }

    suspend fun install(uri: Uri, report: (InstallState.Working) -> Unit): InstallState.Installed = withContext(Dispatchers.IO) {
        report(InstallState.Working(context.getString(R.string.step_checking), 0f, context.getString(R.string.detail_finding)))
        val pfd = resolver.openFileDescriptor(uri, "r") ?: throw GameDataInstaller.Stop(context.getString(R.string.err_open_file))
        val target = paths.bt4GameData
        val part = File(target.parentFile, "gamedata.part")
        var files = 0
        var bytes = 0L
        var language = ""
        pfd.use {
            val channel = FileInputStream(pfd.fileDescriptor).channel
            diary.info("iso", "bt4: image of ${runCatching { channel.size() }.getOrDefault(-1L) shr 20} MB")
            val iso = try {
                IsoImage.open(pfd)
            } catch (e: IOException) {
                throw GameDataInstaller.Stop(GameDataInstaller.notIsoMessage(context, channel))
            }
            iso.use {
                val index = iso.find("BIN/DBZ4.BIN")
                if (iso.find(ELF) == null || index == null || index.size > (16L shl 20)) {
                    diary.warn("iso", "bt4: no $ELF or BIN/DBZ4.BIN; top of the image: " + iso.files.map { it.path.substringBefore('/') }.distinct().take(20))
                    throw GameDataInstaller.Stop(context.getString(R.string.bt4_err_not_bt4, GameDataInstaller.foundInImage(context, iso)))
                }
                val db = iso.read(index.offset, index.size.toInt())
                val sha1 = MessageDigest.getInstance("SHA-1").digest(db).joinToString("") { "%02x".format(Locale.ROOT, it) }
                language = when (sha1) {
                    INDEX_SHA1_EN -> "en"
                    INDEX_SHA1_ES -> "es"
                    else -> {
                        diary.warn("iso", "bt4: BIN/DBZ4.BIN SHA-1 $sha1: not Beta 14 Rev2 EN/ES")
                        throw GameDataInstaller.Stop(context.getString(R.string.bt4dec_err_version, sha1.take(8)))
                    }
                }
                diary.info("iso", "bt4: Beta 14 Rev2, language $language (DBZ4.BIN SHA-1 $sha1)")
                val t = table(language)
                // where each file of the table comes from: the AFS entries by DBZ4.BIN's sector tables, then the loose files
                val from = ArrayList<Pair<Long, Long>>(t.size.size)
                val to = ArrayList<String>(t.size.size)
                for (n in 0 until 4) {
                    val afs = iso.find("DATA/PZS4US$n.AFS") ?: throw GameDataInstaller.Stop(context.getString(R.string.bt4dec_err_file, "DATA/PZS4US$n.AFS"))
                    val key = "pzs4us$n.afs\u0000".toByteArray()
                    val at = indexOf(db, key) - 16
                    val h = ByteBuffer.wrap(db, at, 16).order(ByteOrder.LITTLE_ENDIAN)
                    val zero = h.int; val hsize = h.int; val count = h.int; val dup = h.int
                    if (at < 0 || zero != 0 || count != t.counts[n] || dup != count || hsize != 0x11A + count * 2 || at + hsize > db.size) {
                        throw GameDataInstaller.Stop(context.getString(R.string.bt4dec_err_file, "BIN/DBZ4.BIN"))
                    }
                    var pos = 0L
                    for (i in 0 until count) {
                        val sectors = ((db[at + 0x11A + i * 2].toInt() and 0xFF) or ((db[at + 0x11B + i * 2].toInt() and 0xFF) shl 8)).toLong()
                        var len = sectors * SECTOR
                        if (pos + len > afs.size) len = afs.size - pos
                        from += (afs.offset + pos) to len
                        to += "pzs4us$n/%05d.bin".format(Locale.ROOT, i)
                        pos += sectors * SECTOR
                    }
                }
                for (name in LOOSE) {
                    val e = iso.find(name.removePrefix("disc/")) ?: throw GameDataInstaller.Stop(context.getString(R.string.bt4dec_err_file, name))
                    from += e.offset to e.size
                    to += name
                }
                if (from.size != t.size.size) throw GameDataInstaller.Stop(context.getString(R.string.bt4dec_err_file, "BIN/DBZ4.BIN"))
                val total = from.sumOf { it.second }
                // an image cut short (a 1.1.0 log: 4607 MB of an image whose game reaches past 5.6 GB) says so before the
                // extraction, not as "The image ends early" some way into it
                val end = from.maxOf { it.first + it.second }
                if (end > iso.size) throw GameDataInstaller.Stop(context.getString(R.string.err_image_short, (iso.size shr 20).toInt(), (end shr 20).toInt()))
                val need = (total shr 20) + 256
                target.parentFile?.mkdirs()
                // what an earlier failed run left goes before the space is measured: it is not kept, and counted
                // it could refuse a phone that has the room
                part.deleteRecursively()
                val free = target.parentFile!!.usableSpace shr 20
                if (free < need) throw GameDataInstaller.Stop(context.getString(R.string.bt4dec_err_space, need.toInt(), free.toInt()))

                part.mkdirs()
                val started = System.nanoTime()
                val buf = ByteBuffer.allocate(1 shl 20)
                val crc = CRC32()
                val made = HashSet<String>()
                var lastReport = 0L
                // a run that stops half way (a read error, the image going away) takes its gigabytes with it: a 1.1.0
                // log has three failed runs that each left theirs in private storage, out of the player's reach
                try {
                    for (k in from.indices) {
                        val (off, len) = from[k]
                        val name = to[k]
                        val out = File(part, name)
                        val dir = name.substringBeforeLast('/', "")
                        if (made.add(dir)) out.parentFile?.mkdirs()
                        crc.reset()
                        java.io.FileOutputStream(out).use { os ->
                            var at = 0L
                            while (at < len) {
                                buf.clear()
                                buf.limit(minOf(buf.capacity().toLong(), len - at).toInt())
                                iso.readInto(off + at, buf)
                                crc.update(buf.array(), 0, buf.limit())
                                os.write(buf.array(), 0, buf.limit())
                                at += buf.limit()
                            }
                        }
                        if (len != (t.size[k].toLong() and 0xFFFFFFFFL) || crc.value != (t.crc[k].toLong() and 0xFFFFFFFFL)) {
                            diary.warn("iso", "bt4: $name: $len bytes CRC %08X, the table has %d bytes CRC %08X".format(Locale.ROOT, crc.value, t.size[k], t.crc[k]))
                            throw GameDataInstaller.Stop(context.getString(R.string.bt4dec_err_file, name))
                        }
                        files++
                        bytes += len
                        val now = System.nanoTime()
                        if (now - lastReport > 200_000_000L) {
                            lastReport = now
                            report(InstallState.Working(context.getString(R.string.step_extracting), bytes.toFloat() / total, "$files / ${from.size} · ${bytes shr 20} / ${total shr 20} MB"))
                        }
                    }
                } catch (e: Throwable) {
                    part.deleteRecursively()
                    throw e
                }
                diary.info("iso", "bt4: unpacked in ${(System.nanoTime() - started) / 1_000_000_000L} s")
            }
        }
        File(part, ".bt4-language").writeText(language + "\n")
        File(part, ".installed").writeText("files=$files\nbytes=$bytes\ngame=bt4\nlanguage=$language\n")
        target.deleteRecursively()
        if (!part.renameTo(target)) throw GameDataInstaller.Stop(context.getString(R.string.bt4dec_err_file, "gamedata"))
        paths.isoUri.delete()
        diary.info("iso", "bt4: $files files, ${bytes shr 20} MB in $target ($language); the image is no longer needed")
        // what earlier versions left on shared storage: 1.0.2's gamedata (deleting its files through FUSE takes minutes,
        // so not while the player waits; the new copy is already the one used) and 1.0.x's runtime/data
        Thread {
            File(paths.root, "gamedata.part").deleteRecursively()
            paths.bt4OldGameData.deleteRecursively()
            paths.runtimeData.deleteRecursively()
        }.start()
        InstallState.Installed(files, bytes, game = Game.BT4)
    }

    fun uninstall() {
        File(paths.bt4GameData.parentFile, "gamedata.part").deleteRecursively()
        paths.bt4GameData.deleteRecursively()
        File(paths.root, "gamedata.part").deleteRecursively() // (1.0.2's, on shared storage)
        paths.bt4OldGameData.deleteRecursively()
        paths.runtimeData.deleteRecursively() // (the old BT4 engine's)
        paths.isoUri.delete()
    }

    private fun indexOf(hay: ByteArray, needle: ByteArray): Int {
        outer@ for (i in 0..hay.size - needle.size) {
            for (j in needle.indices) if (hay[i + j] != needle[j]) continue@outer
            return i
        }
        return -1
    }

    companion object {
        const val ELF = "SLUS_219.78"
        private const val SECTOR = 2048L
        private val repairingLocalized = AtomicBoolean(false)

        private fun repairLocalizedFilenamesAsync(gameData: File) {
            if (!repairingLocalized.compareAndSet(false, true)) return
            Thread({
                try {
                    var renamed = 0
                    for (n in 0 until 4) {
                        val dir = File(gameData, "pzs4us$n")
                        val entries = dir.listFiles() ?: continue
                        for (f in entries) {
                            val name = f.name
                            if (!name.endsWith(".bin") || name.length < 5) continue
                            var nonAscii = false
                            val sb = StringBuilder(name.length)
                            for (i in 0 until name.length - 4) {
                                val ch = name[i]
                                if (ch in '0'..'9') {
                                    sb.append(ch)
                                } else {
                                    val digit = Character.getNumericValue(ch)
                                    if (digit in 0..9) {
                                        sb.append(('0'.code + digit).toChar())
                                        nonAscii = true
                                    } else {
                                        nonAscii = false
                                        break
                                    }
                                }
                            }
                            if (nonAscii) {
                                sb.append(".bin")
                                val dst = File(dir, sb.toString())
                                if (!dst.exists() && f.renameTo(dst)) renamed++
                            }
                        }
                    }
                    if (renamed > 0) {
                        ActivityLog.info("iso", "bt4: repaired $renamed localized partition filenames to ASCII digits")
                    }
                } finally {
                    repairingLocalized.set(false)
                }
            }, "bt4-filename-repair").start()
        }
        /** BIN/DBZ4.BIN of Beta 14 Rev2 (port/setup/native.cpp, step_data). */
        const val INDEX_SHA1_EN = "145837274421c39ae7eedc3fa1b697d4212541c2"
        const val INDEX_SHA1_ES = "989ee93cbd31508717bc245793c1e89c50109e0f"
        /** plat_verify_tab.h, kVerifyLoose: after the AFS entries, in this order. */
        val LOOSE = listOf(
            "disc/BIN/DBZ4.BIN", "disc/BIN/DBZP.BIN", "disc/DATA/PZS4US.DIR", "disc/DATA/ZS4USED.ADX", "disc/DATA/ZS4USED.PSS",
            "disc/DATA/ZS4USOP.ADX", "disc/DATA/ZS4USOP.PSS", "disc/SLUS_219.78",
        )
    }
}

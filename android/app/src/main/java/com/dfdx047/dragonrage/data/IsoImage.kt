package com.dfdx047.dragonrage.data

import android.os.ParcelFileDescriptor
import java.io.Closeable
import java.io.FileInputStream
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.channels.FileChannel

/**
 * A read-only ISO 9660 image (the layout of port/setup/native.cpp): the primary volume descriptor at sector 16,
 * then the directory records from the root. Paths are kept as on the disc ("DATA/PZS3US1.AFS"), without ";1".
 *
 * Supports both raw .ISO images (via FileChannel) and compressed .CHD images (via native libchdr random access)
 * transparently with zero full-file decompression.
 */
class IsoImage private constructor(
    private val source: DiscSource,
    val isChd: Boolean,
    val physicalSize: Long,
) : Closeable {
    data class Entry(val path: String, val offset: Long, var size: Long)

    interface DiscSource : Closeable {
        val logicalSize: Long
        fun readInto(offset: Long, buf: ByteBuffer)
    }

    private class ChannelSource(private val channel: FileChannel) : DiscSource {
        override val logicalSize: Long get() = channel.size()
        override fun readInto(offset: Long, buf: ByteBuffer) {
            var pos = offset
            while (buf.hasRemaining()) {
                val n = channel.read(buf, pos)
                if (n < 0) throw IOException("The image ends early (incomplete file?)")
                pos += n
            }
        }
        override fun close() = channel.close()
    }

    private class ChdSource(private val handle: Long) : DiscSource {
        override val logicalSize: Long = ChdNative.logicalSize(handle)
        private var scratch = ByteArray(65536)

        override fun readInto(offset: Long, buf: ByteBuffer) {
            var pos = offset
            val remaining = buf.remaining()
            if (buf.hasArray()) {
                val arr = buf.array()
                val base = buf.arrayOffset() + buf.position()
                var done = 0
                while (done < remaining) {
                    val got = ChdNative.read(handle, pos + done, arr, base + done, remaining - done)
                    if (got <= 0) throw IOException("The CHD image ends early (incomplete or corrupt CHD?)")
                    done += got
                }
                buf.position(buf.position() + remaining)
            } else {
                var left = remaining
                while (left > 0) {
                    val chunk = minOf(left, scratch.size)
                    val got = ChdNative.read(handle, pos, scratch, 0, chunk)
                    if (got <= 0) throw IOException("The CHD image ends early (incomplete or corrupt CHD?)")
                    buf.put(scratch, 0, got)
                    pos += got
                    left -= got
                }
            }
        }

        override fun close() {
            ChdNative.close(handle)
        }
    }

    /** Backwards-compatible constructor for raw ISO FileChannel callers/tests. */
    constructor(channel: FileChannel) : this(
        source = ChannelSource(channel),
        isChd = false,
        physicalSize = try { channel.size() } catch (_: Throwable) { 0L },
    )

    val files = mutableListOf<Entry>()

    /** The whole logical (uncompressed) image's length in bytes. */
    val size: Long get() = source.logicalSize

    init {
        val pvd = read(16L * SECTOR, SECTOR)
        if (pvd[0].toInt() != 1 || String(pvd, 1, 5, Charsets.US_ASCII) != "CD001") {
            close()
            throw IOException("Not an ISO 9660 image")
        }
        val root = ByteBuffer.wrap(pvd).order(ByteOrder.LITTLE_ENDIAN)
        val lba = root.getInt(156 + 2).toLong() and 0xFFFFFFFFL
        val rootSize = root.getInt(156 + 10).toLong() and 0xFFFFFFFFL
        walk(lba, rootSize, "", 0)
    }

    fun find(path: String): Entry? = files.firstOrNull { it.path.equals(path, ignoreCase = true) }

    fun read(offset: Long, length: Int): ByteArray {
        val out = ByteArray(length)
        readInto(offset, ByteBuffer.wrap(out))
        return out
    }

    fun readInto(offset: Long, buf: ByteBuffer) = source.readInto(offset, buf)

    private fun walk(lba: Long, size: Long, dir: String, depth: Int) {
        if (depth > 8 || size > 16L * 1024 * 1024) return
        val d = read(lba * SECTOR, size.toInt())
        val bb = ByteBuffer.wrap(d).order(ByteOrder.LITTLE_ENDIAN)
        var pos = 0
        while (pos + 34 <= d.size) {
            val len = d[pos].toInt() and 0xFF
            if (len == 0) { // records do not cross sectors: the rest of this one is padding
                pos = (pos / SECTOR + 1) * SECTOR
                continue
            }
            if (pos + len > d.size) break
            val extent = bb.getInt(pos + 2).toLong() and 0xFFFFFFFFL
            val bytes = bb.getInt(pos + 10).toLong() and 0xFFFFFFFFL
            val flags = d[pos + 25].toInt()
            val nameLen = d[pos + 32].toInt() and 0xFF
            val rawName = String(d, pos + 33, minOf(nameLen, len - 33).coerceAtLeast(0), Charsets.ISO_8859_1)
            pos += len
            if (nameLen == 1 && (rawName[0] == '\u0000' || rawName[0] == '\u0001')) continue // "." and ".."
            var name = rawName.substringBefore(';')
            if (name.endsWith('.') && flags and 2 == 0) name = name.dropLast(1)
            val path = if (dir.isEmpty()) name else "$dir/$name"
            if (flags and 2 != 0) {
                walk(extent, bytes, path, depth + 1)
            } else {
                val last = files.lastOrNull()
                if (last != null && last.path == path) last.size += bytes // a file in several extents
                else files += Entry(path, extent * SECTOR, bytes)
            }
        }
    }

    override fun close() = source.close()

    companion object {
        const val SECTOR = 2048

        /** Opens either a raw .ISO or a compressed .CHD disc image from an Android ParcelFileDescriptor. */
        fun open(pfd: ParcelFileDescriptor): IsoImage {
            val channel = FileInputStream(pfd.fileDescriptor).channel
            val physSize = runCatching { channel.size() }.getOrDefault(0L)
            val head = ByteArray(8)
            val hb = ByteBuffer.wrap(head)
            val n = runCatching { channel.read(hb, 0L) }.getOrDefault(0)
            if (n == 8 && String(head, Charsets.US_ASCII) == "MComprHD") {
                val handle = ChdNative.openFd(pfd.fd)
                if (handle == 0L) {
                    channel.close()
                    throw IOException("Failed to open CHD image")
                }
                channel.close()
                return IsoImage(ChdSource(handle), isChd = true, physicalSize = physSize)
            }
            return IsoImage(ChannelSource(channel), isChd = false, physicalSize = physSize)
        }
    }
}

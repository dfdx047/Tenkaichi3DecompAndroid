package com.dfdx047.dragonrage.data

import android.util.Log
import androidx.annotation.Keep

/**
 * JNI bridge to libdrchd.so (libchdr + LZMA + Zstd + zlib + FLAC + Huffman).
 * Allows random-access reading of PS2 DVD/CD .chd images directly through Android SAF file descriptors.
 */
@Keep
object ChdNative {
    val available: Boolean by lazy {
        runCatching {
            System.loadLibrary("drchd")
            true
        }.onFailure {
            Log.w("bt3", "libdrchd unavailable: .chd support disabled", it)
        }.getOrDefault(false)
    }

    fun openFd(fd: Int): Long = if (available) nativeOpenFd(fd) else 0L
    fun logicalSize(handle: Long): Long = if (handle != 0L) nativeLogicalSize(handle) else 0L
    fun read(handle: Long, offset: Long, buf: ByteArray, dstOff: Int, len: Int): Int =
        if (handle != 0L) nativeRead(handle, offset, buf, dstOff, len) else -1
    fun close(handle: Long) {
        if (handle != 0L) nativeClose(handle)
    }

    @JvmStatic
    private external fun nativeOpenFd(fd: Int): Long

    @JvmStatic
    private external fun nativeLogicalSize(handle: Long): Long

    @JvmStatic
    private external fun nativeRead(handle: Long, offset: Long, outArr: ByteArray, dstOff: Int, len: Int): Int

    @JvmStatic
    private external fun nativeClose(handle: Long)
}

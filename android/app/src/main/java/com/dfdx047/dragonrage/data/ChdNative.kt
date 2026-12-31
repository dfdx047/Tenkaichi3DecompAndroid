// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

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

    /** Extracts a .7z archive (LZMA/LZMA2/BCJ/Delta/Copy) into destDir. Returns file count >= 0, or < 0 on error. */
    fun extract7z(srcPath: String, destDir: String): Int =
        if (available) nativeExtract7z(srcPath, destDir) else -1

    @JvmStatic
    private external fun nativeExtract7z(srcPath: String, destDir: String): Int

    @JvmStatic
    private external fun nativeOpenFd(fd: Int): Long

    @JvmStatic
    private external fun nativeLogicalSize(handle: Long): Long

    @JvmStatic
    private external fun nativeRead(handle: Long, offset: Long, outArr: ByteArray, dstOff: Int, len: Int): Int

    @JvmStatic
    private external fun nativeClose(handle: Long)
}

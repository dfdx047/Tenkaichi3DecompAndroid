// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.util.Log
import androidx.annotation.Keep

/**
 * JNI bridge to libtexfast.so (ARM64 NEON + Hardware CRC32 multi-threaded ZIP / Split-ZIP & native SMP RAR4/RAR5 extractor).
 * Supports crash-safe resume (skips valid files), atomic .part->rename writes, and final integrity verification.
 */
@Keep
object NativeTexExtractor {
    @Keep
    interface ProgressCallback {
        /** Return true to continue extraction, false to cancel cleanly (keeping extracted files intact for resume). */
        @Keep
        fun onProgress(doneBytes: Long, totalBytes: Long, doneFiles: Long, totalFiles: Long, skippedResumed: Long): Boolean
    }

    data class Result(
        val status: Int,            // 0 = OK, -2 = unsupported method, -3 = ENOSPC, -4 = cancelled, -5 = corrupt, -1 = error
        val totalFiles: Long,
        val replacementTextures: Long,
        val skippedResumed: Long,
        val verifiedOk: Long,
        val failedCount: Long,
        val totalBytes: Long,
    )

    val available: Boolean by lazy {
        runCatching {
            System.loadLibrary("texfast")
            true
        }.onFailure {
            Log.w("bt3", "libtexfast unavailable, falling back to JVM extractor", it)
        }.getOrDefault(false)
    }

    fun extractZipFds(fds: IntArray, sizes: LongArray, destDir: String, cb: ProgressCallback?): Result {
        val raw = nativeExtractZipFds(fds, sizes, destDir, cb)
        return Result(
            status = raw.getOrElse(0) { -1L }.toInt(),
            totalFiles = raw.getOrElse(1) { 0L },
            replacementTextures = raw.getOrElse(2) { 0L },
            skippedResumed = raw.getOrElse(3) { 0L },
            verifiedOk = raw.getOrElse(4) { 0L },
            failedCount = raw.getOrElse(5) { 0L },
            totalBytes = raw.getOrElse(6) { 0L },
        )
    }

    fun extractRarFd(fd: Int, destDir: String, cb: ProgressCallback?): Result {
        val raw = nativeExtractRarPath("/proc/self/fd/$fd", destDir, cb)
        return Result(
            status = raw.getOrElse(0) { -1L }.toInt(),
            totalFiles = raw.getOrElse(1) { 0L },
            replacementTextures = raw.getOrElse(2) { 0L },
            skippedResumed = raw.getOrElse(3) { 0L },
            verifiedOk = raw.getOrElse(4) { 0L },
            failedCount = raw.getOrElse(5) { 0L },
            totalBytes = raw.getOrElse(6) { 0L },
        )
    }

    @JvmStatic
    private external fun nativeExtractZipFds(fds: IntArray, sizes: LongArray, destDir: String, cb: ProgressCallback?): LongArray

    @JvmStatic
    private external fun nativeExtractRarPath(rarPath: String, destDir: String, cb: ProgressCallback?): LongArray
}

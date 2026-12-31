// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

package com.dfdx047.dragonrage.data

import android.content.Context
import android.media.AudioFormat
import android.media.MediaCodec
import android.media.MediaExtractor
import android.media.MediaFormat
import android.net.Uri
import android.os.Build
import java.io.BufferedOutputStream
import java.io.File
import java.io.FileOutputStream
import java.io.RandomAccessFile
import java.nio.ByteOrder
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.roundToInt
import kotlin.math.sqrt

/**
 * Pure Android native audio converter (MediaExtractor + MediaCodec -> CRI ADX v4).
 *
 * Accepts any audio or media file Android can decode (.opus, .ogg, .m4a, .aac, .flac, .mp3, .wav,
 * .mp4, .webm, .amr, .3gp, etc.) and encodes it into a lightweight, zero-CPU-overhead CRI ADX v4
 * file (4-bit ADPCM, 18-byte frames, seamless full-track loop) bit-compatible with BT3 & BT4's
 * native `snd_adx.c` engine streamer.
 */
object AudioConverter {

    val CONVERTIBLE_EXTS = setOf(
        "opus", "ogg", "oga", "m4a", "aac", "flac", "mp4", "webm", "mkv", "amr", "3gp", "wma",
    )
    val ALL_AUDIO_EXTS = CONVERTIBLE_EXTS + setOf("adx", "mp3", "wav")

    private const val HIGHPASS_HZ = 500
    private const val HEADER_SIZE = 0x40
    private const val FRAME_SAMPLES = 32
    private const val FRAME_BYTES = 18

    /**
     * Decodes [uri] using Android's MediaCodec and writes a looping CRI ADX v4 stream into [outFile].
     * Works on any Android 8+ device with zero native external dependencies.
     */
    fun convertUriToAdx(
        context: Context,
        uri: Uri,
        outFile: File,
        onProgress: (Int) -> Unit = {},
    ) {
        val extractor = MediaExtractor()
        try {
            extractor.setDataSource(context, uri, null)
            convertExtractorToAdx(extractor, outFile, onProgress)
        } finally {
            runCatching { extractor.release() }
        }
    }

    /** File-based overload (e.g. for songs extracted from a .zip archive). */
    fun convertFileToAdx(
        inFile: File,
        outFile: File,
        onProgress: (Int) -> Unit = {},
    ) {
        val extractor = MediaExtractor()
        try {
            extractor.setDataSource(inFile.absolutePath)
            convertExtractorToAdx(extractor, outFile, onProgress)
        } finally {
            runCatching { extractor.release() }
        }
    }

    private fun convertExtractorToAdx(
        extractor: MediaExtractor,
        outFile: File,
        onProgress: (Int) -> Unit,
    ) {
        var audioTrack = -1
        var format: MediaFormat? = null
        for (i in 0 until extractor.trackCount) {
            val f = extractor.getTrackFormat(i)
            val mime = f.getString(MediaFormat.KEY_MIME).orEmpty()
            if (mime.startsWith("audio/")) {
                audioTrack = i
                format = f
                break
            }
        }
        if (audioTrack < 0 || format == null) {
            throw IllegalArgumentException("Nenhuma faixa de áudio encontrada no arquivo.")
        }
        extractor.selectTrack(audioTrack)
        val mime = format.getString(MediaFormat.KEY_MIME)!!
        val durationUs = if (format.containsKey(MediaFormat.KEY_DURATION)) format.getLong(MediaFormat.KEY_DURATION) else 0L
        var sampleRate = if (format.containsKey(MediaFormat.KEY_SAMPLE_RATE)) format.getInteger(MediaFormat.KEY_SAMPLE_RATE) else 44100
        var srcChannels = if (format.containsKey(MediaFormat.KEY_CHANNEL_COUNT)) format.getInteger(MediaFormat.KEY_CHANNEL_COUNT) else 2
        var outChannels = srcChannels.coerceIn(1, 2)
        var pcmEncoding = AudioFormat.ENCODING_PCM_16BIT
        if (Build.VERSION.SDK_INT >= 24 && format.containsKey(MediaFormat.KEY_PCM_ENCODING)) {
            pcmEncoding = format.getInteger(MediaFormat.KEY_PCM_ENCODING)
        }

        val codec = MediaCodec.createDecoderByType(mime)
        var outStream: BufferedOutputStream? = null
        val tmpFile = File(outFile.parentFile, ".conv_${System.nanoTime()}.adx")

        try {
            codec.configure(format, null, null, 0)
            codec.start()

            outFile.parentFile?.mkdirs()
            outStream = BufferedOutputStream(FileOutputStream(tmpFile), 65536)
            // Reserve 64-byte header; patched with exact totalSamples & loop offsets at end.
            outStream.write(ByteArray(HEADER_SIZE))

            var coefs = computeCoefs(sampleRate)
            val hist1 = IntArray(2)
            val hist2 = IntArray(2)
            val block = Array(2) { IntArray(FRAME_SAMPLES) }
            val frameBuf = ByteArray(FRAME_BYTES)
            var blockPos = 0
            var totalSamples = 0L

            val info = MediaCodec.BufferInfo()
            var inputDone = false
            var outputDone = false
            var lastPct = -1

            fun flushBlock() {
                if (blockPos == 0) return
                for (ch in 0 until outChannels) {
                    for (k in blockPos until FRAME_SAMPLES) block[ch][k] = 0
                    encodeFrame(block[ch], coefs.first, coefs.second, hist1, hist2, ch, frameBuf)
                    outStream!!.write(frameBuf)
                }
                totalSamples += FRAME_SAMPLES
                blockPos = 0
            }

            while (!outputDone) {
                if (!inputDone) {
                    val inIdx = codec.dequeueInputBuffer(10_000)
                    if (inIdx >= 0) {
                        val inBuf = codec.getInputBuffer(inIdx)!!
                        val read = extractor.readSampleData(inBuf, 0)
                        if (read < 0) {
                            codec.queueInputBuffer(inIdx, 0, 0, 0L, MediaCodec.BUFFER_FLAG_END_OF_STREAM)
                            inputDone = true
                        } else {
                            val pts = extractor.sampleTime.coerceAtLeast(0L)
                            codec.queueInputBuffer(inIdx, 0, read, pts, 0)
                            extractor.advance()
                            if (durationUs > 0L) {
                                val pct = ((pts * 100L) / durationUs).toInt().coerceIn(0, 99)
                                if (pct != lastPct) {
                                    lastPct = pct
                                    onProgress(pct)
                                }
                            }
                        }
                    }
                }

                val outIdx = codec.dequeueOutputBuffer(info, 10_000)
                when {
                    outIdx == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED -> {
                        val of = codec.outputFormat
                        if (of.containsKey(MediaFormat.KEY_SAMPLE_RATE)) {
                            sampleRate = of.getInteger(MediaFormat.KEY_SAMPLE_RATE)
                            coefs = computeCoefs(sampleRate)
                        }
                        if (of.containsKey(MediaFormat.KEY_CHANNEL_COUNT)) {
                            srcChannels = of.getInteger(MediaFormat.KEY_CHANNEL_COUNT).coerceAtLeast(1)
                            outChannels = srcChannels.coerceIn(1, 2)
                        }
                        if (Build.VERSION.SDK_INT >= 24 && of.containsKey(MediaFormat.KEY_PCM_ENCODING)) {
                            pcmEncoding = of.getInteger(MediaFormat.KEY_PCM_ENCODING)
                        }
                    }
                    outIdx >= 0 -> {
                        val outBuf = codec.getOutputBuffer(outIdx)
                        if (outBuf != null && info.size > 0) {
                            outBuf.position(info.offset)
                            outBuf.limit(info.offset + info.size)
                            outBuf.order(ByteOrder.LITTLE_ENDIAN)
                            if (pcmEncoding == AudioFormat.ENCODING_PCM_FLOAT) {
                                val floats = outBuf.asFloatBuffer()
                                val nFrames = floats.remaining() / srcChannels
                                for (f in 0 until nFrames) {
                                    val s0 = (floats.get() * 32767f).roundToInt().coerceIn(-32768, 32767)
                                    if (outChannels == 1) {
                                        block[0][blockPos] = s0
                                    } else {
                                        val s1 = (floats.get() * 32767f).roundToInt().coerceIn(-32768, 32767)
                                        for (extra in 2 until srcChannels) floats.get()
                                        block[0][blockPos] = s0
                                        block[1][blockPos] = s1
                                    }
                                    blockPos++
                                    if (blockPos == FRAME_SAMPLES) flushBlock()
                                }
                            } else if (pcmEncoding == AudioFormat.ENCODING_PCM_8BIT) {
                                val nFrames = outBuf.remaining() / srcChannels
                                for (f in 0 until nFrames) {
                                    val s0 = (((outBuf.get().toInt() and 0xFF) - 128) shl 8)
                                    if (outChannels == 1) {
                                        block[0][blockPos] = s0
                                    } else {
                                        val s1 = (((outBuf.get().toInt() and 0xFF) - 128) shl 8)
                                        for (extra in 2 until srcChannels) outBuf.get()
                                        block[0][blockPos] = s0
                                        block[1][blockPos] = s1
                                    }
                                    blockPos++
                                    if (blockPos == FRAME_SAMPLES) flushBlock()
                                }
                            } else {
                                val shorts = outBuf.asShortBuffer()
                                val nFrames = shorts.remaining() / srcChannels
                                for (f in 0 until nFrames) {
                                    if (outChannels == 1) {
                                        block[0][blockPos] = shorts.get().toInt()
                                    } else {
                                        val l = shorts.get().toInt()
                                        val r = shorts.get().toInt()
                                        for (extra in 2 until srcChannels) shorts.get()
                                        block[0][blockPos] = l
                                        block[1][blockPos] = r
                                    }
                                    blockPos++
                                    if (blockPos == FRAME_SAMPLES) flushBlock()
                                }
                            }
                        }
                        codec.releaseOutputBuffer(outIdx, false)
                        if ((info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) {
                            outputDone = true
                        }
                    }
                }
            }

            flushBlock()
            // Standard CRI ADX EOF terminator frame (0x8001 + 16 zero bytes)
            val eof = ByteArray(FRAME_BYTES)
            eof[0] = 0x80.toByte()
            eof[1] = 0x01.toByte()
            outStream.write(eof)
            outStream.flush()
            outStream.close()
            outStream = null

            if (totalSamples <= 0L) {
                throw IllegalStateException("Falha ao decodificar o áudio (0 amostras).")
            }

            // Patch exact 64-byte big-endian CRI ADX v4 header with seamless full-track loop!
            val dataEndOffset = HEADER_SIZE + (totalSamples / FRAME_SAMPLES) * outChannels * FRAME_BYTES
            val hdr = buildHeader(
                channels = outChannels,
                sampleRate = sampleRate,
                totalSamples = totalSamples.toInt(),
                dataEndByte = dataEndOffset.toInt(),
            )
            RandomAccessFile(tmpFile, "rw").use { raf ->
                raf.seek(0)
                raf.write(hdr)
            }
            if (outFile.exists()) outFile.delete()
            if (!tmpFile.renameTo(outFile)) {
                tmpFile.copyTo(outFile, overwrite = true)
                tmpFile.delete()
            }
            onProgress(100)
        } catch (t: Throwable) {
            runCatching { outStream?.close() }
            tmpFile.delete()
            throw t
        } finally {
            runCatching { codec.stop() }
            runCatching { codec.release() }
        }
    }

    /** Exact CRI ADX predictor coefficients matching `port/src/gs/snd_adx.c:adx_coefs`. */
    private fun computeCoefs(sampleRate: Int): Pair<Int, Int> {
        val z = cos(2.0 * PI * HIGHPASS_HZ.toDouble() / sampleRate.toDouble())
        val a = sqrt(2.0) - z
        val b = sqrt(2.0) - 1.0
        val c = (a - sqrt((a + b) * (a - b))) / b
        val c1 = (c * 8192.0).toInt()
        val c2 = (c * c * -4096.0).toInt()
        return c1 to c2
    }

    /** Closed-loop 4-bit CRI ADX ADPCM block encoder (32 samples -> 18 bytes). */
    private fun encodeFrame(
        samples: IntArray,
        c1: Int,
        c2: Int,
        hist1: IntArray,
        hist2: IntArray,
        ch: Int,
        out: ByteArray,
    ) {
        // 1. Estimate peak prediction error to pick optimal scale (0..0x1FFF)
        var p1 = hist1[ch]
        var p2 = hist2[ch]
        var maxErr = 0
        for (i in 0 until FRAME_SAMPLES) {
            val pred = (c1 * p1 + c2 * p2) shr 12
            val err = abs(samples[i] - pred)
            if (err > maxErr) maxErr = err
            p2 = p1
            p1 = samples[i]
        }
        val step = ((maxErr + 6) / 7).coerceIn(1, 0x2000)
        val scale = (step - 1).coerceIn(0, 0x1FFF)
        out[0] = ((scale ushr 8) and 0xFF).toByte()
        out[1] = (scale and 0xFF).toByte()

        // 2. Closed-loop quantization: track exact reconstructed decoder history
        var h1 = hist1[ch]
        var h2 = hist2[ch]
        var outIdx = 2
        var i = 0
        while (i < FRAME_SAMPLES) {
            var byteVal = 0
            for (n in 0..1) {
                val pred = (c1 * h1 + c2 * h2) shr 12
                val diff = samples[i + n] - pred
                val q = (diff.toDouble() / step.toDouble()).roundToInt().coerceIn(-8, 7)
                var recon = q * step + pred
                if (recon > 32767) recon = 32767
                else if (recon < -32768) recon = -32768
                h2 = h1
                h1 = recon
                val nib = q and 0x0F
                byteVal = if (n == 0) (nib shl 4) else (byteVal or nib)
            }
            out[outIdx++] = byteVal.toByte()
            i += 2
        }
        hist1[ch] = h1
        hist2[ch] = h2
    }

    /** Builds a 64-byte big-endian CRI ADX v4 header with full-track seamless loop enabled. */
    private fun buildHeader(channels: Int, sampleRate: Int, totalSamples: Int, dataEndByte: Int): ByteArray {
        val h = ByteArray(HEADER_SIZE)
        fun u16(off: Int, v: Int) {
            h[off] = ((v ushr 8) and 0xFF).toByte()
            h[off + 1] = (v and 0xFF).toByte()
        }
        fun u32(off: Int, v: Int) {
            h[off] = ((v ushr 24) and 0xFF).toByte()
            h[off + 1] = ((v ushr 16) and 0xFF).toByte()
            h[off + 2] = ((v ushr 8) and 0xFF).toByte()
            h[off + 3] = (v and 0xFF).toByte()
        }
        u16(0x00, 0x8000)                // CRI ADX magic
        u16(0x02, HEADER_SIZE - 4)       // copyright offset (header size - 4 = 0x3C)
        h[0x04] = 3                      // encoding type 3 (standard ADX)
        h[0x05] = FRAME_BYTES.toByte()   // 18 bytes/frame
        h[0x06] = 4                      // 4-bit ADPCM
        h[0x07] = channels.toByte()      // 1 or 2 channels
        u32(0x08, sampleRate)            // sample rate (Hz)
        u32(0x0C, totalSamples)          // total samples
        u16(0x10, HIGHPASS_HZ)           // highpass cutoff = 500 Hz
        h[0x12] = 4                      // version 4
        h[0x13] = 0                      // flags = 0 (unencrypted)
        // Version 4 loop info block (enabled: loop full track seamlessly during battle!)
        u32(0x24, 1)                     // loop_enabled = 1
        u32(0x28, 0)                     // loop_start_sample = 0
        u32(0x2C, HEADER_SIZE)           // loop_start_byte = 0x40
        u32(0x30, totalSamples)          // loop_end_sample
        u32(0x34, dataEndByte)           // loop_end_byte
        val tag = "(c)CRI".toByteArray(Charsets.US_ASCII)
        System.arraycopy(tag, 0, h, HEADER_SIZE - 6, tag.size)
        return h
    }

    /**
     * Decodes any Android-supported audio (.ogg, .mp3, .m4a, .opus, .flac, .wav) via MediaExtractor + MediaCodec
     * and writes a clean 16-bit PCM RIFF WAV file for Creation Studio custom voices (compatible with BT3, BT4 & BTBR).
     */
    fun convertUriToWav(context: Context, uri: Uri, outFile: File) {
        val extractor = MediaExtractor()
        var codec: MediaCodec? = null
        try {
            extractor.setDataSource(context, uri, null)
            var trackIdx = -1
            var format: MediaFormat? = null
            for (i in 0 until extractor.trackCount) {
                val f = extractor.getTrackFormat(i)
                if (f.getString(MediaFormat.KEY_MIME).orEmpty().startsWith("audio/")) {
                    trackIdx = i
                    format = f
                    break
                }
            }
            if (trackIdx < 0 || format == null) throw IllegalArgumentException("No audio track found.")
            extractor.selectTrack(trackIdx)
            val mime = format.getString(MediaFormat.KEY_MIME)!!
            var sampleRate = format.getInteger(MediaFormat.KEY_SAMPLE_RATE)
            var channels = format.getInteger(MediaFormat.KEY_CHANNEL_COUNT).coerceIn(1, 2)
            codec = MediaCodec.createDecoderByType(mime).apply {
                configure(format, null, null, 0)
                start()
            }
            outFile.parentFile?.mkdirs()
            var dataBytes = 0L
            BufferedOutputStream(FileOutputStream(outFile), 32 * 1024).use { bos ->
                bos.write(ByteArray(44)) // placeholder WAV header
                val info = MediaCodec.BufferInfo()
                var inputDone = false
                var outputDone = false
                val maxBytes = 12L * 1024L * 1024L // cap at ~12 MB (~1 min stereo) for voice cues
                while (!outputDone && dataBytes < maxBytes) {
                    if (!inputDone) {
                        val inIdx = codec.dequeueInputBuffer(10_000)
                        if (inIdx >= 0) {
                            val inBuf = codec.getInputBuffer(inIdx)!!
                            val n = extractor.readSampleData(inBuf, 0)
                            if (n < 0) {
                                codec.queueInputBuffer(inIdx, 0, 0, 0, MediaCodec.BUFFER_FLAG_END_OF_STREAM)
                                inputDone = true
                            } else {
                                codec.queueInputBuffer(inIdx, 0, n, extractor.sampleTime, 0)
                                extractor.advance()
                            }
                        }
                    }
                    val outIdx = codec.dequeueOutputBuffer(info, 10_000)
                    when {
                        outIdx == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED -> {
                            val of = codec.outputFormat
                            if (of.containsKey(MediaFormat.KEY_SAMPLE_RATE)) sampleRate = of.getInteger(MediaFormat.KEY_SAMPLE_RATE)
                            if (of.containsKey(MediaFormat.KEY_CHANNEL_COUNT)) channels = of.getInteger(MediaFormat.KEY_CHANNEL_COUNT).coerceIn(1, 2)
                        }
                        outIdx >= 0 -> {
                            if (info.size > 0) {
                                val outBuf = codec.getOutputBuffer(outIdx)!!
                                outBuf.position(info.offset)
                                outBuf.limit(info.offset + info.size)
                                val chunk = ByteArray(info.size)
                                outBuf.get(chunk)
                                bos.write(chunk)
                                dataBytes += chunk.size
                            }
                            codec.releaseOutputBuffer(outIdx, false)
                            if ((info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0) outputDone = true
                        }
                    }
                }
                bos.flush()
            }
            // Write final 44-byte RIFF PCM WAV header
            RandomAccessFile(outFile, "rw").use { raf ->
                val hdr = ByteArray(44)
                val bb = java.nio.ByteBuffer.wrap(hdr).order(ByteOrder.LITTLE_ENDIAN)
                val byteRate = sampleRate * channels * 2
                val blockAlign = channels * 2
                bb.put("RIFF".toByteArray(Charsets.US_ASCII))
                bb.putInt((36L + dataBytes).toInt())
                bb.put("WAVE".toByteArray(Charsets.US_ASCII))
                bb.put("fmt ".toByteArray(Charsets.US_ASCII))
                bb.putInt(16)
                bb.putShort(1) // PCM
                bb.putShort(channels.toShort())
                bb.putInt(sampleRate)
                bb.putInt(byteRate)
                bb.putShort(blockAlign.toShort())
                bb.putShort(16)
                bb.put("data".toByteArray(Charsets.US_ASCII))
                bb.putInt(dataBytes.toInt())
                raf.seek(0)
                raf.write(hdr)
            }
        } finally {
            runCatching { codec?.stop() }
            runCatching { codec?.release() }
            runCatching { extractor.release() }
        }
    }
}

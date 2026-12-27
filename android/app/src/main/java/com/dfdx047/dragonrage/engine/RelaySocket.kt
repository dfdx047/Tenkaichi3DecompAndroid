package com.dfdx047.dragonrage.engine

import android.util.Log
import java.io.BufferedInputStream
import java.io.ByteArrayOutputStream
import java.io.InputStream
import java.io.OutputStream
import java.net.SocketTimeoutException
import java.net.URI
import java.security.SecureRandom
import java.util.Base64
import java.util.concurrent.ArrayBlockingQueue
import java.util.concurrent.ConcurrentLinkedQueue
import java.util.concurrent.TimeUnit
import javax.net.ssl.SSLSocket
import javax.net.ssl.SSLSocketFactory

/**
 * The Tag Team rooms' relay (port/src/gs/tag_link.c, port/tagnet-worker): one WebSocket to the room's relay at the
 * Tag Team Online service, for players who cannot reach each other directly. Binary messages only: what the engine
 * sends goes out as one message, what comes in waits in [inbox] until the engine reads it ([GameActivity.relayRecv]).
 * RFC 6455 client with lock-free single-writer outbox, proper fragmentation handling, clean Close (0x8) shutdown,
 * and TCP keepAlive + adaptive liveness probing.
 */
class RelaySocket private constructor(
    private val socket: SSLSocket,
    private val input: InputStream,
    private val output: OutputStream,
) {
    private class OutFrame(val opcode: Int, val payload: ByteArray, val closeAfter: Boolean = false)

    private val inbox = ConcurrentLinkedQueue<ByteArray>()
    private val random = SecureRandom()
    @Volatile var open = true
        private set
    @Volatile private var closingRequested = false
    @Volatile private var serverAnswersPings = false

    /** Single-writer command queue: game thread and reader thread enqueue frames without locking on the socket. */
    private val outbox = ArrayBlockingQueue<OutFrame>(OUTBOX)

    private val reader = Thread({ readLoop() }, "tag-relay").apply { isDaemon = true; start() }
    private val writer = Thread({ writeLoop() }, "tag-relay-out").apply { isDaemon = true; start() }

    /** Queued; with the line stuck the oldest gives way (tag_link.c sends again what is not acknowledged). */
    fun send(data: ByteArray): Boolean {
        if (!open || closingRequested) return false
        return enqueue(OutFrame(0x2, data))
    }

    private fun enqueue(frame: OutFrame): Boolean {
        if (!outbox.offer(frame)) {
            outbox.poll()
            return outbox.offer(frame)
        }
        return true
    }

    fun receive(): ByteArray? = inbox.poll()

    fun close() {
        if (closingRequested) {
            if (!open) runCatching { socket.close() }
            return
        }
        closingRequested = true
        if (open) {
            outbox.clear()
            outbox.offer(OutFrame(0x8, ByteArray(0), closeAfter = true))
            // Give the writer thread up to 150 ms to flush the RFC 6455 Close (0x8) frame cleanly.
            runCatching { writer.join(CLOSE_FLUSH_WAIT_MS) }
        }
        open = false
        writer.interrupt()
        reader.interrupt()
        runCatching { socket.close() }
    }

    /** Sole writer to [output]: sends queued data/pong/ping/close frames with zero lock contention with [reader]. */
    private fun writeLoop() {
        try {
            while (open) {
                val item = outbox.poll(KEEP_ALIVE_S, TimeUnit.SECONDS)
                if (item == null) {
                    if (!writeFrame(0x9, ByteArray(0))) break
                } else {
                    val sent = writeFrame(item.opcode, item.payload)
                    if (item.closeAfter || !sent) break
                }
            }
        } catch (_: InterruptedException) {
        }
        open = false
        runCatching { socket.close() }
    }

    /** Called exclusively from [writer] — no @Synchronized lock contention with [reader]. */
    private fun writeFrame(opcode: Int, data: ByteArray): Boolean {
        if (!open && opcode != 0x8) return false
        return try {
            val head = ByteArray(14)
            var n = 0
            head[n++] = (0x80 or opcode).toByte()
            when {
                data.size < 126 -> head[n++] = (0x80 or data.size).toByte()
                data.size < 65536 -> {
                    head[n++] = (0x80 or 126).toByte()
                    head[n++] = (data.size shr 8).toByte()
                    head[n++] = data.size.toByte()
                }
                else -> return false
            }
            val mask = ByteArray(4).also { random.nextBytes(it) }
            System.arraycopy(mask, 0, head, n, 4)
            n += 4
            val body = ByteArray(data.size) { (data[it].toInt() xor mask[it and 3].toInt()).toByte() }
            output.write(head, 0, n)
            if (body.isNotEmpty()) output.write(body)
            output.flush()
            true
        } catch (_: Exception) {
            open = false
            false
        }
    }

    private fun readFully(buf: ByteArray, len: Int) {
        var at = 0
        while (at < len) {
            val r = input.read(buf, at, len - at)
            if (r < 0) throw java.io.EOFException()
            at += r
        }
    }

    private fun readLoop() {
        val head = ByteArray(8)
        var frag: ByteArrayOutputStream? = null
        var silentWindows = 0
        try {
            while (open) {
                try {
                    readFully(head, 2)
                    silentWindows = 0
                } catch (_: SocketTimeoutException) {
                    if (!open || closingRequested) break
                    silentWindows++
                    // Probe liveness immediately with an async Ping frame via writer.
                    enqueue(OutFrame(0x9, ByteArray(0)))
                    // Only tear down an idle socket after 2 silent windows if this relay is known to answer pings;
                    // quiet direct-P2P rooms on relays that don't echo Pongs stay alive via TCP keepAlive + Ping write errors.
                    if (serverAnswersPings && silentWindows >= 2) {
                        Log.w("bt3", "tag relay: peer unresponsive after ${silentWindows * (READ_TIMEOUT_MS / 1000)}s")
                        break
                    }
                    continue
                }
                val fin = (head[0].toInt() and 0x80) != 0
                val opcode = head[0].toInt() and 0x0F
                var len = (head[1].toInt() and 0x7F).toLong()
                val masked = head[1].toInt() and 0x80 != 0
                if (len == 126L) {
                    readFully(head, 2)
                    len = ((head[0].toInt() and 0xFF) shl 8 or (head[1].toInt() and 0xFF)).toLong()
                } else if (len == 127L) {
                    readFully(head, 8)
                    len = 0
                    for (i in 0 until 8) len = len shl 8 or (head[i].toLong() and 0xFF)
                }
                if (len > (1 shl 20)) throw java.io.IOException("message too large")
                val mask = ByteArray(4)
                if (masked) readFully(mask, 4)
                val data = ByteArray(len.toInt())
                readFully(data, data.size)
                if (masked) for (i in data.indices) data[i] = (data[i].toInt() xor mask[i and 3].toInt()).toByte()
                when (opcode) {
                    0x1, 0x2 -> {
                        // RFC 6455: a new data frame supersedes any incomplete prior fragment so inbox can never wedge.
                        frag = null
                        if (fin) {
                            if (inbox.size < 4096) inbox.add(data)
                        } else {
                            frag = ByteArrayOutputStream(maxOf(data.size * 2, 256)).apply { write(data) }
                        }
                    }
                    0x0 -> {
                        val acc = frag
                        if (acc != null) {
                            if (acc.size() + data.size > (1 shl 20)) throw java.io.IOException("fragmented message too large")
                            acc.write(data)
                            if (fin) {
                                if (inbox.size < 4096) inbox.add(acc.toByteArray())
                                frag = null
                            }
                        }
                    }
                    0x9 -> {
                        // Ping from server: enqueue async Pong on writer so reader never blocks on socket I/O.
                        serverAnswersPings = true
                        enqueue(OutFrame(0xA, data))
                    }
                    0xA -> {
                        serverAnswersPings = true
                    }
                    0x8 -> {
                        open = false
                    }
                }
            }
        } catch (e: Exception) {
            if (open && !closingRequested) Log.w("bt3", "tag relay: closed: $e")
        }
        open = false
        runCatching { socket.close() }
    }

    companion object {
        private const val OUTBOX = 256
        private const val KEEP_ALIVE_S = 10L
        private const val READ_TIMEOUT_MS = 35_000
        private const val CLOSE_FLUSH_WAIT_MS = 150L

        /** Opens the WebSocket at [url] ("https://host/path?query"); null when it could not. Blocks for the handshake. */
        fun connect(url: String): RelaySocket? {
            var s: SSLSocket? = null
            return try {
                val u = URI(url)
                val port = if (u.port > 0) u.port else 443
                s = SSLSocketFactory.getDefault().createSocket() as SSLSocket
                s.connect(java.net.InetSocketAddress(u.host, port), 10_000)
                s.soTimeout = 15_000 // handshake + HTTP 101 response timeout
                s.tcpNoDelay = true
                s.keepAlive = true
                // the certificate must be this host's: the room's key travels in the address
                s.sslParameters = s.sslParameters.apply { endpointIdentificationAlgorithm = "HTTPS" }
                s.startHandshake()
                val out = s.outputStream
                val input = BufferedInputStream(s.inputStream)
                val key = Base64.getEncoder().encodeToString(ByteArray(16).also { SecureRandom().nextBytes(it) })
                val path = (u.rawPath ?: "/") + (u.rawQuery?.let { "?$it" } ?: "")
                out.write(("GET $path HTTP/1.1\r\nHost: ${u.host}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n" +
                    "Sec-WebSocket-Key: $key\r\nSec-WebSocket-Version: 13\r\nUser-Agent: DragonRage-Android\r\n\r\n").toByteArray())
                out.flush()
                val status = StringBuilder()
                var last4 = 0
                while (true) { // the answer's header, up to its empty line
                    val c = input.read()
                    if (c < 0) break
                    if (status.length < 4096) status.append(c.toChar())
                    last4 = (last4 shl 8) or c
                    if (last4 == 0x0D0A0D0A) break
                }
                if (!status.startsWith("HTTP/1.1 101")) {
                    Log.w("bt3", "tag relay: refused: ${status.lineSequence().firstOrNull()}")
                    runCatching { s.close() }
                    null
                } else {
                    s.soTimeout = READ_TIMEOUT_MS
                    RelaySocket(s, input, out)
                }
            } catch (e: Exception) {
                runCatching { s?.close() }
                Log.w("bt3", "tag relay: could not connect: $e")
                null
            }
        }
    }
}

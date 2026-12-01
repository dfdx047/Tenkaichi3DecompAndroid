package com.dfdx047.dragonrage.engine

import android.util.Log
import java.io.BufferedInputStream
import java.io.ByteArrayOutputStream
import java.io.InputStream
import java.io.OutputStream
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
 * A small client of its own (RFC 6455: the handshake, masked frames out, ping answered), as Android has none built in.
 */
class RelaySocket private constructor(private val socket: SSLSocket, private val input: InputStream, private val output: OutputStream) {
    private val inbox = ConcurrentLinkedQueue<ByteArray>()
    private val random = SecureRandom()
    @Volatile var open = true
        private set

    /** What goes out, sent by [writer]: the engine calls [send] from the game's own thread, which must never wait for the network. */
    private val outbox = ArrayBlockingQueue<ByteArray>(OUTBOX)
    private val closing = ByteArray(0)

    private val reader = Thread({ readLoop() }, "tag-relay").apply { isDaemon = true; start() }
    private val writer = Thread({ writeLoop() }, "tag-relay-out").apply { isDaemon = true; start() }

    /** Queued; with the line stuck the oldest gives way (tag_link.c sends again what is not acknowledged). */
    fun send(data: ByteArray): Boolean {
        if (!open) return false
        if (!outbox.offer(data)) {
            outbox.poll()
            outbox.offer(data)
        }
        return true
    }

    fun receive(): ByteArray? = inbox.poll()

    fun close() {
        if (!open) {
            runCatching { socket.close() }
            return
        }
        open = false
        outbox.clear()
        outbox.offer(closing)
        writer.interrupt()
        reader.interrupt()
        runCatching { socket.close() }
    }

    /** Also says something every [KEEP_ALIVE_S] seconds of silence: a phone's network drops an idle connection. */
    private fun writeLoop() {
        try {
            while (open) {
                val item = outbox.poll(KEEP_ALIVE_S, TimeUnit.SECONDS)
                when {
                    item == null -> frame(0x9, ByteArray(0))
                    item === closing -> { frame(0x8, ByteArray(0)); break }
                    else -> frame(0x2, item)
                }
            }
        } catch (e: InterruptedException) {
        }
        open = false
        runCatching { socket.close() }
    }

    @Synchronized
    private fun frame(opcode: Int, data: ByteArray): Boolean {
        if (!open) return false
        return try {
            val head = ByteArray(14)
            var n = 0
            head[n++] = (0x80 or opcode).toByte()
            when {
                data.size < 126 -> head[n++] = (0x80 or data.size).toByte()
                data.size < 65536 -> {
                    head[n++] = (0x80 or 126).toByte(); head[n++] = (data.size shr 8).toByte(); head[n++] = data.size.toByte()
                }
                else -> return false
            }
            val mask = ByteArray(4).also { random.nextBytes(it) }
            System.arraycopy(mask, 0, head, n, 4); n += 4
            val body = ByteArray(data.size) { (data[it].toInt() xor mask[it and 3].toInt()).toByte() }
            output.write(head, 0, n)
            output.write(body)
            output.flush()
            true
        } catch (e: Exception) {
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
        try {
            while (open) {
                readFully(head, 2)
                val fin = (head[0].toInt() and 0x80) != 0
                val opcode = head[0].toInt() and 0x0F
                var len = (head[1].toInt() and 0x7F).toLong()
                val masked = head[1].toInt() and 0x80 != 0
                if (len == 126L) { readFully(head, 2); len = ((head[0].toInt() and 0xFF) shl 8 or (head[1].toInt() and 0xFF)).toLong() }
                else if (len == 127L) { readFully(head, 8); len = 0; for (i in 0 until 8) len = len shl 8 or (head[i].toLong() and 0xFF) }
                if (len > (1 shl 20)) throw java.io.IOException("message too large")
                val mask = ByteArray(4)
                if (masked) readFully(mask, 4)
                val data = ByteArray(len.toInt())
                readFully(data, data.size)
                if (masked) for (i in data.indices) data[i] = (data[i].toInt() xor mask[i and 3].toInt()).toByte()
                when (opcode) {
                    0x2 -> {
                        if (fin && frag == null) {
                            if (inbox.size < 4096) inbox.add(data)
                        } else {
                            frag = ByteArrayOutputStream(data.size * 2).apply { write(data) }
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
                    0x9 -> frame(0xA, data) // ping: pong
                    0x8 -> { open = false }
                }
            }
        } catch (e: Exception) {
            if (open) Log.w("bt3", "tag relay: closed: $e")
        }
        open = false
        runCatching { socket.close() }
    }

    companion object {
        private const val OUTBOX = 256
        /* A ping every 10 s of silence and, once open, no read time limit at all (0), as before 1.0.0: the reader kept the
           handshake's 15 s, and with the players connected directly nothing came through the relay for 15 s, so it
           closed and was opened again 5 s later, about every 20 s all room long (146 times in 46 minutes of a 2026-11-08
           log; 3.2 a minute on a 2026-11-10 one, against none in ten logs of the builds without the limit), each time
           five seconds without the relay for anyone who needed it, and a match dropped after 10 s without inputs when a
           direct connection went quiet then. A connection that dies is still found: the ping's write fails. (60 s, the
           first fix, still closed it every minute unless the service answered the pings, which no log has shown.) */
        private const val KEEP_ALIVE_S = 10L
        private const val READ_TIMEOUT_MS = 0

        /** Opens the WebSocket at [url] ("https://host/path?query"); null when it could not. Blocks for the handshake. */
        fun connect(url: String): RelaySocket? {
            var s: SSLSocket? = null
            return try {
                val u = URI(url)
                val port = if (u.port > 0) u.port else 443
                s = SSLSocketFactory.getDefault().createSocket() as SSLSocket
                s.connect(java.net.InetSocketAddress(u.host, port), 10_000)
                s.soTimeout = 15_000 // (the handshake and the answer's header; then the reader's own)
                s.tcpNoDelay = true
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

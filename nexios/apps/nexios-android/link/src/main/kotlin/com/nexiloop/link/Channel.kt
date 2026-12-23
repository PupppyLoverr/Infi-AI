package com.nexiloop.link

import java.io.DataInputStream
import java.io.DataOutputStream
import java.io.IOException
import java.net.Socket
import java.security.MessageDigest
import java.security.SecureRandom

/** What a device shows in its pairing QR: where it listens, its long-term key and a one-time secret. */
class PairingCode(val host: String, val port: Int, val key: ByteArray, val secret: ByteArray, val name: String) {
    override fun toString() =
        "nexilink://$host:$port/?k=${key.hex()}&s=${secret.hex()}&n=${java.net.URLEncoder.encode(name, "UTF-8")}"

    companion object {
        fun parse(link: String): PairingCode? = try {
            val u = java.net.URI(link.trim())
            val q = u.rawQuery.split('&').associate { it.substringBefore('=') to it.substringAfter('=') }
            val key = hex(q.getValue("k")); val secret = hex(q.getValue("s"))
            if (u.scheme != "nexilink" || key.size != 32 || secret.size != 16 || u.port <= 0) null
            else PairingCode(u.host, u.port, key, secret, java.net.URLDecoder.decode(q["n"] ?: "Computer", "UTF-8"))
        } catch (e: Exception) { null }

        fun newSecret() = ByteArray(16).also { SecureRandom().nextBytes(it) }
    }
}

class LinkRefused(message: String) : IOException(message)

/**
 * An authenticated, encrypted connection. A frame is one kind byte and a body:
 * [JSON] bodies are UTF-8 JSON, [DATA] bodies are an 8-byte transfer id and a file chunk.
 */
class Channel private constructor(
    private val socket: Socket, private val out: DataOutputStream, private val input: DataInputStream,
    private val tx: CipherState, private val rx: CipherState,
    val peerKey: ByteArray, val peerName: String,
) {
    fun send(kind: Int, body: ByteArray) {
        val c = synchronized(tx) { tx.seal(byteArrayOf(kind.toByte()) + body) }
        synchronized(out) { out.writeInt(c.size); out.write(c); out.flush() }
    }

    fun send(json: String) = send(JSON, json.toByteArray())

    /** Blocks for the next frame; throws when the peer goes away or a frame fails authentication. */
    fun read(): Pair<Int, ByteArray> {
        val n = input.readInt()
        if (n < 17 || n > MAX_FRAME + 64) throw IOException("bad frame")
        val p = rx.open(ByteArray(n).also(input::readFully))
        return p[0].toInt() to p.copyOfRange(1, p.size)
    }

    fun close() = try { socket.close() } catch (e: IOException) {}

    companion object {
        const val JSON = 1
        const val DATA = 2
        const val MAX_FRAME = 256 * 1024
        const val CHUNK = 128 * 1024
        private val MAGIC = "NXL1".toByteArray()

        private fun DataOutputStream.block(b: ByteArray) { writeShort(b.size); write(b); flush() }
        private fun DataInputStream.block() = ByteArray(readUnsignedShort()).also(::readFully)
        private fun same(a: ByteArray, b: ByteArray) = MessageDigest.isEqual(a, b)

        /**
         * The phone's side. [expect] is the computer's key from the QR or from an earlier pairing;
         * anything else is refused. [secret] is sent (as a MAC over this handshake) only when pairing.
         */
        fun connect(socket: Socket, me: KeyPair, name: String, expect: ByteArray, secret: ByteArray?): Channel =
            try { connectOn(socket, me, name, expect, secret) } catch (e: Exception) { socket.close(); throw e }

        private fun connectOn(socket: Socket, me: KeyPair, name: String, expect: ByteArray, secret: ByteArray?): Channel {
            val out = DataOutputStream(socket.getOutputStream().buffered())
            val input = DataInputStream(socket.getInputStream().buffered())
            val hs = Handshake(true, me)
            out.write(MAGIC); out.block(hs.write1())
            val peerName = String(hs.read2(input.block()))
            if (!same(hs.remoteStatic, expect)) throw LinkRefused("This is not the computer you paired with")
            out.block(hs.write3 { h -> (if (secret != null) hmac(secret, h) else ByteArray(32)) + name.toByteArray() })
            val (tx, rx) = hs.split()
            val ch = Channel(socket, out, input, tx, rx, hs.remoteStatic, peerName)
            val (_, verdict) = ch.read()
            if (String(verdict) != "ok") { ch.close(); throw LinkRefused(String(verdict)) }
            return ch
        }

        /**
         * The computer's side. [trusted] says whether a key is already paired; [pairing] is the
         * secret currently shown in the QR, if any. A new key is accepted only with a valid MAC of it.
         * Returns the channel and whether this connection paired a new device.
         */
        fun accept(socket: Socket, me: KeyPair, name: String, trusted: (ByteArray) -> Boolean, pairing: () -> ByteArray?): Pair<Channel, Boolean> =
            try { acceptOn(socket, me, name, trusted, pairing) } catch (e: Exception) { socket.close(); throw e }

        private fun acceptOn(socket: Socket, me: KeyPair, name: String, trusted: (ByteArray) -> Boolean, pairing: () -> ByteArray?): Pair<Channel, Boolean> {
            val out = DataOutputStream(socket.getOutputStream().buffered())
            val input = DataInputStream(socket.getInputStream().buffered())
            if (!same(ByteArray(4).also(input::readFully), MAGIC)) throw IOException("not Nexi Link")
            val hs = Handshake(false, me)
            hs.read1(input.block())
            out.block(hs.write2(name.toByteArray()))
            val (payload, at) = hs.read3(input.block())
            val (tx, rx) = hs.split()
            val ch = Channel(socket, out, input, tx, rx, hs.remoteStatic, String(payload, 32, payload.size - 32))
            val known = trusted(hs.remoteStatic)
            val secret = pairing()
            val paired = !known && secret != null && same(hmac(secret, at), payload.copyOfRange(0, 32))
            if (!known && !paired) {
                ch.send(JSON, "This device is not paired".toByteArray()); ch.close()
                throw LinkRefused("unpaired device refused")
            }
            ch.send(JSON, "ok".toByteArray())
            return ch to paired
        }
    }
}

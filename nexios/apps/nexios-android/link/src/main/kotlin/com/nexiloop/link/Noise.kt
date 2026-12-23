package com.nexiloop.link

import java.security.KeyFactory
import java.security.KeyPairGenerator
import java.security.MessageDigest
import java.security.spec.PKCS8EncodedKeySpec
import java.security.spec.X509EncodedKeySpec
import javax.crypto.Cipher
import javax.crypto.KeyAgreement
import javax.crypto.Mac
import javax.crypto.spec.IvParameterSpec
import javax.crypto.spec.SecretKeySpec

/** Raw 32-byte X25519 keys, encoded the way the JDK and Android providers expect. */
class KeyPair(val secret: ByteArray, val public: ByteArray) {
    companion object {
        private val pubHead = hex("302a300506032b656e032100")
        private val secHead = hex("302e020100300506032b656e04220420")
        private fun name() = try { KeyFactory.getInstance("X25519"); "X25519" } catch (e: Exception) { "XDH" }

        fun generate(): KeyPair {
            val kp = KeyPairGenerator.getInstance(name()).generateKeyPair()
            return KeyPair(kp.private.encoded.takeLast(32).toByteArray(), kp.public.encoded.takeLast(32).toByteArray())
        }

        fun dh(secret: ByteArray, public: ByteArray): ByteArray {
            val kf = KeyFactory.getInstance(name())
            val ka = KeyAgreement.getInstance(name())
            ka.init(kf.generatePrivate(PKCS8EncodedKeySpec(secHead + secret)))
            ka.doPhase(kf.generatePublic(X509EncodedKeySpec(pubHead + public)), true)
            return ka.generateSecret()
        }
    }
}

fun hex(s: String) = ByteArray(s.length / 2) { s.substring(it * 2, it * 2 + 2).toInt(16).toByte() }
fun ByteArray.hex() = joinToString("") { "%02x".format(it) }

internal fun hmac(key: ByteArray, data: ByteArray): ByteArray =
    Mac.getInstance("HmacSHA256").run { init(SecretKeySpec(key, "HmacSHA256")); doFinal(data) }

private fun hkdf(ck: ByteArray, ikm: ByteArray): Pair<ByteArray, ByteArray> {
    val prk = hmac(ck, ikm)
    val a = hmac(prk, byteArrayOf(1))
    return a to hmac(prk, a + byteArrayOf(2))
}

/** ChaCha20-Poly1305 with a counter nonce; one per direction. */
class CipherState(private val key: ByteArray) {
    private var n = 0L

    private fun run(mode: Int, ad: ByteArray, data: ByteArray): ByteArray {
        val nonce = ByteArray(12)
        for (i in 0 until 8) nonce[4 + i] = (n ushr (8 * i)).toByte()
        n++
        val c = Cipher.getInstance("ChaCha20-Poly1305")
        c.init(mode, SecretKeySpec(key, "ChaCha20"), IvParameterSpec(nonce))
        c.updateAAD(ad)
        return c.doFinal(data)
    }

    fun seal(data: ByteArray, ad: ByteArray = ByteArray(0)) = run(Cipher.ENCRYPT_MODE, ad, data)
    fun open(data: ByteArray, ad: ByteArray = ByteArray(0)) = run(Cipher.DECRYPT_MODE, ad, data)
}

/**
 * Noise_XX_25519_ChaChaPoly_SHA256. Both sides prove their long-term key, and neither key
 * crosses the network in the clear. The caller decides whether the peer's key is trusted.
 */
class Handshake(private val initiator: Boolean, private val static: KeyPair) {
    private var h: ByteArray
    private var ck: ByteArray
    private var k: CipherState? = null
    private val e = KeyPair.generate()
    private var re = ByteArray(0)
    var remoteStatic = ByteArray(0); private set

    init {
        val name = "Noise_XX_25519_ChaChaPoly_SHA256".toByteArray()
        h = name; ck = name
        mixHash("NexiLink/1".toByteArray())
    }

    /** Transcript hash; binds anything signed with it to this one handshake. */
    val hash get() = h.copyOf()

    private fun mixHash(d: ByteArray) { h = MessageDigest.getInstance("SHA-256").digest(h + d) }
    private fun mixKey(ikm: ByteArray) { val (a, b) = hkdf(ck, ikm); ck = a; k = CipherState(b) }
    private fun seal(p: ByteArray): ByteArray { val c = k?.seal(p, h) ?: p; mixHash(c); return c }
    private fun open(c: ByteArray): ByteArray { val p = k?.open(c, h) ?: c; mixHash(c); return p }

    /** -> e */
    fun write1(): ByteArray { mixHash(e.public); return e.public + seal(ByteArray(0)) }
    fun read1(m: ByteArray) { re = m.copyOfRange(0, 32); mixHash(re); open(m.copyOfRange(32, m.size)) }

    /** <- e, ee, s, es */
    fun write2(payload: ByteArray): ByteArray {
        mixHash(e.public)
        mixKey(KeyPair.dh(e.secret, re))
        val s = seal(static.public)
        mixKey(KeyPair.dh(static.secret, re))
        return e.public + s + seal(payload)
    }

    fun read2(m: ByteArray): ByteArray {
        re = m.copyOfRange(0, 32); mixHash(re)
        mixKey(KeyPair.dh(e.secret, re))
        remoteStatic = open(m.copyOfRange(32, 80))
        mixKey(KeyPair.dh(e.secret, remoteStatic))
        return open(m.copyOfRange(80, m.size))
    }

    /** -> s, se. [payload] is built from the transcript hash at the point the payload is sealed. */
    fun write3(payload: (ByteArray) -> ByteArray): ByteArray {
        val s = seal(static.public)
        mixKey(KeyPair.dh(static.secret, re))
        return s + seal(payload(hash))
    }

    /** Returns the payload and the transcript hash it was sealed under. */
    fun read3(m: ByteArray): Pair<ByteArray, ByteArray> {
        remoteStatic = open(m.copyOfRange(0, 48))
        mixKey(KeyPair.dh(e.secret, remoteStatic))
        val at = hash
        return open(m.copyOfRange(48, m.size)) to at
    }

    /** Transport keys as (send, receive) for this side. */
    fun split(): Pair<CipherState, CipherState> {
        val (a, b) = hkdf(ck, ByteArray(0))
        return if (initiator) CipherState(a) to CipherState(b) else CipherState(b) to CipherState(a)
    }
}

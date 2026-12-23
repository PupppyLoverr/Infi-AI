package com.nexiloop.link

import java.net.ServerSocket
import java.net.Socket
import kotlin.concurrent.thread
import org.junit.Assert.*
import org.junit.Test

class ChannelTest {
    private val pc = KeyPair.generate()
    private val phone = KeyPair.generate()

    private fun pair(trusted: Boolean, shown: ByteArray?, sent: ByteArray?, expect: ByteArray = pc.public): Triple<Channel?, Channel?, Boolean> {
        val server = ServerSocket(0)
        var s: Channel? = null; var paired = false
        val t = thread { try { Channel.accept(server.accept(), pc, "PC", { trusted }, { shown }).let { s = it.first; paired = it.second } } catch (e: Exception) {} }
        val c = try { Channel.connect(Socket("127.0.0.1", server.localPort), phone, "Phone", expect, sent) } catch (e: Exception) { null }
        t.join(); server.close()
        return Triple(c, s, paired)
    }

    @Test fun pairsWithSecretAndTalks() {
        val secret = PairingCode.newSecret()
        val (c, s, paired) = pair(false, secret, secret)
        assertTrue(paired)
        assertEquals("PC", c!!.peerName); assertEquals("Phone", s!!.peerName)
        assertArrayEquals(phone.public, s.peerKey)
        c.send("{\"t\":\"hi\"}")
        assertEquals("{\"t\":\"hi\"}", String(s.read().second))
        val big = ByteArray(Channel.CHUNK) { it.toByte() }
        s.send(Channel.DATA, big)
        val (kind, body) = c.read()
        assertEquals(Channel.DATA, kind); assertArrayEquals(big, body)
    }

    @Test fun refusesWrongSecret() { assertNull(pair(false, PairingCode.newSecret(), PairingCode.newSecret()).first) }
    @Test fun refusesUnknownDeviceWhenNotPairing() { assertNull(pair(false, null, null).first) }
    @Test fun knownDeviceReconnectsWithoutSecret() { val (c, _, paired) = pair(true, null, null); assertNotNull(c); assertFalse(paired) }
    @Test fun phoneRefusesImpostorComputer() { assertNull(pair(true, null, null, KeyPair.generate().public).first) }

    @Test fun tamperedFrameIsRejected() {
        val a = CipherState(ByteArray(32) { 1 }); val b = CipherState(ByteArray(32) { 1 })
        val c = a.seal("x".toByteArray()); c[0] = (c[0] + 1).toByte()
        try { b.open(c); fail() } catch (e: Exception) {}
    }

    @Test fun pairingCodeRoundTrips() {
        val p = PairingCode("192.168.1.4", 4747, pc.public, PairingCode.newSecret(), "My PC")
        val q = PairingCode.parse(p.toString())!!
        assertEquals("192.168.1.4", q.host); assertEquals(4747, q.port); assertEquals("My PC", q.name)
        assertArrayEquals(p.key, q.key); assertArrayEquals(p.secret, q.secret)
        assertNull(PairingCode.parse("http://x")); assertNull(PairingCode.parse("nexilink://h:1/?k=00&s=00"))
    }
}

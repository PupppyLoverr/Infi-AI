package com.nexiloop.link

import java.io.File
import java.net.ServerSocket
import java.net.Socket
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread
import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test

class PeerTest {
    private fun tmp(n: String) = File(System.getProperty("java.io.tmpdir"), "nxl-$n-${System.nanoTime()}").also { it.mkdirs() }

    private class L : PeerListener {
        val msgs = ArrayList<JSONObject>(); val done = ArrayList<Transfer>()
        var latch = CountDownLatch(1)
        override fun onMessage(m: JSONObject) { msgs += m; latch.countDown() }
        override fun onTransfer(t: Transfer) { if (t.ok != null) { done += t; latch.countDown() } }
    }

    private fun link(aRoot: File, aIn: File, bRoot: File, bIn: File, la: L, lb: L): Pair<Peer, Peer> {
        val pc = KeyPair.generate(); val ph = KeyPair.generate(); val secret = PairingCode.newSecret()
        val server = ServerSocket(0)
        var s: Channel? = null
        val t = thread { s = Channel.accept(server.accept(), pc, "PC", { false }, { secret }).first }
        val c = Channel.connect(Socket("127.0.0.1", server.localPort), ph, "Phone", pc.public, secret)
        t.join(); server.close()
        return Peer(c, aRoot, aIn, la).also { it.start() } to Peer(s!!, bRoot, bIn, lb).also { it.start() }
    }

    @Test fun browsesFetchesAndPushes() {
        val pcRoot = tmp("pcroot"); val pcIn = tmp("pcin"); val phRoot = tmp("phroot"); val phIn = tmp("phin")
        File(pcRoot, "docs").mkdirs()
        val data = ByteArray(400_000) { (it * 7).toByte() }
        File(pcRoot, "docs/report.bin").writeBytes(data)
        File(pcRoot.parentFile, "nxl-secret.txt").writeText("no")
        val lp = L(); val lc = L()
        val (phone, pc) = link(phRoot, phIn, pcRoot, pcIn, lp, lc)

        var got: List<RemoteEntry>? = null; val l1 = CountDownLatch(1)
        phone.list("docs") { e, _ -> got = e; l1.countDown() }
        assertTrue(l1.await(5, TimeUnit.SECONDS))
        assertEquals(listOf("report.bin"), got!!.map { it.name }); assertEquals(400_000L, got!![0].size)

        var err = ""; val l2 = CountDownLatch(1)
        phone.list("../") { e, x -> assertNull(e); err = x; l2.countDown() }
        assertTrue(l2.await(5, TimeUnit.SECONDS)); assertTrue(err.isNotEmpty())

        val dest = File(phIn, "report.bin")
        phone.fetch("docs/report.bin", dest)
        assertTrue(lp.latch.await(5, TimeUnit.SECONDS))
        assertEquals(true, lp.done[0].ok); assertArrayEquals(data, dest.readBytes())

        lp.latch = CountDownLatch(1)
        phone.fetch("../nxl-secret.txt", File(phIn, "x"))
        assertTrue(lp.latch.await(5, TimeUnit.SECONDS)); assertEquals(false, lp.done[1].ok)

        val pic = File(phRoot, "pic.jpg").also { it.writeBytes(data) }
        File(pcIn, "pic.jpg").writeText("already here")
        lc.latch = CountDownLatch(1)
        phone.sendFile(pic)
        assertTrue(lc.latch.await(5, TimeUnit.SECONDS))
        assertArrayEquals(data, File(pcIn, "pic (1).jpg").readBytes())

        lc.latch = CountDownLatch(1)
        phone.send(JSONObject().put("t", "clip").put("text", "hello"))
        assertTrue(lc.latch.await(5, TimeUnit.SECONDS)); assertEquals("hello", lc.msgs[0].getString("text"))
        phone.close(); pc.close()
    }
}

package com.nexiloop.linkd

import com.google.zxing.BarcodeFormat
import com.google.zxing.qrcode.QRCodeWriter
import com.nexiloop.link.Channel
import com.nexiloop.link.KeyPair
import com.nexiloop.link.PairingCode
import com.nexiloop.link.Peer
import com.nexiloop.link.PeerListener
import com.nexiloop.link.Transfer
import com.nexiloop.link.hex
import java.io.File
import java.net.Inet4Address
import java.net.NetworkInterface
import java.net.ServerSocket
import java.nio.file.Files
import java.nio.file.attribute.PosixFilePermissions
import org.json.JSONObject

/**
 * Nexi Link for the computer: the reference peer a NexiOS phone pairs with. It keeps the computer's
 * identity and paired phones in ~/.config/nexilink, listens on the local network, and is driven by
 * typed commands (see `help`). Solyra's shell talks to the same protocol.
 */
private val home = File(System.getProperty("user.home"))
private val dir = File(System.getenv("NEXILINK_HOME") ?: "$home/.config/nexilink")
private val share = File(System.getenv("NEXILINK_SHARE") ?: home.path)
private val inbox = File(System.getenv("NEXILINK_INBOX") ?: "$home/Downloads/Nexi Link")
private val port = (System.getenv("NEXILINK_PORT") ?: "4747").toInt()
private val name = System.getenv("NEXILINK_NAME") ?: (runCatching { java.net.InetAddress.getLocalHost().hostName }.getOrNull() ?: "Solyra")

private lateinit var me: KeyPair
private val paired = HashMap<String, String>()
@Volatile private var secret: ByteArray? = null
@Volatile private var peer: Peer? = null
private val notifs = LinkedHashMap<String, JSONObject>()
@Volatile private var lastClip = ""

private fun say(s: String) { println(s); System.out.flush() }

private fun secure(f: File) = runCatching { Files.setPosixFilePermissions(f.toPath(), PosixFilePermissions.fromString(if (f.isDirectory) "rwx------" else "rw-------")) }

private fun load() {
    dir.mkdirs(); secure(dir)
    val k = File(dir, "identity")
    if (!k.exists()) { val kp = KeyPair.generate(); k.writeText(kp.secret.hex() + "\n" + kp.public.hex()); secure(k) }
    me = k.readLines().let { KeyPair(hex(it[0]), hex(it[1])) }
    val p = File(dir, "paired.json")
    if (p.exists()) JSONObject(p.readText()).let { o -> o.keys().forEach { paired[it] = o.getString(it) } }
}

private fun savePaired() { File(dir, "paired.json").also { it.writeText(JSONObject(paired as Map<*, *>).toString(1)); secure(it) } }

private fun address(): String = System.getenv("NEXILINK_HOST") ?: NetworkInterface.getNetworkInterfaces().toList()
    .filter { it.isUp && !it.isLoopback }.flatMap { it.inetAddresses.toList() }
    .firstOrNull { it is Inet4Address && it.isSiteLocalAddress }?.hostAddress ?: "127.0.0.1"

private fun showPairing() {
    secret = PairingCode.newSecret()
    val link = PairingCode(address(), port, me.public, secret!!, name).toString()
    val m = QRCodeWriter().encode(link, BarcodeFormat.QR_CODE, 0, 0)
    val sb = StringBuilder()
    for (y in 0 until m.height step 2) {
        for (x in 0 until m.width) {
            val a = m.get(x, y); val b = y + 1 < m.height && m.get(x, y + 1)
            sb.append(if (a && b) '█' else if (a) '▀' else if (b) '▄' else ' ')
        }
        sb.append('\n')
    }
    say(sb.toString())
    say("Scan with the phone: Settings > Nexi Link > Pair. Valid for one pairing.\n$link")
    runCatching {
        val s = 8; val img = java.awt.image.BufferedImage(m.width * s, m.height * s, java.awt.image.BufferedImage.TYPE_INT_RGB)
        for (y in 0 until img.height) for (x in 0 until img.width) img.setRGB(x, y, if (m.get(x / s, y / s)) 0 else 0xFFFFFF)
        javax.imageio.ImageIO.write(img, "png", File(dir, "pair.png"))
    }
}

private fun tool(vararg c: String) = c.firstOrNull { cmd -> System.getenv("PATH").orEmpty().split(':').any { File(it, cmd).canExecute() } }

private fun run(input: String?, vararg cmd: String): String? = runCatching {
    val p = ProcessBuilder(*cmd).redirectErrorStream(true).start()
    if (input != null) p.outputStream.use { it.write(input.toByteArray()) } else p.outputStream.close()
    val out = p.inputStream.readBytes().decodeToString()
    if (p.waitFor() == 0) out else null
}.getOrNull()

private fun setClipboard(text: String) {
    lastClip = text
    when (tool("wl-copy", "xclip")) { "wl-copy" -> run(text, "wl-copy"); "xclip" -> run(text, "xclip", "-selection", "clipboard", "-i") }
}

private fun readClipboard(): String? = when (tool("wl-paste", "xclip")) {
    "wl-paste" -> run(null, "wl-paste", "--no-newline"); "xclip" -> run(null, "xclip", "-selection", "clipboard", "-o"); else -> null
}

private val listener = object : PeerListener {
    override fun onMessage(m: JSONObject) {
        when (m.optString("t")) {
            "clip" -> { setClipboard(m.getString("text")); say("[clipboard] ${m.getString("text")}") }
            "unpair" -> peer?.let { p -> paired.remove(p.channel.peerKey.hex())?.let { savePaired(); say("[link] $it forgot this computer") }; p.close() }
            "notif" -> {
                notifs[m.getString("key")] = m
                say("[notification] ${m.optString("app")}: ${m.optString("title")} - ${m.optString("text")}" + if (m.optBoolean("reply")) "  (can reply)" else "")
                tool("notify-send")?.let { run(null, it, "-a", m.optString("app"), m.optString("title"), m.optString("text")) }
            }
            "notif_gone" -> if (notifs.remove(m.getString("key")) != null) say("[notification gone] ${m.getString("key")}")
            "island" -> say("[phone island] ${m.optString("title")} ${m.optString("text")}".trimEnd() + (if (m.optInt("progress", -1) >= 0) " ${m.optInt("progress")}%" else "") + (if (m.has("chrono")) " (timer)" else ""))
            "island_gone" -> say("[phone island gone] ${m.optString("id")}")
            "approval_result" -> say("[approval] ${m.getString("id")}: ${if (m.getBoolean("ok")) "APPROVED" else "DENIED"}")
            "hello" -> say("[phone] ${m.optString("name")} (${m.optString("model")}), battery ${m.optInt("battery")}%")
        }
    }

    override fun onTransfer(t: Transfer) {
        val what = if (t.incoming) "received" else "sent"
        when (t.ok) {
            true -> say("[file] $what ${t.name} (${t.size} bytes)" + if (t.incoming) " -> ${t.file}" else "")
            false -> say("[file] ${t.name} failed")
            null -> {}
        }
    }

    override fun onClosed() { peer = null; say("[link] phone disconnected") }
}

private fun serve() {
    val server = ServerSocket(port)
    say("Nexi Link on ${address()}:$port as \"$name\"; ${paired.size} paired device(s). Type help.")
    while (true) {
        val s = server.accept()
        Thread {
            try {
                s.soTimeout = 10_000
                val (ch, fresh) = Channel.accept(s, me, name, { paired.containsKey(it.hex()) }, { secret })
                s.soTimeout = 0
                if (fresh) { secret = null; paired[ch.peerKey.hex()] = ch.peerName; savePaired(); say("[link] paired with ${ch.peerName}") }
                peer?.close()
                peer = Peer(ch, share, inbox, listener).also { it.start() }
                say("[link] ${ch.peerName} connected")
            } catch (e: Exception) {
                say("[link] refused a connection: ${e.message}")
                runCatching { s.close() }
            }
        }.start()
    }
}

private fun command(line: String) {
    val cmd = line.substringBefore(' '); val arg = line.substringAfter(' ', "").trim()
    val p = peer
    if (cmd !in setOf("help", "pair", "devices", "unpair", "") && p == null) return say("No phone connected.")
    when (cmd) {
        "" -> {}
        "pair" -> showPairing()
        "devices" -> paired.forEach { (k, n) -> say("$n  ${k.take(16)}") }
        "unpair" -> { paired.clear(); savePaired(); peer?.close(); say("Forgot all phones.") }
        "island" -> {
            // island <id> <0-100|done> <title> [| text]
            val (id, state, rest) = arg.split(' ', limit = 3).let { Triple(it[0], it.getOrElse(1) { "done" }, it.getOrElse(2) { "" }) }
            if (state == "done") p!!.send(JSONObject().put("t", "island_gone").put("id", id))
            else p!!.send(JSONObject().put("t", "island").put("id", id).put("progress", state.toIntOrNull() ?: -1)
                .put("title", rest.substringBefore('|').trim()).put("text", rest.substringAfter('|', "").trim()))
        }
        "ask" -> {
            // ask <agent> | <action> | <detail>
            val parts = arg.split('|').map { it.trim() }
            val id = "a" + System.currentTimeMillis()
            p!!.send(JSONObject().put("t", "approval").put("id", id).put("agent", parts[0]).put("action", parts.getOrElse(1) { "" }).put("detail", parts.getOrElse(2) { "" }))
            say("[approval] $id sent")
        }
        "clip" -> { lastClip = arg; p!!.send(JSONObject().put("t", "clip").put("text", arg)) }
        "notifs" -> notifs.values.forEach { say("${it.getString("key")}  ${it.optString("app")}: ${it.optString("title")} - ${it.optString("text")}") }
        "dismiss" -> p!!.send(JSONObject().put("t", "notif_dismiss").put("key", arg))
        "reply" -> p!!.send(JSONObject().put("t", "notif_reply").put("key", arg.substringBefore(' ')).put("text", arg.substringAfter(' ')))
        "ls" -> p!!.list(arg) { e, err -> if (e == null) say("ls: $err") else e.forEach { say((if (it.dir) "d " else "- ") + it.name + if (it.dir) "/" else "  ${it.size}") } }
        "get" -> p!!.fetch(arg, Peer.free(inbox, File(arg).name))
        "send" -> File(arg).let { if (it.isFile) p!!.sendFile(it) else say("No such file.") }
        else -> say("pair | devices | unpair | island <id> <0-100|done> <title> [| text] | ask <agent> | <action> | <detail> | clip <text> | notifs | dismiss <key> | reply <key> <text> | ls <path> | get <path> | send <file>")
    }
}

fun main() {
    load()
    Thread(::serve).start()
    // Copy on the computer, paste on the phone.
    if (tool("wl-paste", "xclip") != null) Thread {
        while (true) {
            Thread.sleep(1000)
            val c = readClipboard() ?: continue
            if (c.isNotEmpty() && c != lastClip && c.length < 100_000) { lastClip = c; peer?.send(JSONObject().put("t", "clip").put("text", c)) }
        }
    }.apply { isDaemon = true }.start()
    while (true) { val line = readLine() ?: break; runCatching { command(line.trim()) }.onFailure { say("error: ${it.message}") } }
    // Input closed (running as a service): keep serving.
    Thread.currentThread().join()
}

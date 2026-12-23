package com.nexiloop.nexios.sys

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.RemoteInput
import android.content.BroadcastReceiver
import android.content.ClipData
import android.content.ClipDescription
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.Bundle
import android.os.Environment
import android.os.Handler
import android.os.Looper
import android.service.notification.StatusBarNotification
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.link.Channel
import com.nexiloop.link.KeyPair
import com.nexiloop.link.LinkRefused
import com.nexiloop.link.PairingCode
import com.nexiloop.link.Peer
import com.nexiloop.link.PeerListener
import com.nexiloop.link.Transfer
import com.nexiloop.link.hex
import com.nexiloop.nexios.R
import com.nexiloop.nexios.apps.ai.Ai
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Prefs
import java.io.File
import java.net.InetSocketAddress
import java.net.Socket
import java.util.concurrent.Executors
import org.json.JSONObject

/**
 * Nexi Link: the phone's encrypted connection to the paired computer on the local network.
 * It carries island activity both ways, approval requests from desktop agents, the clipboard,
 * the phone's notifications and files.
 */
object Link {
    class Approval(val id: String, val agent: String, val action: String, val detail: String)

    private const val CHANNEL = "link_approvals"
    private const val DENY = "com.nexiloop.nexios.LINK_DENY"
    private lateinit var ctx: Context
    private val main = Handler(Looper.getMainLooper())
    private val io = Executors.newSingleThreadExecutor()
    private val clipboard by lazy { ctx.getSystemService(ClipboardManager::class.java) }
    private val nm by lazy { ctx.getSystemService(NotificationManager::class.java) }

    var connected by mutableStateOf(false); private set
    var peerName by mutableStateOf(""); private set
    val approvals = mutableStateListOf<Approval>()
    val transfers = mutableStateListOf<Transfer>()
    /** Bumped whenever a transfer moves, so screens showing progress redraw. */
    var tick by mutableStateOf(0); private set
    @Volatile var peer: Peer? = null; private set
    @Volatile private var loop: Thread? = null
    private var remoteClip: String? = null
    private val sentIsland = HashMap<String, String>()
    private val sentNotifs = HashSet<String>()

    val paired get() = Prefs.string("link_peer", "").isNotEmpty()
    val host get() = Prefs.string("link_host", "")
    val shareClipboard get() = Prefs.bool("link_clip", true)
    val shareNotifications get() = Prefs.bool("link_notifs", true)
    val shareIsland get() = Prefs.bool("link_island", true)
    val inbox: File get() = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), "Nexi Link")

    private fun identity(): KeyPair {
        val stored = Ai.open(Prefs.string("link_id", ""))
        if (stored.length == 129) return KeyPair(hex(stored.substring(0, 64)), hex(stored.substring(65)))
        return KeyPair.generate().also { Prefs.set("link_id", Ai.seal(it.secret.hex() + ":" + it.public.hex())) }
    }

    private val myName get() = android.provider.Settings.Global.getString(ctx.contentResolver, "device_name") ?: android.os.Build.MODEL

    fun start(context: Context) {
        ctx = context.applicationContext
        peerName = Prefs.string("link_name", "")
        loadRecent()
        nm.createNotificationChannel(NotificationChannel(CHANNEL, "Computer approvals", NotificationManager.IMPORTANCE_HIGH))
        ctx.registerReceiver(object : BroadcastReceiver() {
            override fun onReceive(c: Context, i: Intent) = answer(i.getStringExtra("id").orEmpty(), false)
        }, IntentFilter(DENY), Context.RECEIVER_NOT_EXPORTED)
        clipboard.addPrimaryClipChangedListener {
            val clip = Hidden.tryOr(null) { clipboard.primaryClip } ?: return@addPrimaryClipChangedListener
            val text = clip.getItemAt(0)?.text?.toString().orEmpty()
            val sensitive = clip.description.extras?.getBoolean(ClipDescription.EXTRA_IS_SENSITIVE) == true
            if (sensitive || text.isEmpty() || text == remoteClip || text.length > 100_000 || !shareClipboard) return@addPrimaryClipChangedListener
            send(JSONObject().put("t", "clip").put("text", text))
        }
        main.post(islandSync)
        wake()
    }

    /** Pairs with the computer whose QR was scanned. Returns an error to show, or null. */
    fun pair(code: PairingCode): String? = try {
        val s = Socket().apply { connect(InetSocketAddress(code.host, code.port), 5000); soTimeout = 8000 }
        val ch = Channel.connect(s, identity(), myName, code.key, code.secret)
        s.soTimeout = 0
        Prefs.set("link_peer", code.key.hex()); Prefs.set("link_host", "${code.host}:${code.port}"); Prefs.set("link_name", ch.peerName)
        loop?.interrupt(); peer?.close()
        adopt(ch)
        wake()
        null
    } catch (e: LinkRefused) { e.message } catch (e: Exception) { "Couldn't reach the computer. Check both are on the same network." }

    fun forget() {
        listOf("link_peer", "link_host", "link_name").forEach { Prefs.set(it, "") }
        recent.clear(); Prefs.set("link_recent", "[]")
        loop?.interrupt()
        peer?.let { p -> io.execute { Hidden.tryOr(Unit) { p.send(JSONObject().put("t", "unpair")) }; p.close() } }
        main.post { peerName = "" }
    }

    /** Keeps a connection to the paired computer up, retrying quietly while it is out of reach. */
    private fun wake() {
        if (!paired || loop?.isAlive == true) return
        loop = Thread({
            var wait = 3000L
            try {
                while (paired) {
                    if (peer?.open != true) {
                        try {
                            val (h, p) = host.substringBeforeLast(':') to host.substringAfterLast(':').toInt()
                            val s = Socket().apply { connect(InetSocketAddress(h, p), 4000); soTimeout = 8000 }
                            val ch = Channel.connect(s, identity(), myName, hex(Prefs.string("link_peer", "")), null)
                            s.soTimeout = 0
                            adopt(ch); wait = 3000L
                        } catch (e: InterruptedException) { throw e } catch (e: Exception) { wait = (wait * 2).coerceAtMost(30_000L) }
                    }
                    Thread.sleep(wait)
                }
            } catch (e: InterruptedException) {}
        }, "nexi-link-connect").also { it.isDaemon = true; it.start() }
    }

    private fun adopt(ch: Channel) {
        val p = Peer(ch, Environment.getExternalStorageDirectory(), inbox, listener)
        peer = p
        p.start()
        main.post {
            connected = true; peerName = ch.peerName; sentIsland.clear(); sentNotifs.clear()
            Island.flash(IslandItem("link", IslandKind.Event, Icons.Laptop, ch.peerName, "Connected"), 2200)
            send(JSONObject().put("t", "hello").put("name", myName).put("model", android.os.Build.MODEL).put("battery", Sys.batteryLevel))
            if (shareNotifications) NotifStore.items.forEach(::notifPosted)
        }
    }

    fun send(m: JSONObject) { val p = peer ?: return; if (p.open) io.execute { p.send(m) } }

    /** Lists a folder on the computer; [then] runs on the main thread with the entries or an error. */
    fun list(path: String, then: (List<com.nexiloop.link.RemoteEntry>?, String) -> Unit) {
        val p = peer?.takeIf { it.open } ?: return then(null, "The computer isn't connected")
        io.execute { p.list(path) { list, e -> main.post { then(list, e) } } }
    }

    /** Saves a file from the computer into Downloads, Nexi Link. */
    fun fetch(path: String) {
        val p = peer?.takeIf { it.open } ?: return
        io.execute { p.fetch(path, Peer.free(inbox.apply { mkdirs() }, File(path).name)) }
    }

    fun sendFile(f: File) { peer?.takeIf { it.open }?.sendFile(f) }

    // ---- Notifications ------------------------------------------------------------------------

    private fun mirrored(sbn: StatusBarNotification) = sbn.isClearable && sbn.notification.channelId != CHANNEL &&
        sbn.notification.flags and Notification.FLAG_GROUP_SUMMARY == 0

    fun notifPosted(sbn: StatusBarNotification) {
        if (!connected || !shareNotifications) return
        // A notification that turns ongoing (a paused timer resuming) leaves the computer's list.
        if (!mirrored(sbn)) { if (sentNotifs.remove(sbn.key)) send(JSONObject().put("t", "notif_gone").put("key", sbn.key)); return }
        val x = sbn.notification.extras
        val title = x.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
        val text = x.getCharSequence(Notification.EXTRA_TEXT)?.toString().orEmpty()
        if (title.isEmpty() && text.isEmpty()) return
        val app = Hidden.tryOr(sbn.packageName) { ctx.packageManager.getApplicationLabel(ctx.packageManager.getApplicationInfo(sbn.packageName, 0)).toString() }
        sentNotifs += sbn.key
        send(JSONObject().put("t", "notif").put("key", sbn.key).put("app", app).put("title", title).put("text", text)
            .put("time", sbn.postTime).put("reply", replyAction(sbn) != null))
    }

    fun notifRemoved(sbn: StatusBarNotification) {
        if (sentNotifs.remove(sbn.key) && connected) send(JSONObject().put("t", "notif_gone").put("key", sbn.key))
    }

    private fun replyAction(sbn: StatusBarNotification) =
        sbn.notification.actions?.firstOrNull { a -> a.remoteInputs?.any { it.allowFreeFormInput } == true }

    private fun reply(key: String, text: String) {
        val sbn = NotifStore.items.firstOrNull { it.key == key } ?: return
        val action = replyAction(sbn) ?: return
        val fill = Intent()
        val results = Bundle()
        action.remoteInputs.forEach { results.putCharSequence(it.resultKey, text) }
        RemoteInput.addResultsToIntent(action.remoteInputs, fill, results)
        Hidden.tryOr(Unit) { action.actionIntent.send(ctx, 0, fill) }
    }

    // ---- Island -------------------------------------------------------------------------------

    /** Sends the phone's own live activities to the computer whenever they change. */
    private val islandSync = object : Runnable {
        override fun run() {
            main.postDelayed(this, 1000)
            if (!connected) return
            val now = if (!shareIsland) emptyMap() else Island.items
                .filter { !it.transient && it.kind != IslandKind.Desktop && it.kind != IslandKind.Shelf && !it.id.startsWith("link:") }
                .associate { i ->
                    i.id to JSONObject().put("t", "island").put("id", i.id).put("kind", i.kind.name).put("title", i.title).put("text", i.text)
                        .put("progress", i.progress?.let { (it * 100).toInt() } ?: -1)
                        .apply { i.chronoBase?.let { put("chrono", it).put("down", i.countDown) } }.toString()
                }
            now.forEach { (id, json) -> if (sentIsland[id] != json) { sentIsland[id] = json; send(JSONObject(json)) } }
            sentIsland.keys.filter { it !in now }.forEach { sentIsland.remove(it); send(JSONObject().put("t", "island_gone").put("id", it)) }
        }
    }

    // ---- Approvals ----------------------------------------------------------------------------

    private fun ask(a: Approval) {
        approvals += a
        val flags = PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT
        val approve = PendingIntent.getActivity(ctx, a.id.hashCode(),
            Intent(ctx, LinkApproveActivity::class.java).putExtra("id", a.id).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK), flags)
        val deny = PendingIntent.getBroadcast(ctx, a.id.hashCode(), Intent(DENY).setPackage(ctx.packageName).putExtra("id", a.id), flags)
        val icon = android.graphics.drawable.Icon.createWithResource(ctx, R.drawable.ic_stat_link)
        nm.notify(a.id, 1, Notification.Builder(ctx, CHANNEL)
            .setSmallIcon(icon).setContentTitle(a.action)
            .setContentText("${a.agent} on $peerName" + if (a.detail.isEmpty()) "" else "\n${a.detail}").setSubText(peerName)
            .setCategory(Notification.CATEGORY_STATUS).setContentIntent(approve).setAutoCancel(false)
            .addAction(Notification.Action.Builder(icon, "Deny", deny).build())
            .addAction(Notification.Action.Builder(icon, "Approve", approve).addExtras(android.os.Bundle().apply { putBoolean("nexi.primary", true) }).build())
            .build())
    }

    fun approval(id: String) = approvals.firstOrNull { it.id == id }

    /** What recently crossed between the two, newest first, for the Nexi Link page. */
    class Recent(val kind: String, val title: String, val sub: String, val time: Long)
    val recent = mutableStateListOf<Recent>()

    private fun note(kind: String, title: String, sub: String) {
        recent.add(0, Recent(kind, title.take(120), sub, System.currentTimeMillis()))
        while (recent.size > 12) recent.removeAt(recent.lastIndex)
        Prefs.set("link_recent", org.json.JSONArray(recent.map { JSONObject().put("k", it.kind).put("t", it.title).put("s", it.sub).put("at", it.time) }).toString())
    }

    private fun loadRecent() = Hidden.tryOr(Unit) {
        val a = org.json.JSONArray(Prefs.string("link_recent", "[]"))
        recent.clear()
        for (i in 0 until a.length()) a.getJSONObject(i).let { recent += Recent(it.getString("k"), it.getString("t"), it.getString("s"), it.getLong("at")) }
    }

    fun sendClipboard(): Boolean {
        val text = clipboard.primaryClip?.takeIf { it.itemCount > 0 }?.getItemAt(0)?.coerceToText(ctx)?.toString().orEmpty()
        if (text.isEmpty() || !connected) return false
        send(JSONObject().put("t", "clip").put("text", text))
        note("clip", text, "Sent to $peerName")
        return true
    }

    fun answer(id: String, ok: Boolean) {
        approvals.firstOrNull { it.id == id }?.let { note(if (ok) "ok" else "no", it.action, if (ok) "Approved for ${it.agent}" else "Denied for ${it.agent}") }
        if (!approvals.removeAll { it.id == id }) return
        nm.cancel(id, 1)
        send(JSONObject().put("t", "approval_result").put("id", id).put("ok", ok))
    }

    // ---- Incoming -----------------------------------------------------------------------------

    private val listener = object : PeerListener {
        override fun onMessage(m: JSONObject) = main.post { handle(m) }.let {}

        override fun onTransfer(t: Transfer) = main.post {
            val id = "link:x:${t.id}"
            if (t.ok == null) {
                if (transfers.none { it.id == t.id }) transfers += t
                Island.put(IslandItem(id, IslandKind.Transfer, if (t.incoming) Icons.Download else Icons.Upload, t.name,
                    if (t.incoming) "From $peerName" else "To $peerName", progress = t.progress))
            } else {
                val first = transfers.removeAll { it.id == t.id }
                Island.remove(id)
                val f = t.file
                if (t.ok == true && t.incoming && f != null) android.media.MediaScannerConnection.scanFile(ctx, arrayOf(f.path), null, null)
                if (t.ok == true && first) note(if (t.incoming) "in" else "out", t.name, if (t.incoming) "Received from $peerName" else "Sent to $peerName")
                Island.flash(IslandItem(id, IslandKind.Event, if (t.ok == true) Icons.Check else Icons.Close, t.name,
                    if (t.ok != true) "Couldn't transfer" else if (t.incoming) "Saved to Downloads" else "Sent to $peerName"), 2600)
            }
            tick++
        }.let {}

        override fun onClosed() = main.post {
            if (peer?.open == true) return@post
            connected = false
            Island.items.filter { it.id.startsWith("link:") }.forEach { Island.remove(it.id) }
            approvals.toList().forEach { nm.cancel(it.id, 1) }
            approvals.clear(); transfers.clear()
        }.let {}
    }

    private fun handle(m: JSONObject) {
        when (m.optString("t")) {
            "clip" -> if (shareClipboard) {
                val text = m.getString("text")
                remoteClip = text
                clipboard.setPrimaryClip(ClipData.newPlainText("Nexi Link", text))
                note("clip", text, "Copied on $peerName")
                main.postDelayed({ Island.flash(IslandItem("link-clip", IslandKind.Event, Icons.Copy, "Copied on $peerName", "Ready to paste"), 2200) }, 200)
            }
            "island" -> if (shareIsland) {
                val p = m.optInt("progress", -1)
                Island.put(IslandItem("link:" + m.getString("id"), IslandKind.Desktop, Icons.Laptop, m.optString("title"),
                    m.optString("text").ifEmpty { peerName }, short = if (p >= 0) "$p%" else "", progress = if (p >= 0) p / 100f else null))
            }
            "island_gone" -> Island.remove("link:" + m.getString("id"))
            "approval" -> ask(Approval(m.getString("id"), m.optString("agent", "An agent"), m.optString("action", "continue"), m.optString("detail")))
            "notif_dismiss" -> Hidden.tryOr(Unit) { NotifService.instance?.cancelNotification(m.getString("key")) }
            "notif_reply" -> reply(m.getString("key"), m.getString("text"))
        }
    }
}

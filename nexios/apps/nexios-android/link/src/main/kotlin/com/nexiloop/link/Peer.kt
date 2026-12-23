package com.nexiloop.link

import java.io.File
import java.io.IOException
import java.io.OutputStream
import java.nio.ByteBuffer
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicLong
import org.json.JSONArray
import org.json.JSONObject

class Transfer(val id: Long, val name: String, val size: Long, val incoming: Boolean) {
    @Volatile var done = 0L
    @Volatile var file: File? = null
    /** null while running, then whether it finished cleanly. */
    @Volatile var ok: Boolean? = null
    internal var out: OutputStream? = null
    val progress get() = if (size > 0) (done.toFloat() / size).coerceIn(0f, 1f) else 0f
}

class RemoteEntry(val name: String, val dir: Boolean, val size: Long, val time: Long)

interface PeerListener {
    /** Any message the file layer does not handle itself. */
    fun onMessage(m: JSONObject)
    fun onTransfer(t: Transfer) {}
    fun onClosed() {}
}

/**
 * One paired device on an open [Channel]: runs the read loop, and does file sending, receiving
 * and browsing for both sides. [root] is the folder the other device may browse; [inbox] is where
 * files it sends are saved.
 */
class Peer(val channel: Channel, private val root: File, private val inbox: File, private val listener: PeerListener) {
    private val ids = AtomicLong(System.nanoTime())
    private val transfers = ConcurrentHashMap<Long, Transfer>()
    private val waiting = ConcurrentHashMap<Long, (JSONObject) -> Unit>()
    private val wanted = ConcurrentHashMap<Long, File>()
    private val sender = Executors.newSingleThreadExecutor()
    @Volatile var open = true; private set

    fun start() = Thread({
        try {
            while (true) {
                val (kind, body) = channel.read()
                if (kind == Channel.DATA) chunk(body) else handle(JSONObject(String(body)))
            }
        } catch (e: Exception) {
        } finally {
            close()
        }
    }, "nexi-link").start()

    fun close() {
        if (!open) return
        open = false
        channel.close(); sender.shutdownNow()
        transfers.values.forEach { t -> if (t.ok == null) finish(t, false) }
        listener.onClosed()
    }

    fun send(m: JSONObject) { try { channel.send(m.toString()) } catch (e: IOException) { close() } }

    /** Lists a folder on the other device. Paths are relative to what it shares. */
    fun list(path: String, then: (List<RemoteEntry>?, String) -> Unit) {
        val rid = ids.incrementAndGet()
        waiting[rid] = { r ->
            val a = r.optJSONArray("entries")
            then(a?.let { (0 until it.length()).map { i -> it.getJSONObject(i).run { RemoteEntry(getString("name"), getBoolean("dir"), getLong("size"), getLong("time")) } } }, r.optString("error"))
        }
        send(JSONObject().put("t", "ls").put("rid", rid).put("path", path))
    }

    /** Asks the other device for one of its files; it arrives as an incoming transfer saved to [into]. */
    fun fetch(path: String, into: File) {
        val rid = ids.incrementAndGet()
        wanted[rid] = into
        send(JSONObject().put("t", "get").put("rid", rid).put("path", path))
    }

    fun sendFile(f: File, rid: Long = 0): Transfer {
        val t = Transfer(ids.incrementAndGet(), f.name, f.length(), false).also { it.file = f }
        transfers[t.id] = t
        sender.execute {
            try {
                send(JSONObject().put("t", "file").put("xid", t.id).put("rid", rid).put("name", t.name).put("size", t.size))
                listener.onTransfer(t)
                val buf = ByteArray(Channel.CHUNK)
                val head = ByteBuffer.allocate(8).putLong(t.id).array()
                var last = 0L
                f.inputStream().use { s ->
                    while (true) {
                        val n = s.read(buf)
                        if (n < 0) break
                        channel.send(Channel.DATA, head + buf.copyOf(n))
                        t.done += n
                        if (t.done - last > t.size / 50) { last = t.done; listener.onTransfer(t) }
                    }
                }
                send(JSONObject().put("t", "file_end").put("xid", t.id).put("ok", true))
                finish(t, true)
            } catch (e: Exception) {
                try { channel.send(JSONObject().put("t", "file_end").put("xid", t.id).put("ok", false).toString()) } catch (x: Exception) {}
                finish(t, false)
            }
        }
        return t
    }

    private fun finish(t: Transfer, ok: Boolean) {
        transfers.remove(t.id)
        try { t.out?.close() } catch (e: IOException) {}
        if (!ok && t.incoming) t.file?.delete()
        t.ok = ok
        listener.onTransfer(t)
    }

    private fun chunk(body: ByteArray) {
        val t = transfers[ByteBuffer.wrap(body, 0, 8).long] ?: return
        t.out?.write(body, 8, body.size - 8)
        val before = t.done
        t.done += body.size - 8
        if (t.size <= 0 || before * 50 / t.size != t.done * 50 / t.size) listener.onTransfer(t)
    }

    /** The shared file for a path from the other device, or null when it points outside [root]. */
    private fun shared(path: String): File? {
        val base = root.canonicalFile
        val f = File(base, path).canonicalFile
        return if (f == base || f.path.startsWith(base.path + File.separator)) f else null
    }

    private fun handle(m: JSONObject) {
        when (m.optString("t")) {
            "ls" -> {
                val r = JSONObject().put("t", "ls_result").put("rid", m.getLong("rid"))
                val list = shared(m.optString("path"))?.takeIf { it.isDirectory }?.listFiles()
                if (list == null) r.put("error", "Can't open this folder") else r.put("entries", JSONArray().also { a ->
                    list.filter { !it.name.startsWith(".") }.sortedWith(compareBy({ !it.isDirectory }, { it.name.lowercase() })).forEach {
                        a.put(JSONObject().put("name", it.name).put("dir", it.isDirectory).put("size", if (it.isFile) it.length() else 0).put("time", it.lastModified()))
                    }
                })
                send(r)
            }
            "ls_result" -> waiting.remove(m.getLong("rid"))?.invoke(m)
            "get" -> {
                val f = shared(m.optString("path"))?.takeIf { it.isFile && it.canRead() }
                if (f != null) sendFile(f, m.getLong("rid"))
                else send(JSONObject().put("t", "get_failed").put("rid", m.getLong("rid")))
            }
            "get_failed" -> wanted.remove(m.getLong("rid"))?.let { f ->
                listener.onTransfer(Transfer(0, f.name, 0, true).also { it.ok = false })
            }
            "file" -> {
                // The name is only ever used as a leaf: a sender can't choose where the file lands.
                val name = File(m.getString("name")).name.ifBlank { "file" }
                val dest = wanted.remove(m.optLong("rid")) ?: free(inbox, name)
                dest.parentFile?.mkdirs()
                val t = Transfer(m.getLong("xid"), name, m.optLong("size"), true)
                t.file = dest; t.out = dest.outputStream().buffered()
                transfers[t.id] = t
                listener.onTransfer(t)
            }
            "file_end" -> transfers[m.getLong("xid")]?.let { finish(it, m.optBoolean("ok")) }
            else -> listener.onMessage(m)
        }
    }

    companion object {
        /** A name in [dir] that doesn't overwrite anything: "a.txt", then "a (1).txt". */
        fun free(dir: File, name: String): File {
            var f = File(dir, name); var n = 1
            while (f.exists()) f = File(dir, name.substringBeforeLast('.', name) + " (${n++})" + if ('.' in name) "." + name.substringAfterLast('.') else "")
            return f
        }
    }
}

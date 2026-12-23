package com.nexiloop.nexios.apps.space

import android.app.assist.AssistContent
import android.app.assist.AssistStructure
import android.content.Context
import android.graphics.Bitmap
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.NexiApp
import com.nexiloop.nexios.sys.Hidden
import com.nexiloop.nexios.sys.Island
import com.nexiloop.nexios.sys.IslandItem
import com.nexiloop.nexios.sys.IslandKind
import com.nexiloop.nexios.sys.Tasks
import com.nexiloop.nexios.ui.Icons
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.util.concurrent.Executors

enum class SpaceKind(val label: String) { Screen("Screens"), Link("Links"), Note("Notes"), Voice("Voice") }

/** What a saved item is about, worked out from its text. */
enum class SpaceTopic(val label: String) { People("People"), Places("Places"), Dates("Dates") }

data class SpaceItem(
    val id: Long,
    val kind: SpaceKind,
    val title: String,
    val text: String = "",
    val url: String = "",
    val app: String = "",
    val image: String = "",
    val audio: String = "",
    val seconds: Int = 0,
    val topics: Set<SpaceTopic> = emptySet(),
    val time: Long = System.currentTimeMillis(),
)

/** Nexi Space: everything the user has saved from the screen, from other apps, or by voice. */
object Space {
    var all by mutableStateOf<List<SpaceItem>>(emptyList()); private set
    private var loaded = false
    private val io = Executors.newSingleThreadExecutor()
    private val main = Handler(Looper.getMainLooper())
    private val ctx: Context get() = NexiApp.instance
    val dir: File get() = File(ctx.filesDir, "space").apply { mkdirs() }
    private val index get() = File(dir, "items.json")

    fun load() {
        if (loaded) return
        loaded = true
        all = Hidden.tryOr(emptyList()) {
            if (!index.exists()) return@tryOr emptyList()
            val a = JSONArray(index.readText())
            (0 until a.length()).map { i ->
                val o = a.getJSONObject(i)
                SpaceItem(
                    o.getLong("id"), SpaceKind.valueOf(o.getString("kind")), o.optString("title"), o.optString("text"),
                    o.optString("url"), o.optString("app"), o.optString("image"), o.optString("audio"), o.optInt("seconds"),
                    o.optString("topics").split(',').mapNotNull { t -> SpaceTopic.entries.firstOrNull { it.name == t } }.toSet(),
                    o.getLong("time"),
                )
            }
        }
    }

    private fun save() {
        val snapshot = all
        io.execute {
            val a = JSONArray()
            snapshot.forEach {
                a.put(
                    JSONObject().put("id", it.id).put("kind", it.kind.name).put("title", it.title).put("text", it.text)
                        .put("url", it.url).put("app", it.app).put("image", it.image).put("audio", it.audio)
                        .put("seconds", it.seconds).put("topics", it.topics.joinToString(",") { t -> t.name }).put("time", it.time),
                )
            }
            val tmp = File(dir, "items.json.tmp")
            tmp.writeText(a.toString())
            tmp.renameTo(index)
        }
    }

    fun add(item: SpaceItem) {
        load()
        all = listOf(item.copy(topics = topics(item.title + "\n" + item.text))) + all
        save()
    }

    fun delete(item: SpaceItem) {
        all = all.filter { it.id != item.id }
        save()
        io.execute { listOf(item.image, item.audio).filter { it.isNotEmpty() }.forEach { File(dir, it).delete() } }
    }

    fun newId(): Long = maxOf(System.currentTimeMillis(), (all.maxOfOrNull { it.id } ?: 0) + 1)

    private val phone = Regex("""(?<![\w.])\+?\d[\d\s().-]{7,}\d(?![\w.])""")
    private val email = Regex("""[\w.+-]+@[\w-]+\.[\w.-]+""")
    private val street = Regex(
        """\b\d{1,5}\s+(?:[A-Z][\w'.-]*\s+){1,4}(?:Street|St|Road|Rd|Avenue|Ave|Boulevard|Blvd|Lane|Ln|Drive|Dr|Way|Place|Pl|Court|Ct|Square|Sq|Parade|Highway|Hwy)\b\.?""",
    )
    private val date = Regex(
        """\b(?:\d{1,2}\s+(?:Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec)[a-z]*|(?:Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec)[a-z]*\s+\d{1,2}|\d{1,2}[/.-]\d{1,2}[/.-]\d{2,4}|(?:Mon|Tues?|Wed(?:nes)?|Thu(?:rs)?|Fri|Sat(?:ur)?|Sun)(?:day)?\s+(?:at\s+)?\d{1,2}(?::\d{2})?\s*(?:am|pm)?|tomorrow|tonight|\d{1,2}:\d{2}\s*(?:am|pm))\b""",
        RegexOption.IGNORE_CASE,
    )
    private val link = Regex("""https?://[^\s<>"']+""")

    fun topics(text: String): Set<SpaceTopic> = buildSet {
        if (phone.containsMatchIn(text) || email.containsMatchIn(text)) add(SpaceTopic.People)
        if (street.containsMatchIn(text)) add(SpaceTopic.Places)
        if (date.containsMatchIn(text)) add(SpaceTopic.Dates)
    }

    /** The things in a saved text that can be acted on: (label, value, intent uri). */
    fun actions(text: String): List<Triple<String, String, String>> = buildList {
        link.findAll(text).take(3).forEach { add(Triple("Open link", it.value, it.value)) }
        phone.findAll(text).take(2).forEach { add(Triple("Call", it.value.trim(), "tel:" + it.value.filter { c -> c.isDigit() || c == '+' })) }
        email.findAll(text).take(2).forEach { add(Triple("Email", it.value, "mailto:" + it.value)) }
        street.findAll(text).take(2).forEach { add(Triple("Open in maps", it.value, "geo:0,0?q=" + android.net.Uri.encode(it.value))) }
    }.distinctBy { it.second }

    fun firstLink(text: String): String = link.find(text)?.value.orEmpty()

    // ---- Capturing the screen --------------------------------------------------------------

    /** Saves what the app in front is showing: its picture, its text and, for a web page, its address. */
    fun captureScreen(ctx: Context) {
        val id = Tasks.front(ctx)
        if (id < 0) {
            Island.flash(IslandItem("space", IslandKind.Event, Icons.Layers, "Open an app to save its screen"))
            return
        }
        val entry = Tasks.recent(ctx).firstOrNull { it.id == id }
        io.execute {
            val shot = Tasks.captureNow(id)
            val read = readScreen(id)
            val item = newId()
            val image = shot?.let { bmp ->
                Hidden.tryOr("") {
                    val soft = bmp.copy(Bitmap.Config.ARGB_8888, false)
                    File(dir, "$item.jpg").outputStream().use { soft.compress(Bitmap.CompressFormat.JPEG, 88, it) }
                    "$item.jpg"
                }
            }.orEmpty()
            if (image.isEmpty() && read.text.isBlank()) {
                main.post { Island.flash(IslandItem("space", IslandKind.Event, Icons.Layers, "Couldn't save this screen")) }
                return@execute
            }
            val title = read.title.ifBlank { entry?.label ?: "Screen" }
            main.post {
                add(SpaceItem(item, if (read.url.isNotEmpty()) SpaceKind.Link else SpaceKind.Screen, title, read.text, read.url, entry?.label.orEmpty(), image))
                Island.flash(IslandItem("space", IslandKind.Event, Icons.Layers, "Saved to Nexi Space", title), 3000)
            }
        }
    }

    /** Reads the text of the app in front and hands it over on the main thread (title, text). */
    fun readFront(ctx: Context, then: (String, String) -> Unit) {
        val id = Tasks.front(ctx)
        val label = Tasks.recent(ctx).firstOrNull { it.id == id }?.label.orEmpty()
        if (id < 0) { then("", ""); return }
        io.execute {
            val r = readScreen(id)
            main.post { then(label.ifEmpty { r.title }, r.text) }
        }
    }

    private class Read(val title: String = "", val text: String = "", val url: String = "")

    /** Asks the app in front for the text it is showing, the way an assistant would. */
    private fun readScreen(taskId: Int): Read {
        val lock = Object()
        var result: Bundle? = null
        var done = false
        val receiver = object : android.app.IAssistDataReceiver.Stub() {
            override fun onHandleAssistData(resultData: Bundle?) {
                synchronized(lock) { result = resultData; done = true; lock.notifyAll() }
            }
            override fun onHandleAssistScreenshot(screenshot: Bitmap?) = Unit
        }
        val asked = Hidden.tryOr(false) {
            val atm = Class.forName("android.app.ActivityTaskManager").getMethod("getService").invoke(null)
            val m = atm.javaClass.methods.first { it.name == "requestAssistDataForTask" }
            val args: Array<Any?> = when (m.parameterTypes.size) {
                5 -> arrayOf(receiver, taskId, ctx.packageName, null, true)
                4 -> arrayOf(receiver, taskId, ctx.packageName, null)
                else -> arrayOf(receiver, taskId, ctx.packageName)
            }
            m.invoke(atm, *args) as? Boolean ?: true
        }
        if (!asked) return Read()
        synchronized(lock) { if (!done) lock.wait(2500) }
        val b = result ?: return Read()
        return Hidden.tryOr(Read()) {
            b.classLoader = AssistStructure::class.java.classLoader
            val content = b.getParcelable("content", AssistContent::class.java)
            val structure = b.getParcelable("structure", AssistStructure::class.java)
            val lines = ArrayList<String>()
            var title = ""
            var web = content?.webUri?.toString().orEmpty()
            if (structure != null) {
                for (i in 0 until structure.windowNodeCount) {
                    val w = structure.getWindowNodeAt(i)
                    if (title.isEmpty()) title = w.title?.toString().orEmpty().substringAfterLast('/').substringAfterLast('.')
                    walk(w.rootViewNode, lines) { if (web.isEmpty()) web = it }
                }
            }
            val text = lines.distinct().joinToString("\n").take(6000)
            val heading = lines.firstOrNull { it.length in 3..60 }.orEmpty()
            Read(heading.ifEmpty { title }, text, web)
        }
    }

    private fun walk(n: AssistStructure.ViewNode?, out: MutableList<String>, onWeb: (String) -> Unit) {
        if (n == null || n.visibility != android.view.View.VISIBLE) return
        n.webDomain?.takeIf { it.isNotBlank() }?.let { onWeb((n.webScheme ?: "https") + "://" + it) }
        val t = n.text?.toString()?.trim().orEmpty().ifEmpty { n.contentDescription?.toString()?.trim().orEmpty() }
        if (t.isNotEmpty() && out.size < 400) out.add(t)
        for (i in 0 until n.childCount) walk(n.getChildAt(i), out, onWeb)
    }
}

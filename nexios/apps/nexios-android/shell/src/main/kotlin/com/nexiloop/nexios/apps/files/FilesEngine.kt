package com.nexiloop.nexios.apps.files

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.content.Context
import android.content.Intent
import android.media.MediaScannerConnection
import android.os.Environment
import android.os.Handler
import android.os.Looper
import android.os.StatFs
import android.webkit.MimeTypeMap
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.FileProvider
import com.nexiloop.nexios.NexiApp
import com.nexiloop.nexios.R
import java.io.File
import java.io.IOException
import java.util.concurrent.Executors

enum class Category(val label: String, val exts: Set<String>) {
    Images("Images", setOf("jpg", "jpeg", "png", "gif", "webp", "heic", "heif", "bmp", "avif", "svg")),
    Videos("Videos", setOf("mp4", "mkv", "webm", "mov", "avi", "3gp", "m4v")),
    Audio("Audio", setOf("mp3", "m4a", "aac", "flac", "ogg", "opus", "wav", "mid", "amr")),
    Documents("Documents", setOf("pdf", "txt", "md", "doc", "docx", "xls", "xlsx", "ppt", "pptx", "odt", "ods", "odp", "csv", "rtf", "epub", "json", "xml", "html")),
    Archives("Archives", setOf("zip", "rar", "7z", "tar", "gz", "xz", "bz2", "zst")),
    Apps("Apps", setOf("apk", "apks", "xapk")),
}

/** File operations for the Files app. Long work runs off the main thread and reports through [job]. */
object FilesEngine {
    class Job(val title: String, val done: Int, val total: Int, val frac: Float)

    var job by mutableStateOf<Job?>(null); private set
    var message by mutableStateOf(""); private set
    /** Bumped whenever the file tree changed, so listings reload. */
    var revision by mutableStateOf(0); private set
    var clip by mutableStateOf<List<File>>(emptyList()); private set
    var clipIsMove by mutableStateOf(false); private set

    val root: File get() = Environment.getExternalStorageDirectory()
    private val ctx: Context get() = NexiApp.instance
    private val main = Handler(Looper.getMainLooper())
    private val io = Executors.newSingleThreadExecutor()
    private const val CHANNEL = "files"
    private const val NOTIF_ID = 4200

    fun categoryOf(f: File): Category? = f.extension.lowercase().let { e -> Category.entries.firstOrNull { e in it.exts } }

    fun mime(f: File): String =
        MimeTypeMap.getSingleton().getMimeTypeFromExtension(f.extension.lowercase()) ?: "application/octet-stream"

    fun uri(f: File) = FileProvider.getUriForFile(ctx, "com.nexiloop.nexios.files", f)

    fun storage(): Pair<Long, Long> {
        val s = StatFs(root.path)
        return (s.totalBytes - s.availableBytes) to s.totalBytes
    }

    fun list(dir: File, hidden: Boolean): List<File> =
        dir.listFiles()?.filter { hidden || !it.name.startsWith(".") }.orEmpty()

    /** Every file under [dir] matching [test], newest first. Stops at [limit] so huge trees stay responsive. */
    fun walk(dir: File, limit: Int = 4000, test: (File) -> Boolean): List<File> {
        val out = ArrayList<File>()
        val stack = ArrayDeque<File>().apply { add(dir) }
        while (stack.isNotEmpty() && out.size < limit) {
            val d = stack.removeLast()
            d.listFiles()?.forEach { f ->
                if (f.name.startsWith(".")) return@forEach
                if (f.isDirectory) { if (!(d == root && f.name == "Android")) stack.add(f) } else if (test(f)) out += f
            }
        }
        return out.sortedByDescending { it.lastModified() }
    }

    fun size(f: File): Long = if (f.isDirectory) f.walkBottomUp().filter { it.isFile }.sumOf { it.length() } else f.length()

    fun say(text: String) {
        main.post {
            message = text
            main.removeCallbacks(clearMessage)
            main.postDelayed(clearMessage, 2600)
        }
    }

    private val clearMessage = Runnable { message = "" }

    private fun changed(vararg paths: File) {
        MediaScannerConnection.scanFile(ctx, paths.map { it.path }.toTypedArray(), null, null)
        main.post { revision++ }
    }

    fun newFolder(parent: File, name: String): Boolean {
        val clean = name.trim()
        if (!validName(clean)) { say("That name can't be used"); return false }
        val f = File(parent, clean)
        if (f.exists()) { say("\"$clean\" already exists"); return false }
        if (!f.mkdir()) { say("Couldn't create the folder"); return false }
        changed(f)
        return true
    }

    fun rename(f: File, name: String): Boolean {
        val clean = name.trim()
        if (!validName(clean)) { say("That name can't be used"); return false }
        val to = File(f.parentFile, clean)
        if (to.exists()) { say("\"$clean\" already exists"); return false }
        if (!f.renameTo(to)) { say("Couldn't rename"); return false }
        changed(f, to)
        return true
    }

    private fun validName(n: String) = n.isNotEmpty() && n != "." && n != ".." && n.none { it == '/' || it == '\u0000' }

    fun copy(files: List<File>) { clip = files; clipIsMove = false }
    fun cut(files: List<File>) { clip = files; clipIsMove = true }
    fun clearClip() { clip = emptyList() }

    /** A name in [dir] that doesn't collide: "photo.jpg" becomes "photo (2).jpg". */
    private fun free(dir: File, name: String): File {
        var f = File(dir, name)
        var n = 2
        val base = name.substringBeforeLast('.', name)
        val ext = if ('.' in name) "." + name.substringAfterLast('.') else ""
        while (f.exists()) f = File(dir, "$base (${n++})$ext")
        return f
    }

    fun paste(into: File) {
        val items = clip
        val move = clipIsMove
        if (items.isEmpty()) return
        if (items.any { into.path == it.path || into.path.startsWith(it.path + "/") }) { say("Can't put a folder inside itself"); return }
        clip = emptyList()
        run(if (move) "Moving" else "Copying", items, bytes = true) { src, wrote ->
            if (move && src.parentFile == into) { wrote(size(src)); return@run }
            val dst = free(into, src.name)
            if (move && src.renameTo(dst)) { wrote(size(dst)); changed(src, dst); return@run }
            copyTree(src, dst, wrote)
            if (move) src.deleteRecursively()
            changed(src, dst)
            dst.walkTopDown().filter { it.isFile }.take(500).forEach { changed(it) }
        }
    }

    private fun copyTree(src: File, dst: File, wrote: (Long) -> Unit) {
        if (src.isDirectory) {
            if (!dst.mkdirs()) throw IOException("mkdir failed")
            src.listFiles()?.forEach { copyTree(it, File(dst, it.name), wrote) }
        } else {
            src.inputStream().use { input ->
                dst.outputStream().use { out ->
                    val buf = ByteArray(1 shl 18)
                    while (true) {
                        val n = input.read(buf)
                        if (n < 0) break
                        out.write(buf, 0, n)
                        wrote(n.toLong())
                    }
                }
            }
            dst.setLastModified(src.lastModified())
        }
    }

    fun delete(files: List<File>) = run("Deleting", files, bytes = false) { f, _ ->
        if (!f.deleteRecursively()) throw IOException("delete failed")
        changed(f)
    }

    /** Runs [step] over [items] off the main thread, reporting progress by bytes written or by item. */
    private fun run(title: String, items: List<File>, bytes: Boolean, step: (File, (Long) -> Unit) -> Unit) {
        val nm = ctx.getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(NotificationChannel(CHANNEL, "File operations", NotificationManager.IMPORTANCE_LOW))
        job = Job(title, 0, items.size, 0f)
        io.execute {
            var failed = 0
            val started = System.currentTimeMillis()
            val total = if (bytes) items.sumOf { size(it) }.coerceAtLeast(1) else items.size.toLong()
            var done = 0L
            var index = 0
            var shown = 0L
            val name = if (items.size == 1) items[0].name else "${items.size} items"
            fun report(force: Boolean = false) {
                val now = System.currentTimeMillis()
                if (!force && now - shown < 200) return
                shown = now
                val frac = (done.toFloat() / total).coerceIn(0f, 1f)
                val at = index
                main.post { if (job != null) job = Job(title, at, items.size, frac) }
                // Only long jobs earn a notification (and so a place in the island).
                if (now - started > 700) {
                    nm.notify(
                        NOTIF_ID,
                        Notification.Builder(ctx, CHANNEL).setSmallIcon(R.drawable.ic_stat_files)
                            .setContentTitle("$title $name").setContentText("${(frac * 100).toInt()}%")
                            .setProgress(1000, (frac * 1000).toInt(), false).setOngoing(true).setOnlyAlertOnce(true)
                            .setCategory(Notification.CATEGORY_PROGRESS).build(),
                    )
                }
            }
            items.forEachIndexed { i, f ->
                try { step(f) { n -> done += n; report() } } catch (e: Exception) { failed++; android.util.Log.w("NexiFiles", "$title ${f.path}: $e") }
                index = i + 1
                if (!bytes) done = index.toLong()
                report(force = true)
            }
            nm.cancel(NOTIF_ID)
            main.post {
                job = null
                revision++
                val n = items.size - failed
                say(
                    if (failed == 0) "${title.replace("ing", "ed").replace("Copyed", "Copied")} $n ${if (n == 1) "item" else "items"}"
                    else "$failed of ${items.size} couldn't be ${if (title == "Deleting") "deleted" else if (title == "Moving") "moved" else "copied"}",
                )
            }
        }
    }

    fun open(context: Context, f: File) {
        val intent = Intent(Intent.ACTION_VIEW).setDataAndType(uri(f), mime(f))
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_ACTIVITY_NEW_TASK)
        try { context.startActivity(intent) } catch (e: android.content.ActivityNotFoundException) { say("No app can open this file") }
    }

    fun share(context: Context, files: List<File>) {
        val only = files.filter { it.isFile }
        if (only.isEmpty()) { say("Folders can't be shared"); return }
        val intent = if (only.size == 1) {
            Intent(Intent.ACTION_SEND).setType(mime(only[0])).putExtra(Intent.EXTRA_STREAM, uri(only[0]))
        } else {
            Intent(Intent.ACTION_SEND_MULTIPLE).setType("*/*").putParcelableArrayListExtra(Intent.EXTRA_STREAM, ArrayList(only.map { uri(it) }))
        }.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        context.startActivity(Intent.createChooser(intent, null).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    }
}

package com.nexiloop.nexios.sys

import android.content.ClipData
import android.content.ClipDescription
import android.content.ClipboardManager
import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Point
import android.graphics.RectF
import android.net.Uri
import android.view.DragEvent
import android.view.View
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.core.content.FileProvider
import com.nexiloop.nexios.sys.Hidden.tryOr
import com.nexiloop.nexios.ui.Icons
import java.io.File

/**
 * Copy & Go. Nexi Dynamic is a drop target: text, links and pictures dragged onto it (or copied)
 * are held there while the user changes app, then dragged back out or pasted.
 */
object Shelf {
    class Held(val id: Long, val text: String, val file: File?, val mime: String, val thumb: ImageBitmap?) {
        val isImage get() = file != null
        val label get() = if (isImage) "Picture" else text.trim().replace('\n', ' ')
    }

    const val ID = "shelf"
    private const val MAX = 8
    private const val OWN = "nexi-shelf"
    val items = mutableStateListOf<Held>()
    var dragging by mutableStateOf(false); private set
    var hover by mutableStateOf(false); private set

    private lateinit var ctx: Context
    private lateinit var host: View
    private val clipboard by lazy { ctx.getSystemService(ClipboardManager::class.java) }
    private val dir by lazy { File(ctx.filesDir, "shelf").apply { mkdirs() } }
    private var seq = System.currentTimeMillis()
    private var ownClip: String? = null

    fun start(context: Context, barView: View) {
        ctx = context.applicationContext
        host = barView
        dir.listFiles()?.forEach { it.delete() }
        clipboard.addPrimaryClipChangedListener {
            val clip = tryOr(null) { clipboard.primaryClip } ?: return@addPrimaryClipChangedListener
            val sensitive = clip.description.extras?.getBoolean(ClipDescription.EXTRA_IS_SENSITIVE) == true
            val text = clip.getItemAt(0)?.text?.toString()
            if (sensitive || (text != null && text == ownClip)) return@addPrimaryClipChangedListener
            if (take(clip, null)) {
                Island.flash(IslandItem("copied", IslandKind.Event, Icons.Copy, "Copied", "Held in the island"), 1600)
            }
        }
        barView.setOnDragListener { _, e -> onDrag(e) }
    }

    private fun onDrag(e: DragEvent): Boolean {
        when (e.action) {
            DragEvent.ACTION_DRAG_STARTED -> {
                if (e.localState == OWN) return false
                dragging = true
                sync()
            }
            DragEvent.ACTION_DRAG_ENTERED, DragEvent.ACTION_DRAG_LOCATION -> hover = true
            DragEvent.ACTION_DRAG_EXITED -> hover = false
            DragEvent.ACTION_DROP -> {
                val ok = e.clipData?.let { take(it, e) } == true
                if (ok) {
                    host.performHapticFeedback(android.view.HapticFeedbackConstants.CONFIRM)
                    Island.flash(IslandItem("copied", IslandKind.Event, Icons.Copy, "Holding it", "Drag it out where you need it"), 1800)
                }
                return ok
            }
            DragEvent.ACTION_DRAG_ENDED -> {
                dragging = false
                hover = false
                sync()
            }
        }
        return true
    }

    /** Stores every item of [clip]; [drop] carries the read grant for dragged content URIs. */
    private fun take(clip: ClipData, drop: DragEvent?): Boolean {
        var grant: Any? = null
        if (drop != null) {
            grant = tryOr(null) {
                val c = Class.forName("android.view.DragAndDropPermissions")
                c.getMethod("obtain", DragEvent::class.java).invoke(null, drop)?.also { c.getMethod("takeTransient").invoke(it) }
            }
        }
        var added = false
        for (i in 0 until clip.itemCount) {
            val it = clip.getItemAt(i)
            val uri = it.uri
            val mime = uri?.let { u -> tryOr(null) { ctx.contentResolver.getType(u) } }
                ?: (0 until clip.description.mimeTypeCount).map(clip.description::getMimeType).firstOrNull { m -> m.startsWith("image/") }
            if (uri != null && mime?.startsWith("image/") == true) {
                val f = File(dir, "${++seq}.${mime.substringAfter('/').substringBefore('+').take(5)}")
                val ok = tryOr(false) {
                    ctx.contentResolver.openInputStream(uri)!!.use { src -> f.outputStream().use { dst -> src.copyTo(dst) } }
                    f.length() > 0
                }
                if (ok) { add(Held(seq, "", f, mime, thumb(f))); added = true } else f.delete()
                continue
            }
            val text = (it.text ?: uri?.toString() ?: tryOr(null) { it.coerceToText(ctx) })?.toString().orEmpty()
            if (text.isBlank()) continue
            add(Held(++seq, text, null, "text/plain", null))
            added = true
        }
        tryOr(Unit) { grant?.let { g -> g.javaClass.getMethod("release").invoke(g) } }
        return added
    }

    private fun thumb(f: File): ImageBitmap? = tryOr(null) {
        val o = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeFile(f.path, o)
        o.inSampleSize = (maxOf(o.outWidth, o.outHeight) / 240).coerceAtLeast(1)
        o.inJustDecodeBounds = false
        BitmapFactory.decodeFile(f.path, o)?.asImageBitmap()
    }

    private fun add(h: Held) {
        items.filter { !h.isImage && !it.isImage && it.text == h.text }.forEach(::drop)
        items.add(0, h)
        while (items.size > MAX) drop(items.last())
        sync()
    }

    fun drop(h: Held) {
        items.remove(h)
        h.file?.delete()
        sync()
    }

    fun clear() = items.toList().forEach(::drop)

    private fun clipOf(h: Held): ClipData =
        if (h.file != null) {
            val uri: Uri = FileProvider.getUriForFile(ctx, "com.nexiloop.nexios.files", h.file)
            ClipData(ClipDescription("Picture", arrayOf(h.mime)), ClipData.Item(uri))
        } else ClipData.newPlainText("Text", h.text)

    /** Puts the item on the clipboard so the next paste uses it. */
    fun paste(h: Held) {
        ownClip = h.text.takeIf { !h.isImage }
        tryOr(Unit) { clipboard.setPrimaryClip(clipOf(h)) }
        Island.expanded = false
        Island.flash(IslandItem("copied", IslandKind.Event, Icons.Copy, "Ready to paste", h.label.take(40)), 1600)
    }

    /** Starts a system drag carrying the item, so it can be dropped into the app underneath. */
    fun drag(h: Held) {
        val shadow = object : View.DragShadowBuilder() {
            val d = ctx.resources.displayMetrics.density
            val paint = Paint(Paint.ANTI_ALIAS_FLAG)
            val bmp: Bitmap? = h.thumb?.let { tryOr(null) { BitmapFactory.decodeFile(h.file!!.path, BitmapFactory.Options().apply { inSampleSize = 4 }) } }
            val label = h.label.take(26)
            val w = if (bmp != null) (96 * d).toInt() else (paint.apply { textSize = 15 * d }.measureText(label) + 36 * d).toInt()
            val hgt = if (bmp != null) (96 * d).toInt() else (46 * d).toInt()
            override fun onProvideShadowMetrics(size: Point, touch: Point) { size.set(w, hgt); touch.set(w / 2, hgt) }
            override fun onDrawShadow(c: Canvas) {
                val r = RectF(0f, 0f, w.toFloat(), hgt.toFloat())
                paint.color = 0xF0101216.toInt()
                c.drawRoundRect(r, 16 * d, 16 * d, paint)
                if (bmp != null) {
                    c.drawBitmap(bmp, null, RectF(6 * d, 6 * d, w - 6 * d, hgt - 6 * d), paint)
                } else {
                    paint.color = 0xFFFFFFFF.toInt()
                    c.drawText(label, 18 * d, hgt / 2f + 5 * d, paint)
                }
            }
        }
        val flags = View.DRAG_FLAG_GLOBAL or View.DRAG_FLAG_GLOBAL_URI_READ or View.DRAG_FLAG_OPAQUE
        val ok = try { host.startDragAndDrop(clipOf(h), shadow, OWN, flags) } catch (e: Throwable) { android.util.Log.w("NexiShelf", "drag", e); false }
        android.util.Log.i("NexiShelf", "drag out started=$ok")
        if (ok) Island.expanded = false
    }

    private fun sync() {
        when {
            dragging -> Island.put(IslandItem(ID, IslandKind.Shelf, Icons.Copy, "Drop here to hold"))
            items.isEmpty() -> Island.remove(ID)
            else -> Island.put(
                IslandItem(ID, IslandKind.Shelf, Icons.Copy, items.first().label.take(22).ifEmpty { "Held" }, short = if (items.size > 1) "+${items.size - 1}" else ""),
            )
        }
        if (dragging) Island.focusId = ID
    }
}

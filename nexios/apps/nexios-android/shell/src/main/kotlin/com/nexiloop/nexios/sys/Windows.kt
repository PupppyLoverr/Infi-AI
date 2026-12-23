package com.nexiloop.nexios.sys

import android.app.ActivityManager
import android.app.ActivityOptions
import android.app.TaskInfo
import android.content.Context
import android.content.res.Configuration
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.PixelFormat
import android.graphics.Rect
import android.graphics.RectF
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.WindowManager
import kotlin.math.abs
import kotlin.math.roundToInt

/**
 * Floating windows and split view. Tasks are moved between the platform's windowing modes with
 * window-container transactions; NexiOS draws the handles used to move, resize and close them.
 */
object Windows {
    private const val FULLSCREEN = 1
    private const val FREEFORM = 5
    private const val MULTI_WINDOW = 6
    private const val UNDEFINED = 0
    private const val TRANSIT_CHANGE = 6

    private class Seen(val id: Int, val token: Any, val mode: Int, val bounds: Rect, val visible: Boolean)
    private class Floating(val id: Int, val bar: FloatBar, val grip: Grip)
    private class SplitPair(val first: Int, val second: Int, var ratio: Float, val divider: Divider)

    private lateinit var ctx: Context
    private lateinit var wm: WindowManager
    private val main = Handler(Looper.getMainLooper())
    private val floats = LinkedHashMap<Int, Floating>()
    private var pair: SplitPair? = null
    private var polling = false
    private var dragging = false

    fun start(context: Context) {
        ctx = context.applicationContext
        wm = context.getSystemService(WindowManager::class.java)
        Hidden.tryOr(Unit) {
            android.provider.Settings.Global.putInt(ctx.contentResolver, "enable_freeform_support", 1)
            android.provider.Settings.Global.putInt(ctx.contentResolver, "force_resizable_activities", 1)
        }
        sync()
    }

    val splitTasks: Set<Int> get() = pair?.let { setOf(it.first, it.second) } ?: emptySet()
    fun isFloating(id: Int) = floats.containsKey(id)

    // ---- Platform access -------------------------------------------------------------------

    private fun seen(): List<Seen> = Hidden.tryOr(emptyList()) {
        val wcField = Configuration::class.java.getField("windowConfiguration")
        val tokenField = TaskInfo::class.java.getField("token")
        val visibleField = TaskInfo::class.java.getField("isVisible")
        @Suppress("DEPRECATION")
        ctx.getSystemService(ActivityManager::class.java).getRunningTasks(40).mapNotNull { t ->
            val wc = wcField.get(TaskInfo::class.java.getField("configuration").get(t)) ?: return@mapNotNull null
            val token = tokenField.get(t) ?: return@mapNotNull null
            Seen(
                t.taskId, token,
                wc.javaClass.getMethod("getWindowingMode").invoke(wc) as Int,
                Rect(wc.javaClass.getMethod("getBounds").invoke(wc) as Rect),
                visibleField.getBoolean(t),
            )
        }
    }

    /** A batch of changes to task windows, applied together. */
    private class Txn {
        val wct: Any = Class.forName("android.window.WindowContainerTransaction").getDeclaredConstructor().newInstance()
        private fun call(name: String, vararg a: Any?) {
            wct.javaClass.methods.first { it.name == name && it.parameterTypes.size == a.size }.invoke(wct, *a)
        }
        fun bounds(token: Any, r: Rect?) = call("setBounds", token, r)
        fun mode(token: Any, m: Int) = call("setWindowingMode", token, m)
        fun onTop(token: Any, v: Boolean) = call("setAlwaysOnTop", token, v)
        fun raise(token: Any) = call("reorder", token, true)
        fun apply() {
            val org = Class.forName("android.window.WindowOrganizer").getDeclaredConstructor().newInstance()
            // Run as a shell transition so the task surfaces are repositioned and re-cropped with the bounds.
            org.javaClass.getMethod("startNewTransition", Int::class.javaPrimitiveType, wct.javaClass).invoke(org, TRANSIT_CHANGE, wct)
        }
    }

    private inline fun txn(block: Txn.() -> Unit) = Hidden.tryOr(Unit) { Txn().apply(block).apply() }

    private fun screen(): Rect = wm.maximumWindowMetrics.bounds
    private val density get() = ctx.resources.displayMetrics.density
    private fun dp(v: Int) = (v * density).roundToInt()

    private fun launch(id: Int, mode: Int, bounds: Rect) {
        val opts = ActivityOptions.makeBasic().setLaunchBounds(bounds)
        Hidden.tryOr(Unit) {
            ActivityOptions::class.java.getMethod("setLaunchWindowingMode", Int::class.javaPrimitiveType).invoke(opts, mode)
        }
        Tasks.open(ctx, id, opts.toBundle())
    }

    // ---- Floating windows ------------------------------------------------------------------

    /** Shrinks an open app into a window that floats over whatever else is on screen. */
    fun float(id: Int) {
        if (id in splitTasks) endSplit(keep = null)
        val s = screen()
        val w = (minOf(s.width(), s.height()) * 0.78f).roundToInt().coerceAtMost(dp(460))
        val h = (w * 1.55f).roundToInt().coerceAtMost(s.height() - dp(200))
        val step = dp(28) * (floats.size % 4)
        val left = (s.width() - w) / 2 + step
        val top = (s.height() - h) / 2 + step
        val r = Rect(left, top, left + w, top + h)
        launch(id, FREEFORM, r)
        main.postDelayed({
            val t = seen().firstOrNull { it.id == id } ?: return@postDelayed
            txn { mode(t.token, FREEFORM); bounds(t.token, r); onTop(t.token, true) }
            sync()
        }, 350)
    }

    /** Returns a floating window to full screen. */
    fun maximize(id: Int) {
        val t = seen().firstOrNull { it.id == id } ?: return
        txn { onTop(t.token, false); bounds(t.token, null); mode(t.token, UNDEFINED); raise(t.token) }
        sync()
    }

    private fun moveFloat(id: Int, r: Rect) {
        val t = seen().firstOrNull { it.id == id } ?: return
        txn { bounds(t.token, r) }
    }

    private fun clamp(r: Rect): Rect {
        val s = screen()
        val minW = dp(220); val minH = dp(300)
        val w = r.width().coerceIn(minW, s.width())
        val h = r.height().coerceIn(minH, s.height() - dp(90))
        val left = r.left.coerceIn(-w / 2, s.width() - w / 2)
        val top = r.top.coerceIn(dp(64), s.height() - dp(120))
        return Rect(left, top, left + w, top + h)
    }

    // ---- Split view ------------------------------------------------------------------------

    /** Shows two open apps at once: [first] on top (or left on a wide screen), [second] below. */
    fun split(first: Int, second: Int) {
        if (first == second) return
        endSplit(keep = null)
        listOf(first, second).forEach { if (isFloating(it)) maximize(it) }
        val (a, b) = halves(0.5f)
        launch(second, MULTI_WINDOW, b)
        main.postDelayed({ launch(first, MULTI_WINDOW, a) }, 250)
        main.postDelayed({
            val all = seen()
            val ta = all.firstOrNull { it.id == first }; val tb = all.firstOrNull { it.id == second }
            if (ta == null || tb == null) { ta?.let { maximize(it.id) }; tb?.let { maximize(it.id) }; return@postDelayed }
            txn {
                mode(tb.token, MULTI_WINDOW); bounds(tb.token, b); raise(tb.token)
                mode(ta.token, MULTI_WINDOW); bounds(ta.token, a); raise(ta.token)
            }
            val d = Divider()
            pair = SplitPair(first, second, 0.5f, d)
            sync()
        }, 700)
    }

    private fun wideScreen() = screen().let { it.width() > it.height() }

    private fun halves(ratio: Float): Pair<Rect, Rect> {
        val s = screen()
        val gap = dp(3)
        return if (wideScreen()) {
            val x = (s.width() * ratio).roundToInt()
            Rect(0, 0, x - gap, s.height()) to Rect(x + gap, 0, s.width(), s.height())
        } else {
            val y = (s.height() * ratio).roundToInt()
            Rect(0, 0, s.width(), y - gap) to Rect(0, y + gap, s.width(), s.height())
        }
    }

    private fun resizeSplit(ratio: Float) {
        val p = pair ?: return
        p.ratio = ratio
        val all = seen()
        val (a, b) = halves(ratio)
        txn {
            all.firstOrNull { it.id == p.first }?.let { bounds(it.token, a) }
            all.firstOrNull { it.id == p.second }?.let { bounds(it.token, b) }
        }
    }

    /** Leaves split view. [keep] is the task that ends up in front, full screen. */
    fun endSplit(keep: Int?) {
        val p = pair ?: return
        pair = null
        hide(p.divider)
        val all = seen()
        txn {
            listOf(p.first, p.second).sortedBy { it == keep }.forEach { id ->
                all.firstOrNull { it.id == id }?.let { t ->
                    bounds(t.token, null); mode(t.token, UNDEFINED)
                    if (id == keep) raise(t.token)
                }
            }
        }
    }

    // ---- Keeping the handles in step with the tasks ----------------------------------------

    /** Re-reads the task list and moves, shows or removes the handles to match. */
    fun sync() {
        if (!::ctx.isInitialized) return
        val all = seen()
        val locked = ctx.getSystemService(android.app.KeyguardManager::class.java).isKeyguardLocked

        val live = all.filter { it.mode == FREEFORM }.associateBy { it.id }
        floats.keys.filter { it !in live }.forEach { id -> floats.remove(id)?.let { hide(it.bar); hide(it.grip) } }
        live.values.forEach { t ->
            val f = floats.getOrPut(t.id) { Floating(t.id, FloatBar(t.id), Grip(t.id)) }
            val show = t.visible && !locked
            if (!dragging) { f.bar.place(t.bounds); f.grip.place(t.bounds) }
            f.bar.shown(show); f.grip.shown(show)
        }

        pair?.let { p ->
            val a = all.firstOrNull { it.id == p.first }; val b = all.firstOrNull { it.id == p.second }
            when {
                a == null || b == null || a.mode != MULTI_WINDOW || b.mode != MULTI_WINDOW ->
                    endSplit(keep = (a ?: b)?.takeIf { it.visible }?.id)
                // One half was brought back on its own (from recents, a notification...): bring its partner too.
                a.visible != b.visible && !locked && all.firstOrNull { it.mode != FREEFORM }?.id in setOf(p.first, p.second) -> {
                    val (front, other) = if (a.visible) a to b else b to a
                    txn { raise(other.token); raise(front.token) }
                }
                else -> Unit
            }
            pair?.let { if (!dragging) it.divider.place(it.ratio); it.divider.shown(a != null && b != null && a.visible && b.visible && !locked) }
        }

        val need = floats.isNotEmpty() || pair != null
        if (need && !polling) { polling = true; main.postDelayed(tick, 500) }
    }

    private val tick = object : Runnable {
        override fun run() {
            polling = false
            sync()
        }
    }

    private fun hide(v: Handle) = v.shown(false)

    // ---- Handles ---------------------------------------------------------------------------

    private abstract class Handle : View(ctx) {
        val lp = WindowManager.LayoutParams(
            0, 0, Hidden.TYPE_NAVIGATION_BAR_PANEL,
            WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN or
                WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS or WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL,
            PixelFormat.TRANSLUCENT,
        ).apply {
            gravity = Gravity.TOP or Gravity.START
            fitInsetsTypes = 0
            layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
            windowAnimations = 0
        }
        private var added = false
        val paint = Paint(Paint.ANTI_ALIAS_FLAG)

        fun shown(show: Boolean) {
            if (show == added) return
            Hidden.tryOr(Unit) { if (show) wm.addView(this, lp) else wm.removeViewImmediate(this) }
            added = show
        }

        fun moveTo(x: Int, y: Int, w: Int, h: Int) {
            if (lp.x == x && lp.y == y && lp.width == w && lp.height == h) return
            lp.x = x; lp.y = y; lp.width = w; lp.height = h
            if (added) Hidden.tryOr(Unit) { wm.updateViewLayout(this, lp) }
        }
    }

    /** The bar above a floating window: drag it to move, with close and full-screen buttons. */
    private class FloatBar(val task: Int) : Handle() {
        private val h = dp(34)
        private var start = Rect(); private var now = Rect()
        private var downX = 0f; private var downY = 0f; private var moved = false
        init { lp.title = "NexiFloatBar" }

        fun place(b: Rect) { now = Rect(b); moveTo(b.left, b.top - h - dp(4), b.width(), h) }

        override fun onDraw(c: Canvas) {
            val r = height / 2f
            paint.color = 0xE61B1C20.toInt()
            c.drawRoundRect(RectF(0f, 0f, width.toFloat(), height.toFloat()), r, r, paint)
            paint.color = 0x66FFFFFF
            val pw = dp(44) / 2f; val ph = dp(2).toFloat()
            c.drawRoundRect(RectF(width / 2f - pw, r - ph, width / 2f + pw, r + ph), ph, ph, paint)
            // Close: a cross on the left. Full screen: two corner brackets on the right.
            paint.color = 0xFFFFFFFF.toInt(); paint.strokeWidth = dp(2).toFloat(); paint.style = Paint.Style.STROKE
            paint.strokeCap = Paint.Cap.ROUND
            val a = dp(5).toFloat(); val cx = r + dp(4); val ex = width - r - dp(4)
            c.drawLine(cx - a, r - a, cx + a, r + a, paint); c.drawLine(cx - a, r + a, cx + a, r - a, paint)
            c.drawLine(ex, r - a, ex + a, r - a, paint); c.drawLine(ex + a, r - a, ex + a, r, paint)
            c.drawLine(ex, r + a, ex - a, r + a, paint); c.drawLine(ex - a, r + a, ex - a, r, paint)
            paint.style = Paint.Style.FILL
        }

        override fun onTouchEvent(e: MotionEvent): Boolean {
            when (e.actionMasked) {
                MotionEvent.ACTION_DOWN -> { start = Rect(now); downX = e.rawX; downY = e.rawY; moved = false; dragging = true }
                MotionEvent.ACTION_MOVE -> {
                    val dx = (e.rawX - downX).roundToInt(); val dy = (e.rawY - downY).roundToInt()
                    if (!moved && abs(dx) + abs(dy) < dp(8)) return true
                    moved = true
                    val r = clamp(Rect(start).apply { offset(dx, dy) })
                    place(r); floats[task]?.grip?.place(r)
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    dragging = false
                    if (moved) moveFloat(task, now)
                    else if (e.actionMasked == MotionEvent.ACTION_UP) when {
                        e.x < height + dp(12) -> { Tasks.close(task); sync() }
                        e.x > width - height - dp(12) -> maximize(task)
                    }
                }
            }
            return true
        }
    }

    /** The corner grip of a floating window: drag it to resize. */
    private class Grip(val task: Int) : Handle() {
        private val s = dp(30)
        private var start = Rect(); private var now = Rect()
        private var downX = 0f; private var downY = 0f
        init { lp.title = "NexiFloatGrip" }

        fun place(b: Rect) { now = Rect(b); moveTo(b.right - s + dp(6), b.bottom - s + dp(6), s, s) }

        override fun onDraw(c: Canvas) {
            paint.style = Paint.Style.STROKE; paint.strokeWidth = dp(3).toFloat(); paint.strokeCap = Paint.Cap.ROUND
            paint.color = 0xCCFFFFFF.toInt()
            val m = dp(8).toFloat()
            c.drawArc(RectF(-width + m * 2, -height + m * 2, width - m, height - m), 10f, 70f, false, paint)
            paint.style = Paint.Style.FILL
        }

        override fun onTouchEvent(e: MotionEvent): Boolean {
            when (e.actionMasked) {
                MotionEvent.ACTION_DOWN -> { start = Rect(now); downX = e.rawX; downY = e.rawY; dragging = true }
                MotionEvent.ACTION_MOVE -> {
                    val r = clamp(Rect(start.left, start.top, start.right + (e.rawX - downX).roundToInt(), start.bottom + (e.rawY - downY).roundToInt()))
                    place(r); floats[task]?.bar?.place(r)
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> { dragging = false; moveFloat(task, now) }
            }
            return true
        }
    }

    /** The line between the two halves of split view: drag to resize, drag to an edge to leave. */
    private class Divider : Handle() {
        private val thick = dp(26)
        private var ratio = 0.5f
        init { lp.title = "NexiSplitDivider" }

        fun place(r: Float) {
            ratio = r
            val s = screen()
            if (wideScreen()) moveTo((s.width() * r).roundToInt() - thick / 2, 0, thick, s.height())
            else moveTo(0, (s.height() * r).roundToInt() - thick / 2, s.width(), thick)
        }

        override fun onDraw(c: Canvas) {
            paint.color = 0xFF000000.toInt()
            val g = dp(3).toFloat()
            val wide = height > width
            if (wide) c.drawRect(width / 2f - g, 0f, width / 2f + g, height.toFloat(), paint)
            else c.drawRect(0f, height / 2f - g, width.toFloat(), height / 2f + g, paint)
            paint.color = 0xFFE9E9EE.toInt()
            val l = dp(22).toFloat(); val t = dp(2).toFloat()
            if (wide) c.drawRoundRect(RectF(width / 2f - t, height / 2f - l, width / 2f + t, height / 2f + l), t, t, paint)
            else c.drawRoundRect(RectF(width / 2f - l, height / 2f - t, width / 2f + l, height / 2f + t), t, t, paint)
        }

        override fun onTouchEvent(e: MotionEvent): Boolean {
            val s = screen()
            val r = if (wideScreen()) e.rawX / s.width() else e.rawY / s.height()
            when (e.actionMasked) {
                MotionEvent.ACTION_DOWN -> dragging = true
                MotionEvent.ACTION_MOVE -> place(r.coerceIn(0.05f, 0.95f))
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    dragging = false
                    val p = pair ?: return true
                    when {
                        r < 0.18f -> endSplit(keep = p.second)
                        r > 0.82f -> endSplit(keep = p.first)
                        else -> { val snapped = r.coerceIn(0.3f, 0.7f); place(snapped); resizeSplit(snapped) }
                    }
                }
            }
            return true
        }
    }
}

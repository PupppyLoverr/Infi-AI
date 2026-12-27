package com.nexiloop.nexios.lock

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.BlendMode
import android.graphics.LinearGradient
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.Typeface
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.layout.positionOnScreen
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.repeatOnLifecycle
import com.nexiloop.nexios.R
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.exp
import kotlin.math.sin
import kotlin.math.sqrt

/** One digit as centre lines to be drawn with a round pen: [points] holds x, y pairs, one array per stroke. */
private class Glyph(val points: List<FloatArray>, val left: Float, val top: Float, val w: Float, val h: Float) {
    val cx get() = left + w / 2
    val cy get() = top + h / 2
    val path = Path().apply {
        points.forEach { p ->
            moveTo(p[0], p[1])
            if (p.size == 2) lineTo(p[0] + .01f, p[1])
            for (i in 2 until p.size step 2) lineTo(p[i], p[i + 1])
        }
    }
}

private class Line {
    val out = ArrayList<Float>()
    fun to(x: Float, y: Float) = apply { out += x; out += y }
    fun arc(cx: Float, cy: Float, rx: Float, ry: Float, from: Float, until: Float) = apply {
        for (i in 0..20) { val t = (from + (until - from) * i / 20) * PI.toFloat() / 180; to(cx + rx * cos(t), cy + ry * sin(t)) }
    }
}

/** The NexiOS numerals: one even round stroke, drawn to fit any width and height so they never look stretched. */
private fun strokes(c: Char, w: Float, h: Float): List<Line> {
    val r = w / 2
    fun loop(top: Float, bottom: Float): Line {
        val y = minOf(r, (bottom - top) / 2)
        return Line().arc(r, top + y, r, y, 180f, 360f).arc(r, bottom - y, r, y, 0f, 180f).to(0f, top + y)
    }
    fun ry(space: Float) = minOf(r, space / 2)
    return when (c) {
        '0' -> listOf(loop(0f, h))
        '1' -> listOf(Line().to(w * .14f, h * .13f).to(w * .62f, 0f).to(w * .62f, h))
        '2' -> { val y = ry(h * .5f); listOf(Line().arc(r, y, r, y, 180f, 372f).to(0f, h).to(w, h)) }
        '3' -> { val m = h * .47f; val a = ry(m); val b = ry(h - m)
            listOf(Line().arc(r, a, r, a, 195f, 360f).arc(r, m - a, r, a, 0f, 90f).to(w * .36f, m), Line().to(r, m).arc(r, m + b, r, b, 270f, 360f).arc(r, h - b, r, b, 0f, 165f)) }
        '4' -> listOf(Line().to(w * .56f, 0f).to(0f, h * .66f).to(w, h * .66f), Line().to(w * .76f, h * .38f).to(w * .76f, h))
        '5' -> { val m = h * .38f; val b = ry(h - m)
            listOf(Line().to(w * .92f, 0f).to(w * .08f, 0f).to(w * .03f, m + b * .55f).arc(r, m + b, r, b, 215f, 360f).arc(r, h - b, r, b, 0f, 165f)) }
        '6' -> { val y = ry(h * .5f); listOf(loop(h * .48f, h), Line().to(0f, h - y).arc(r, y, r, y, 180f, 345f)) }
        '7' -> listOf(Line().to(0f, 0f).to(w, 0f).to(w * .34f, h))
        '8' -> listOf(loop(0f, h * .47f), loop(h * .47f, h))
        else -> { val y = ry(h * .5f); listOf(loop(0f, h * .52f), Line().to(w, y).arc(r, h - y, r, y, 0f, 165f)) }
    }
}

/** Lays the time out inside [w] by [h] and returns the digits with the pen width that suits them. */
private fun glyphs(lines: List<String>, pen: Float, w: Float, h: Float): Pair<List<Glyph>, Float> {
    val widest = lines.maxOf { l -> l.sumOf { if (it == ':') .42 else 1.0 } }.toFloat()
    val cell = w / widest
    val sw = cell * pen
    val row = (h - sw * 1.1f * (lines.size - 1)) / lines.size
    val out = ArrayList<Glyph>()
    lines.forEachIndexed { i, text ->
        val top = i * (row + sw * 1.1f)
        var x = (w - text.sumOf { if (it == ':') .42 else 1.0 }.toFloat() * cell) / 2
        text.forEach { ch ->
            if (ch == ':') {
                for (y in listOf(.36f, .64f)) out += Glyph(listOf(floatArrayOf(x + cell * .21f, top + row * y)), x, top, cell * .42f, row)
                x += cell * .42f
            } else {
                val gap = (sw * 1.28f)
                val dw = cell - gap
                val pts = strokes(ch, dw, row - sw).map { l -> FloatArray(l.out.size) { k -> l.out[k] + if (k % 2 == 0) x + gap / 2 else top + sw / 2 } }
                out += Glyph(pts, x, top, cell, row)
                x += cell
            }
        }
    }
    return out to sw
}

/**
 * Glass numerals, worked out once a minute rather than per frame: every pixel finds the nearest point on its
 * stroke, which gives the slope of a round glass rod there, then bends the wallpaper and lights it by that slope.
 * [step] is how many screen pixels one pixel of the result covers.
 */
private fun rod(digits: List<Glyph>, sw: Float, w: Float, h: Float, step: Float, wall: Bitmap, k: Float, ox: Float, oy: Float, tint: Int, clear: Float): Bitmap {
    val bw = (w / step).toInt().coerceAtLeast(1)
    val bh = (h / step).toInt().coerceAtLeast(1)
    val out = IntArray(bw * bh)
    val src = IntArray(wall.width * wall.height).also { wall.getPixels(it, 0, wall.width, 0, 0, wall.width, wall.height) }
    val near = sw / 2 + step * 1.5f
    val tr = tint shr 16 and 255; val tg = tint shr 8 and 255; val tb = tint and 255
    for (g in digits) {
        val x0 = ((g.left - sw) / step).toInt().coerceIn(0, bw); val x1 = ((g.left + g.w + sw) / step).toInt().coerceIn(0, bw)
        val y0 = (g.top / step).toInt().coerceIn(0, bh); val y1 = ((g.top + g.h) / step).toInt().plus(1).coerceIn(0, bh)
        for (y in y0 until y1) for (x in x0 until x1) {
            val px = (x + .5f) * step; val py = (y + .5f) * step
            var best = near * near; var dx = 0f; var dy = 0f; var hit = false
            for (p in g.points) {
                var i = 0
                while (i == 0 || i + 3 < p.size) {
                    val ax = p[i]; val ay = p[i + 1]
                    val bx = if (p.size > 2) p[i + 2] else ax; val by = if (p.size > 2) p[i + 3] else ay
                    val vx = bx - ax; val vy = by - ay
                    val len = vx * vx + vy * vy
                    val t = if (len == 0f) 0f else (((px - ax) * vx + (py - ay) * vy) / len).coerceIn(0f, 1f)
                    val ex = px - ax - vx * t; val ey = py - ay - vy * t
                    val d = ex * ex + ey * ey
                    if (d < best) { best = d; dx = ex; dy = ey; hit = true }
                    i += 2
                }
            }
            if (!hit) continue
            val nx = (dx / (sw / 2)).coerceIn(-1f, 1f); val ny = (dy / (sw / 2)).coerceIn(-1f, 1f)
            val u = minOf(1f, sqrt(nx * nx + ny * ny)); val nz = sqrt(1f - u * u * .98f)
            val bend = u * u * sw * .9f
            val sx = (((ox + px - nx * bend) / k).toInt()).coerceIn(0, wall.width - 1); val sy = (((oy + py - ny * bend) / k).toInt()).coerceIn(0, wall.height - 1)
            val c = src[sy * wall.width + sx]
            // Lit from the upper left, with a fainter echo leaving the far side of the rod.
            val key = -nx * .5f - ny * .78f
            val rim = ((u - .8f) / .2f).coerceIn(0f, 1f)
            val lit = (maxOf(key, 0f) * u * .26f + rim * (.16f + .42f * maxOf(key, 0f) + .22f * maxOf(-key, 0f))).coerceAtMost(.9f)
            val dark = 1f - .12f * maxOf(-key, 0f) * (1f - rim)
            val body = clear + (1f - nz) * .06f
            fun mix(v: Int, t: Int): Int { val m = v * dark * (1f - body) + t * body; return (m + (255 - m) * lit).toInt().coerceIn(0, 255) }
            out[y * bw + x] = (255 shl 24) or (mix(c shr 16 and 255, tr) shl 16) or (mix(c shr 8 and 255, tg) shl 8) or mix(c and 255, tb)
        }
    }
    return Bitmap.createBitmap(out, bw, bh, Bitmap.Config.ARGB_8888)
}

/**
 * The lock screen clock. Glass numerals refract the wallpaper like bent rods; with [glass] off they are a flat
 * colour. [mask] cuts away whatever stands in front of the clock in the photo.
 */
@Composable
internal fun ClockFace(time: String, style: Int, tint: Color, glass: Boolean, mask: Int, motion: Int, loop: Boolean, modifier: Modifier) {
    val ctx = LocalContext.current
    val pen = when (style) { 3 -> .12f; 4 -> .32f; 1 -> .27f; else -> .245f }
    val lines = remember(time, style) { if (style == 1) time.split(":") else listOf(time) }
    val cutout by produceState<Bitmap?>(null, mask) {
        value = if (mask != 0) withContext(Dispatchers.IO) { BitmapFactory.decodeResource(ctx.resources, mask, BitmapFactory.Options().apply { inScaled = false }) } else null
    }
    val index = com.nexiloop.nexios.ui.wallIndex()
    LaunchedEffect(index) { com.nexiloop.nexios.ui.Backdrop.load(index) }
    val wall = com.nexiloop.nexios.ui.Backdrop.of(index)?.sharp
    var area by remember { mutableStateOf(androidx.compose.ui.unit.IntSize.Zero) }
    val screen = com.nexiloop.nexios.ui.screenBounds()
    var origin by remember { mutableStateOf(Offset.Zero) }
    // Motion plays once each time the screen wakes, then the clock rests and costs nothing.
    val play = remember { Animatable(1f) }
    val owner = LocalLifecycleOwner.current
    LaunchedEffect(motion, loop) {
        if (motion == 0) { play.snapTo(1f); return@LaunchedEffect }
        owner.lifecycle.repeatOnLifecycle(Lifecycle.State.RESUMED) {
            do {
                play.snapTo(0f)
                play.animateTo(1f, tween(if (motion == 3) 5200 else 1700, 250, LinearEasing))
                if (loop) delay(900)
            } while (loop)
        }
    }
    val drawn = remember(lines, pen, area) { if (area.width == 0) null else glyphs(lines, pen, area.width.toFloat(), area.height.toFloat()) }
    val rods by produceState<Bitmap?>(null, drawn, wall, glass, tint, origin, screen) {
        val (digits, sw) = drawn ?: return@produceState
        if (!glass || wall == null) { value = null; return@produceState }
        if (value != null) delay(60)
        value = withContext(Dispatchers.Default) {
            val k = maxOf(screen.width() / wall.width.toFloat(), screen.height() / wall.height.toFloat())
            rod(digits, sw, area.width.toFloat(), area.height.toFloat(), 2f, wall, k, origin.x + (wall.width * k - screen.width()) / 2, origin.y + (wall.height * k - screen.height()) / 2,
                tint.toArgb(), .22f + .5f * com.nexiloop.nexios.ui.GlassStyle.tint / 100f)
        }
    }
    Canvas(modifier.onGloballyPositioned { origin = it.positionOnScreen(); area = it.size }) {
        val w = size.width
        val h = size.height
        val (digits, sw) = drawn ?: return@Canvas
        val t = play.value
        val fill = Paint(Paint.ANTI_ALIAS_FLAG).apply { this.style = Paint.Style.STROKE; strokeWidth = sw; strokeCap = Paint.Cap.ROUND; strokeJoin = Paint.Join.ROUND }
        val lens = rods
        if (glass && lens != null) fill.shader = android.graphics.BitmapShader(lens, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP).apply {
            filterMode = android.graphics.BitmapShader.FILTER_MODE_LINEAR
            setLocalMatrix(Matrix().apply { setScale(w / lens.width, h / lens.height) })
        } else fill.color = (if (glass) tint.copy(alpha = .5f) else tint).toArgb()
        val pad = 60.dp.toPx()
        drawIntoCanvas { canvas ->
            val c = canvas.nativeCanvas
            val layer = c.saveLayer(-pad, -pad, w + pad, h + pad, null)
            digits.forEachIndexed { i, g ->
                c.save()
                if (motion == 2 && t < 1f) {
                    val at = (t - i * .05f).coerceAtLeast(0f)
                    val swing = sin(at * 5 * PI).toFloat() * exp(-3.2f * at)
                    c.rotate(7f * swing, g.cx, g.cy)
                    c.translate(0f, -h * .035f * swing)
                }
                c.drawPath(g.path, fill)
                if (motion == 1 && t < 1f) {
                    val x = -w * .5f + w * 2f * t
                    c.drawPath(g.path, Paint(fill).apply {
                        shader = LinearGradient(x - w * .22f, 0f, x + w * .22f, h * .25f, intArrayOf(0x00FFFFFF, 0xCCFFFFFF.toInt(), 0x00FFFFFF), null, Shader.TileMode.CLAMP)
                        blendMode = BlendMode.SRC_ATOP
                    })
                }
                c.restore()
            }
            if (motion == 3) cat(c, w * .80f, sw * .12f, 54.dp.toPx(), t)
            cutout?.let { m ->
                val k = maxOf(screen.width() / m.width.toFloat(), screen.height() / m.height.toFloat())
                val left = (screen.width() - m.width * k) / 2 - origin.x
                val top = (screen.height() - m.height * k) / 2 - origin.y
                // The time has to stay readable, so depth steps aside when it would hide too much of it.
                if (covered(m, k, left, top, w, h) > .3f) return@let
                c.drawBitmap(m, Matrix().apply {
                    setScale(k, k)
                    postTranslate(left, top)
                }, Paint(Paint.FILTER_BITMAP_FLAG).apply { blendMode = BlendMode.DST_OUT })
            }
            c.restoreToCount(layer)
        }
    }
}

/** How much of the lower half of a [w] by [h] clock the mask would hide, from 0 to 1. */
private fun covered(m: Bitmap, k: Float, left: Float, top: Float, w: Float, h: Float): Float {
    var hit = 0
    for (row in 0 until 8) for (col in 0 until 12) {
        val x = ((w * (col + .5f) / 12 - left) / k).toInt()
        val y = ((h * (.5f + (row + .5f) / 16) - top) / k).toInt()
        if (x in 0 until m.width && y in 0 until m.height && m.getPixel(x, y) ushr 24 > 127) hit++
    }
    return hit / 96f
}

/** A small cat that sits on the clock, flicks its tail and blinks. ([x], [y]) is where it sits; [s] is its height. */
private fun cat(c: android.graphics.Canvas, x: Float, y: Float, s: Float, t: Float) {
    val ink = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = 0xFF20242E.toInt() }
    val line = Paint(ink).apply { style = Paint.Style.STROKE; strokeWidth = s * .11f; strokeCap = Paint.Cap.ROUND }
    val eye = Paint(ink).apply { color = 0xFFFFD66B.toInt() }
    val swish = sin(t * 8 * PI).toFloat() * s * .16f
    c.drawPath(Path().apply { moveTo(x + s * .26f, y - s * .06f); cubicTo(x + s * .62f, y, x + s * .60f + swish, y - s * .34f, x + s * .70f + swish, y - s * .52f) }, line)
    c.drawPath(Path().apply {
        moveTo(x - s * .30f, y); cubicTo(x - s * .34f, y - s * .50f, x - s * .12f, y - s * .62f, x, y - s * .60f)
        cubicTo(x + s * .22f, y - s * .58f, x + s * .40f, y - s * .30f, x + s * .34f, y); close()
    }, ink)
    val hx = x - s * .06f
    val hy = y - s * .70f + sin(t * 4 * PI).toFloat() * s * .015f
    c.drawOval(RectF(hx - s * .27f, hy - s * .22f, hx + s * .27f, hy + s * .22f), ink)
    for (k in listOf(-1f, 1f)) {
        c.drawPath(Path().apply { moveTo(hx + k * s * .25f, hy - s * .04f); lineTo(hx + k * s * .23f, hy - s * .36f); lineTo(hx + k * s * .05f, hy - s * .19f); close() }, ink)
        val open = if (t in .30f.rangeTo(.34f) || t in .72f.rangeTo(.76f)) .008f else .055f
        c.drawOval(RectF(hx + k * s * .11f - s * .045f, hy - s * open, hx + k * s * .11f + s * .045f, hy + s * open), eye)
    }
}

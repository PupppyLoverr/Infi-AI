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
import kotlin.math.exp
import kotlin.math.sin

/** One digit's outline and its centre, in the clock's own coordinates. */
private class Glyph(val path: Path, val cx: Float, val cy: Float, val line: Int)

/** Lays [lines] out as outlines and stretches them to fill exactly [w] by [h]. */
private fun glyphs(lines: List<String>, face: Typeface, weight: Int?, w: Float, h: Float): List<Glyph> {
    val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = face
        textSize = 200f
        if (weight != null) { fontVariationSettings = "'wght' $weight"; letterSpacing = -0.045f }
        fontFeatureSettings = "'tnum'"
    }
    val raw = ArrayList<Pair<Path, Int>>()
    var top = 0f
    lines.forEachIndexed { row, text ->
        val line = ArrayList<Path>()
        var x = 0f
        text.forEach { ch ->
            line += Path().also { paint.getTextPath(ch.toString(), 0, 1, x, 0f, it) }
            x += paint.measureText(ch.toString())
        }
        val box = RectF()
        val one = RectF()
        line.forEach { it.computeBounds(one, true); if (!one.isEmpty) if (box.isEmpty) box.set(one) else box.union(one) }
        line.forEach { it.offset(-box.centerX(), top - box.top); raw += it to row }
        top += box.height() + 16f
    }
    val all = RectF()
    val one = RectF()
    raw.forEach { (p, _) -> p.computeBounds(one, true); if (!one.isEmpty) if (all.isEmpty) all.set(one) else all.union(one) }
    val fit = Matrix().apply { setRectToRect(all, RectF(0f, 0f, w, h), Matrix.ScaleToFit.FILL) }
    return raw.map { (p, row) -> p.transform(fit); p.computeBounds(one, true); Glyph(p, one.centerX(), one.centerY(), row) }
}

/** Width to height of [lines] before any stretching, so each style starts at its natural shape. */
internal fun naturalAspect(style: Int): Float = when (style) { 0 -> 1.72f; 1 -> 0.80f; else -> 3.05f }

/**
 * The lock screen clock. Glass numerals let the wallpaper through with a lit rim; with [glass] off they
 * are a flat colour. [depth] cuts away whatever stands in front of the clock in the wallpaper.
 */
@Composable
internal fun ClockFace(time: String, style: Int, tint: Color, glass: Boolean, depth: Boolean, motion: Int, loop: Boolean, modifier: Modifier) {
    val ctx = LocalContext.current
    val face = remember(style) { ctx.resources.getFont(if (style == 0 || style == 1) R.font.nexi_arc else R.font.inter) }
    val weight = when (style) { 2 -> 640; 3 -> 260; 4 -> 860; else -> null }
    val lines = remember(time, style) { if (style == 1) time.split(":") else listOf(time) }
    val mask by produceState<Bitmap?>(null, depth) {
        value = if (depth) withContext(Dispatchers.IO) { BitmapFactory.decodeResource(ctx.resources, R.drawable.wall_peak_mask, BitmapFactory.Options().apply { inScaled = false }) } else null
    }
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
    val cache = remember { arrayOfNulls<Any>(2) }
    Canvas(modifier.onGloballyPositioned { origin = it.positionOnScreen() }) {
        val w = size.width
        val h = size.height
        val key = listOf(lines, style, w, h)
        if (cache[0] != key) { cache[0] = key; cache[1] = glyphs(lines, face, weight, w, h) }
        @Suppress("UNCHECKED_CAST") val digits = cache[1] as List<Glyph>
        val t = play.value
        val fill = Paint(Paint.ANTI_ALIAS_FLAG)
        val rim = Paint(Paint.ANTI_ALIAS_FLAG).apply { this.style = Paint.Style.STROKE; strokeWidth = 1.3.dp.toPx() }
        if (glass) {
            fun a(k: Float) = tint.copy(alpha = k).toArgb()
            fill.shader = LinearGradient(0f, 0f, w * .25f, h, intArrayOf(a(.84f), a(.60f), a(.72f)), floatArrayOf(0f, .55f, 1f), Shader.TileMode.CLAMP)
            rim.shader = LinearGradient(0f, 0f, w * .4f, h, intArrayOf(Color.White.copy(.95f).toArgb(), Color.White.copy(.25f).toArgb(), Color.White.copy(.65f).toArgb()), null, Shader.TileMode.CLAMP)
        } else fill.color = tint.toArgb()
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
                if (glass) c.drawPath(g.path, rim)
                if (motion == 1 && t < 1f) {
                    val x = -w * .5f + w * 2f * t
                    c.drawPath(g.path, Paint(Paint.ANTI_ALIAS_FLAG).apply {
                        shader = LinearGradient(x - w * .22f, 0f, x + w * .22f, h * .25f, intArrayOf(0x00FFFFFF, 0xCCFFFFFF.toInt(), 0x00FFFFFF), null, Shader.TileMode.CLAMP)
                        blendMode = BlendMode.SRC_ATOP
                    })
                }
                c.restore()
            }
            if (motion == 3) cat(c, w * .80f, h * .035f, 54.dp.toPx(), t)
            mask?.let { m ->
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

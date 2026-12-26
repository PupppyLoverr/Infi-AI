package com.nexiloop.nexios.ui

import android.app.WallpaperManager
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.BitmapShader
import android.graphics.Paint
import android.graphics.RuntimeShader
import android.graphics.Shader
import android.graphics.drawable.Drawable
import android.view.View
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.shape.CornerBasedShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.composed
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.layout.positionOnScreen
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.NexiApp
import com.nexiloop.nexios.home.Apps
import com.nexiloop.nexios.sys.Hidden
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/** The system-wide glass setting. Every translucent surface reads it. */
object GlassStyle {
    val names = listOf("Soft", "Natural", "Realistic")

    val on get() = Prefs.bool("glass", true)
    val style get() = Prefs.int("glass_style", 1).coerceIn(0, names.lastIndex)
    /** 0 is clear, 100 is nearly solid. */
    val tint get() = Prefs.int("glass_tint", 25).coerceIn(0, 100)

    /** What panels and buttons turn into when glass is off. White text stays readable on it. */
    val Solid = Color(0xFF242832)
}

/** A small, softened copy of the wallpaper that glass refracts. About 40,000 pixels, held once. */
object Backdrop {
    var bitmap by mutableStateOf<Bitmap?>(null)
        private set
    /** A much softer copy for full-screen panels, blurred once here instead of on every frame. */
    var haze by mutableStateOf<Bitmap?>(null)
        private set
    private var loaded = Int.MIN_VALUE

    suspend fun load(index: Int) {
        if (index == loaded && index >= 0) return
        loaded = index
        val (sharp, soft) = withContext(Dispatchers.IO) {
            Hidden.tryOr(null) {
                val ctx = NexiApp.instance
                val res = Apps.wallpapers.getOrNull(index)?.second
                val full = if (res != null) BitmapFactory.decodeResource(ctx.resources, res, BitmapFactory.Options().apply { inScaled = false; inSampleSize = 4 })
                else (WallpaperManager.getInstance(ctx).drawable as? android.graphics.drawable.BitmapDrawable)?.bitmap
                full?.let { src -> soften(src, 140f, 2).let { it to soften(it, 70f, 7) } }
            } ?: (null to null)
        }
        bitmap = sharp
        haze = soft
    }

    private fun soften(src: Bitmap, side: Float, passes: Int): Bitmap {
        val k = side / minOf(src.width, src.height)
        val small = Bitmap.createScaledBitmap(src, (src.width * k).toInt(), (src.height * k).toInt(), true).copy(Bitmap.Config.ARGB_8888, true)
        val w = small.width
        val h = small.height
        var a = IntArray(w * h)
        small.getPixels(a, 0, w, 0, 0, w, h)
        repeat(passes) {
            a = blur(a, w, h, 1, 0)
            a = blur(a, w, h, 0, 1)
        }
        small.setPixels(a, 0, w, 0, 0, w, h)
        return small
    }

    private fun blur(a: IntArray, w: Int, h: Int, dx: Int, dy: Int): IntArray = IntArray(a.size) { i ->
        val x = i % w
        val y = i / w
        var r = 0
        var g = 0
        var b = 0
        for (o in -2..2) {
            val p = a[(y + dy * o).coerceIn(0, h - 1) * w + (x + dx * o).coerceIn(0, w - 1)]
            r += p shr 16 and 255; g += p shr 8 and 255; b += p and 255
        }
        (255 shl 24) or (r / 5 shl 16) or (g / 5 shl 8) or b / 5
    }
}

/**
 * Glass over the wallpaper: the edge bends what is behind it inwards like a lens, the middle stays
 * calm, and a hairline catches light at the top left with a fainter echo at the bottom right.
 */
private const val LENS = """
uniform shader wall;
uniform float2 size;
uniform float2 origin;
uniform float3 map;
uniform float radius;
uniform float bevel;
uniform float bend;
uniform float px;
uniform float shine;
uniform float4 tint;

float edge(float2 p, float2 h, float r) {
    float2 q = abs(p) - h + r;
    return min(max(q.x, q.y), 0.0) + length(max(q, float2(0.0))) - r;
}

half4 main(float2 c) {
    float2 h = size * 0.5;
    float2 p = c - h;
    float d = -edge(p, h, radius);
    float2 n = float2(edge(p + float2(1.0, 0.0), h, radius) - edge(p - float2(1.0, 0.0), h, radius),
                      edge(p + float2(0.0, 1.0), h, radius) - edge(p - float2(0.0, 1.0), h, radius));
    n = n / max(length(n), 0.001);
    float t = clamp(1.0 - d / bevel, 0.0, 1.0);
    float2 q = c - n * (1.0 - sqrt(1.0 - t * t)) * bend;
    float3 col = wall.eval((q + origin) * map.x + map.yz).rgb;
    float lum = dot(col, float3(0.3, 0.59, 0.11));
    col = mix(float3(lum), col, 1.18);
    col = mix(col, tint.rgb, tint.a);
    float l = dot(n, float2(-0.5, -0.866));
    float rim = 1.0 - smoothstep(0.0, 1.1 * px, abs(d - 0.6 * px));
    float lit = 0.10 + 0.52 * pow(max(l, 0.0), 1.5) + 0.24 * pow(max(-l, 0.0), 2.0);
    col += rim * lit * shine + t * t * t * 0.07 * max(l, 0.0) * shine;
    return half4(half3(clamp(col, 0.0, 1.0)), 1.0);
}
"""

private val Deep = Color(0xFF0B2136)

/**
 * The NexiOS surface: liquid glass, or a solid panel when glass is turned off in Settings.
 * Pass [light] for surfaces that carry dark text.
 */
@Composable
fun Modifier.liquid(corner: Dp = 28.dp, light: Boolean = false): Modifier {
    val shape: CornerBasedShape = RoundedCornerShape(corner)
    if (!GlassStyle.on) return clip(shape).background(if (light) Color(0xFFF2F4F8) else GlassStyle.Solid)
    val index = Prefs.int("wallpaper", Apps.DEFAULT_WALLPAPER)
    LaunchedEffect(index) { Backdrop.load(index) }
    val wall = Backdrop.bitmap
    val strength = GlassStyle.tint / 100f
    val tone = if (light) Color.White else Deep
    val alpha = if (light) 0.56f + 0.4f * strength else 0.14f + 0.62f * strength
    if (wall == null) return backdropBlur(26.dp, corner).clip(shape).background(tone.copy(alpha = alpha + 0.1f)).border(0.7.dp, HairLine, shape)
    val style = GlassStyle.style
    val metrics = screenBounds()
    var origin by remember { mutableStateOf(Offset.Zero) }
    val shader = remember(wall) {
        RuntimeShader(LENS).apply {
            setInputShader("wall", BitmapShader(wall, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP).apply { filterMode = BitmapShader.FILTER_MODE_LINEAR })
        }
    }
    val paint = remember { Paint() }
    return onGloballyPositioned { origin = it.positionOnScreen() }.clip(shape).drawBehind {
        // The wallpaper fills the screen with a centre crop; map this surface onto the same crop.
        val k = maxOf(metrics.width() / wall.width.toFloat(), metrics.height() / wall.height.toFloat())
        val half = size.minDimension / 2f
        shader.setFloatUniform("size", size.width, size.height)
        shader.setFloatUniform("origin", origin.x, origin.y)
        shader.setFloatUniform("map", 1f / k, (wall.width - metrics.width() / k) / 2f, (wall.height - metrics.height() / k) / 2f)
        shader.setFloatUniform("radius", minOf(corner.toPx(), half))
        shader.setFloatUniform("bevel", minOf(20.dp.toPx(), half))
        shader.setFloatUniform("bend", (if (style == 0) 0f else if (style == 1) 26.dp.toPx() else 52.dp.toPx()))
        shader.setFloatUniform("px", 1.dp.toPx())
        shader.setFloatUniform("shine", if (style == 0) 0.45f else if (style == 1) 0.8f else 1f)
        shader.setFloatUniform("tint", tone.red, tone.green, tone.blue, alpha)
        paint.shader = shader
        drawIntoCanvas { it.nativeCanvas.drawRect(0f, 0f, size.width, size.height, paint) }
    }
}

private val HairLine = Brush.linearGradient(listOf(Color.White.copy(alpha = .5f), Color.White.copy(alpha = .08f), Color.White.copy(alpha = .24f)))

/** Glass for windows that float over apps, where the content behind is live rather than wallpaper. */
@Composable
fun Modifier.liveGlass(corner: Dp): Modifier {
    val shape = RoundedCornerShape(corner)
    if (!GlassStyle.on) return clip(shape).background(Color(0xFF14161C))
    return backdropBlur(24.dp, corner).clip(shape)
        .background(Color(0xFF0A111C).copy(alpha = 0.46f + 0.4f * GlassStyle.tint / 100f))
        .border(0.7.dp, HairLine, shape)
}

/**
 * Real backdrop blur for a region of the window, using the same compositor blur regions the
 * platform system UI uses. Falls back to nothing when the window cannot blur.
 */
fun Modifier.backdropBlur(radius: Dp, corner: Dp): Modifier = composed {
    val view = LocalView.current
    var drawable by remember { mutableStateOf<Drawable?>(null) }
    DisposableEffect(view) {
        val listener = object : View.OnAttachStateChangeListener {
            override fun onViewAttachedToWindow(v: View) { drawable = Hidden.blurDrawable(v) }
            override fun onViewDetachedFromWindow(v: View) { drawable = null }
        }
        view.addOnAttachStateChangeListener(listener)
        if (view.isAttachedToWindow) drawable = Hidden.blurDrawable(view)
        onDispose { view.removeOnAttachStateChangeListener(listener) }
    }
    drawBehind {
        val d = drawable ?: return@drawBehind
        Hidden.configureBlur(d, radius.toPx().toInt(), corner.toPx())
        d.setBounds(0, 0, size.width.toInt(), size.height.toInt())
        drawIntoCanvas { d.draw(it.nativeCanvas) }
    }
}

/** The whole display in pixels, whatever part of it this window covers. */
@Composable
internal fun screenBounds(): android.graphics.Rect {
    val ctx = LocalContext.current
    return remember(androidx.compose.ui.platform.LocalConfiguration.current) {
        ctx.getSystemService(android.view.WindowManager::class.java).maximumWindowMetrics.bounds
    }
}

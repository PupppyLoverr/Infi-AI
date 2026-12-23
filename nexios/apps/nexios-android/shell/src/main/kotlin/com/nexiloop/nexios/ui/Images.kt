package com.nexiloop.nexios.ui

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.drawable.AdaptiveIconDrawable
import android.graphics.drawable.Drawable
import android.graphics.drawable.Icon
import android.util.LruCache
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import com.nexiloop.nexios.NexiApp
import com.nexiloop.nexios.R
import java.time.LocalDate

/** Renders app and notification icons to bitmaps once and keeps them in a small cache. */
object Images {
    private const val SIZE = 168
    private val apps = LruCache<String, ImageBitmap>(160)
    private val small = LruCache<String, ImageBitmap>(64)
    private val platformTiles = mapOf(
        "com.android.dialer" to R.drawable.nexi_phone,
        "com.android.messaging" to R.drawable.nexi_messages,
        "com.android.contacts" to R.drawable.nexi_contacts,
        "com.android.camera2" to R.drawable.nexi_camera,
        "com.android.calendar" to R.drawable.nexi_calendar,
        "com.android.stk" to R.drawable.nexi_sim,
        "com.android.settings" to R.drawable.nexi_settings,
        "com.android.documentsui" to R.drawable.nexi_files,
    )

    fun app(pkg: String, component: String = ""): ImageBitmap? {
        val day = if (pkg == "com.android.calendar" || component.endsWith(".CalendarActivity")) LocalDate.now().dayOfMonth else 0
        val key = "$pkg/$component/$day"
        apps.get(key)?.let { return it }
        val ctx: Context = NexiApp.instance
        val d = try {
            val tile = platformTiles[pkg]
            if (tile != null) ctx.getDrawable(tile) ?: return null
            else if (component.isNotEmpty()) {
                ctx.packageManager.getActivityIcon(android.content.ComponentName(pkg, component))
            } else ctx.packageManager.getApplicationIcon(pkg)
        } catch (_: Exception) {
            return null
        }
        val result = if (day == 0) render(d) else {
            val bitmap = Bitmap.createBitmap(SIZE, SIZE, Bitmap.Config.ARGB_8888)
            val canvas = Canvas(bitmap)
            d.setBounds(0, 0, SIZE, SIZE)
            d.draw(canvas)
            val paint = android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG).apply {
                typeface = ctx.resources.getFont(R.font.inter)
                textAlign = android.graphics.Paint.Align.CENTER
                textSize = SIZE * 0.6f
                color = 0xff171923.toInt()
            }
            canvas.drawText(day.toString(), SIZE * .5f, SIZE * .76f, paint)
            bitmap.asImageBitmap()
        }
        return result.also { apps.put(key, it) }
    }

    fun render(d: Drawable, size: Int = SIZE): ImageBitmap {
        val bmp = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)
        if (d is AdaptiveIconDrawable) {
            // Layers are 108 units with a 72 unit safe zone, so they overscan by a quarter each side.
            val o = size / 4
            d.background?.let { it.setBounds(-o, -o, size + o, size + o); it.draw(canvas) }
            d.foreground?.let { it.setBounds(-o, -o, size + o, size + o); it.draw(canvas) }
        } else {
            d.setBounds(0, 0, size, size)
            d.draw(canvas)
        }
        return bmp.asImageBitmap()
    }

    /** A notification's monochrome small icon. */
    fun small(icon: Icon?, pkg: String): ImageBitmap? {
        icon ?: return null
        val key = pkg + icon.toString()
        small.get(key)?.let { return it }
        val ctx: Context = NexiApp.instance
        val d = try {
            icon.loadDrawable(ctx.createPackageContext(pkg, 0)) ?: return null
        } catch (_: Exception) {
            return null
        }
        val bmp = Bitmap.createBitmap(72, 72, Bitmap.Config.ARGB_8888)
        d.setBounds(0, 0, 72, 72)
        d.draw(Canvas(bmp))
        return bmp.asImageBitmap().also { small.put(key, it) }
    }

    fun clear() {
        apps.evictAll()
        small.evictAll()
    }
}

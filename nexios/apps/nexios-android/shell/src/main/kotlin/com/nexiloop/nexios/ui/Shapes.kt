package com.nexiloop.nexios.ui

import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Outline
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.Shape
import androidx.compose.ui.unit.Density
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.LayoutDirection
import kotlin.math.min

/** Rounded rectangle with continuous-curvature corners (smoother than a circular arc). */
class Squircle(private val radius: Dp, private val smooth: Float = 0.6f) : Shape {
    override fun createOutline(size: Size, layoutDirection: LayoutDirection, density: Density): Outline {
        val r = min(with(density) { radius.toPx() }, min(size.width, size.height) / 2f)
        return Outline.Generic(squirclePath(size, r, smooth))
    }
}

fun squirclePath(size: Size, r: Float, smooth: Float = 0.6f): Path {
    val w = size.width
    val h = size.height
    // The curve starts further along the edge than a plain arc would, which removes the visible kink.
    val p = min(r * (1f + smooth), min(w, h) / 2f)
    val c = r * 0.08f
    return Path().apply {
        moveTo(p, 0f)
        lineTo(w - p, 0f)
        cubicTo(w - c, 0f, w, c, w, p)
        lineTo(w, h - p)
        cubicTo(w, h - c, w - c, h, w - p, h)
        lineTo(p, h)
        cubicTo(c, h, 0f, h - c, 0f, h - p)
        lineTo(0f, p)
        cubicTo(0f, c, c, 0f, p, 0f)
        close()
    }
}

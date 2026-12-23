package com.nexiloop.nexios.ui

import android.graphics.drawable.Drawable
import android.view.View
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.composed
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.sys.Hidden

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

/** Frosted panel: backdrop blur, a translucent tint and a light edge that catches the top. */
@Composable
fun Modifier.glass(
    corner: Dp = 28.dp,
    blur: Dp = 28.dp,
    tint: Color = Nexi.colors.glass,
    edge: Boolean = true,
): Modifier {
    val shape = RoundedCornerShape(corner)
    val c = Nexi.colors
    var m = this.backdropBlur(blur, corner).clip(shape).background(tint)
    if (edge) {
        m = m.border(
            0.7.dp,
            Brush.verticalGradient(
                listOf(
                    (if (c.dark) Color.White else Color.White).copy(alpha = if (c.dark) 0.22f else 0.7f),
                    Color.White.copy(alpha = if (c.dark) 0.04f else 0.2f),
                ),
            ),
            shape,
        )
    }
    return m
}

package com.nexiloop.nexios.sys

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.R
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons

@Composable
fun LinkHero(modifier: Modifier, live: Boolean) {
    Box(modifier, Alignment.Center) {
        Box(Modifier.aspectRatio(1.8f, matchHeightConstraintsFirst = true)) {
            Image(painterResource(R.drawable.link_devices), null, Modifier.fillMaxSize())
            if (live) {
                Box(Modifier.align(Alignment.TopEnd).size(36.dp).background(Color(0xFF23BC59), CircleShape), Alignment.Center) {
                    Icon(Icons.Check, Color.White, 20.dp)
                }
            }
        }
    }
}

@Composable
fun ScanFrame(modifier: Modifier, color: Color) = Canvas(modifier) {
    val r = size.minDimension * 0.14f
    val len = size.minDimension * 0.10f
    val s = Stroke(size.minDimension * 0.014f, cap = StrokeCap.Round)
    for (q in 0..3) {
        val path = Path()
        val fx = if (q % 2 == 0) 1f else -1f
        val fy = if (q < 2) 1f else -1f
        val ox = if (fx > 0) 0f else size.width
        val oy = if (fy > 0) 0f else size.height
        path.moveTo(ox, oy + fy * (r + len))
        path.lineTo(ox, oy + fy * r)
        path.quadraticTo(ox, oy, ox + fx * r, oy)
        path.lineTo(ox + fx * (r + len), oy)
        drawPath(path, color, style = s)
    }
}

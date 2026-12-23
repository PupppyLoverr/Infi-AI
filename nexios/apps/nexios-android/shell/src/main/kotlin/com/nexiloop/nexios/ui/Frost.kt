package com.nexiloop.nexios.ui

import android.graphics.BitmapFactory
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.blur
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.home.Apps
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/** A tiny wallpaper sample for translucent surfaces. Never snapshot app content. */
@Composable
fun Frost(progress: Float) {
    val ctx = LocalContext.current
    val res = Apps.wallpapers.getOrNull(Prefs.int("wallpaper", 5))?.second ?: return
    val sample by produceState<ImageBitmap?>(null, res) {
        value = withContext(Dispatchers.IO) {
            BitmapFactory.decodeResource(ctx.resources, res, BitmapFactory.Options().apply { inSampleSize = 32 })?.asImageBitmap()
        }
    }
    if (progress > 0f) sample?.let {
        Image(it, null, Modifier.fillMaxSize().blur(24.dp), contentScale = ContentScale.Crop, alpha = progress.coerceIn(0f, 1f))
    }
}

package com.nexiloop.nexios.ui

import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import com.nexiloop.nexios.home.Apps

/** The softened wallpaper behind full-screen panels. Never a snapshot of app content. */
@Composable
fun Frost(progress: Float) {
    val index = Prefs.int("wallpaper", Apps.DEFAULT_WALLPAPER)
    LaunchedEffect(index) { Backdrop.load(index) }
    val wall = Backdrop.haze ?: return
    val image = remember(wall) { wall.asImageBitmap() }
    if (progress > 0f) Image(image, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop, alpha = progress.coerceIn(0f, 1f))
}

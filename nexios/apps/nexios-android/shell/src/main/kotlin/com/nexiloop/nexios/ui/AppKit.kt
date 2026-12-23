package com.nexiloop.nexios.ui

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp

// Building blocks shared by the NexiOS apps.

val appTitleInset: Dp
    @Composable get() = if (androidx.compose.ui.platform.LocalConfiguration.current.screenHeightDp >= 700) 48.dp else 10.dp

@Composable
fun RoundButton(icon: NexiIcon, bg: Color, fg: Color, size: Dp = 72.dp, onClick: () -> Unit) {
    Box(Modifier.size(size).clip(CircleShape).background(bg).pressable(scaleTo = 0.9f, haptic = true, onClick = onClick), contentAlignment = Alignment.Center) {
        Icon(icon, fg, size * 0.38f)
    }
}

@Composable
fun PillButton(text: String, bg: Color, fg: Color, modifier: Modifier = Modifier, onClick: () -> Unit) {
    Box(
        modifier.height(56.dp).clip(CircleShape).background(bg).pressable(scaleTo = 0.95f, haptic = true, onClick = onClick).padding(horizontal = 26.dp),
        contentAlignment = Alignment.Center,
    ) { T(text, Nexi.type.headline, fg) }
}

@Composable
fun Empty(icon: NexiIcon, title: String, sub: String) {
    val c = Nexi.colors
    androidx.compose.foundation.layout.BoxWithConstraints(Modifier.fillMaxSize(), Alignment.Center) {
        val compact = maxHeight < 300.dp
        Column(Modifier.widthIn(max = 390.dp).padding(horizontal = 28.dp).padding(bottom = if (compact) 0.dp else 86.dp),
            horizontalAlignment = Alignment.CenterHorizontally) {
            if (!compact) Box(Modifier.size(86.dp).clip(Squircle(28.dp)).background(c.surface), contentAlignment = Alignment.Center) {
                Icon(icon, c.accent, 36.dp)
            }
            T(title, Nexi.type.headline, modifier = Modifier.padding(top = if (compact) 0.dp else 18.dp))
            T(sub, Nexi.type.body, c.textDim, Modifier.padding(top = 4.dp), align = androidx.compose.ui.text.style.TextAlign.Center)
        }
    }
}

@Composable
fun Sheet(onDismiss: () -> Unit, content: @Composable () -> Unit) {
    val c = Nexi.colors
    var shown by remember { mutableStateOf(false) }
    LaunchedEffect(Unit) { shown = true }
    val p by animateFloatAsState(if (shown) 1f else 0f, Motion.smooth(), label = "sheet")
    Box(Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.5f * p)).pressable(scaleTo = 1f, onClick = onDismiss), contentAlignment = Alignment.BottomCenter) {
        Column(
            Modifier.imePadding().navigationBarsPadding().padding(10.dp).widthIn(max = 540.dp).fillMaxWidth()
                .graphicsLayer { translationY = (1f - p) * 500.dp.toPx() }
                .clip(Squircle(36.dp)).background(c.surfaceHigh).pressable(scaleTo = 1f) {}.padding(20.dp),
        ) { content() }
    }
}

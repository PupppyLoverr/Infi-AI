package com.nexiloop.nexios.ui

import androidx.compose.ui.unit.sp
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.border
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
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
import androidx.compose.ui.draw.shadow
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

/** The raised, slightly see-through surface that floating bars and round buttons share. */
@Composable
fun Modifier.floating(shape: androidx.compose.ui.graphics.Shape = CircleShape): Modifier {
    val c = Nexi.colors
    val clear = GlassStyle.on
    return shadow(if (c.dark) 0.dp else 14.dp, shape, ambientColor = Color.Black.copy(alpha = .16f), spotColor = Color.Black.copy(alpha = .16f)).clip(shape)
        .background(if (c.dark) (if (clear) Color(0xF01A1B1F) else Color(0xFF242832)) else if (clear) Color(0xF5FFFFFF) else Color.White)
        .then(if (c.dark) Modifier.border(.8.dp, Color.White.copy(alpha = .16f), shape) else Modifier)
}

/** The floating bar that switches between an app's main pages, with the app's main action detached beside it. */
@Composable
fun TabBar(tabs: List<Pair<NexiIcon, String>>, selected: Int, modifier: Modifier = Modifier, action: Pair<NexiIcon, () -> Unit>? = null, tint: Color = Nexi.colors.accent, onSelect: (Int) -> Unit) {
    val c = Nexi.colors
    Row(modifier.padding(horizontal = 18.dp).padding(bottom = 10.dp).widthIn(max = 96.dp * tabs.size + 130.dp).fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(9.dp), verticalAlignment = Alignment.CenterVertically) {
        Row(Modifier.weight(1f).height(62.dp).floating().padding(5.dp)) {
            tabs.forEachIndexed { i, (icon, label) ->
                val color = if (i == selected) tint else c.text
                Column(
                    Modifier.weight(1f).fillMaxHeight().clip(CircleShape).background(if (i == selected) c.text.copy(alpha = .09f) else Color.Transparent)
                        .pressable(haptic = true) { onSelect(i) },
                    verticalArrangement = Arrangement.Center, horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    Icon(icon, color, 21.dp)
                    T(label, Nexi.type.caption.copy(fontSize = 10.5.sp, lineHeight = 13.sp, fontWeight = androidx.compose.ui.text.font.FontWeight(620)), color, Modifier.padding(top = 2.dp), maxLines = 1)
                }
            }
        }
        action?.let { (icon, run) ->
            Box(Modifier.size(62.dp).floating().pressable(scaleTo = .9f, haptic = true, onClick = run), Alignment.Center) { Icon(icon, c.text, 24.dp) }
        }
    }
}

@Composable
fun Segmented(names: List<String>, selected: Int, modifier: Modifier = Modifier, onSelect: (Int) -> Unit) {
    val c = Nexi.colors
    Row(modifier.fillMaxWidth().height(42.dp).clip(CircleShape).background(c.text.copy(alpha = .07f)).padding(3.dp)) {
        names.forEachIndexed { i, name ->
            Box(
                Modifier.weight(1f).height(36.dp).clip(CircleShape).background(if (i == selected) (if (c.dark) c.glassHigh else c.surface) else Color.Transparent)
                    .pressable { onSelect(i) },
                Alignment.Center,
            ) { T(name, Nexi.type.label, if (i == selected) c.text else c.textDim) }
        }
    }
}

@Composable
fun SearchField(value: String, onChange: (String) -> Unit, hint: String, modifier: Modifier = Modifier) {
    val c = Nexi.colors
    Row(modifier.fillMaxWidth().height(48.dp).clip(CircleShape).background(c.text.copy(alpha = .07f)).padding(horizontal = 16.dp), verticalAlignment = Alignment.CenterVertically) {
        Icon(Icons.Search, c.textDim, 19.dp)
        Box(Modifier.weight(1f).padding(start = 10.dp)) {
            if (value.isEmpty()) T(hint, Nexi.type.body, c.textFaint)
            androidx.compose.foundation.text.BasicTextField(value, onChange, Modifier.fillMaxWidth(), singleLine = true,
                textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = androidx.compose.ui.graphics.SolidColor(c.accent),
                keyboardOptions = androidx.compose.foundation.text.KeyboardOptions(imeAction = androidx.compose.ui.text.input.ImeAction.Search))
        }
        if (value.isNotEmpty()) Box(Modifier.size(40.dp).pressable { onChange("") }, Alignment.Center) { Icon(Icons.Close, c.textDim, 18.dp) }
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

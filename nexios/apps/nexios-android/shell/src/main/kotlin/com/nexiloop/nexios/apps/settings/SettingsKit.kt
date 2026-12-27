package com.nexiloop.nexios.apps.settings

import androidx.compose.ui.unit.sp
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.text.input.VisualTransformation
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiIcon
import com.nexiloop.nexios.ui.NexiSlider
import com.nexiloop.nexios.ui.NexiSwitch
import com.nexiloop.nexios.ui.RoundButton
import com.nexiloop.nexios.ui.Sheet
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable

// Layout pieces every Settings page is built from.

@Composable
fun Screen(title: String, onBack: (() -> Unit)?, action: (@Composable () -> Unit)? = null,
    state: androidx.compose.foundation.lazy.LazyListState = androidx.compose.foundation.lazy.rememberLazyListState(),
    content: LazyListScope.() -> Unit) {
    val c = Nexi.colors
    LazyColumn(
        Modifier.fillMaxSize().background(c.bg).statusBarsPadding(),
        state = state,
        contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 12.dp, bottom = 16.dp),
    ) {
        item {
            Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
                if (onBack != null) RoundButton(Icons.ChevronLeft, c.surface, c.text, 44.dp, onBack)
                Spacer(Modifier.weight(1f))
                action?.invoke()
            }
            T(title, Nexi.type.display, modifier = Modifier.padding(start = 6.dp, top = 14.dp, bottom = 10.dp))
        }
        content()
        item { Spacer(Modifier.navigationBarsPadding().height(24.dp)) }
    }
}

@Composable
fun Label(text: String) = T(text, Nexi.type.label, Nexi.colors.textDim, Modifier.padding(start = 10.dp, top = 18.dp, bottom = 8.dp))

@Composable
fun Hint(text: String) = T(text, Nexi.type.caption, Nexi.colors.textFaint, Modifier.padding(start = 10.dp, end = 10.dp, top = 8.dp))

@Composable
fun Group(content: @Composable () -> Unit) {
    Column(Modifier.fillMaxWidth().clip(Squircle(28.dp)).background(Nexi.colors.surface).padding(vertical = 4.dp)) { content() }
}

fun LazyListScope.group(label: String? = null, content: @Composable () -> Unit) = item {
    if (label != null) Label(label) else Spacer(Modifier.height(12.dp))
    Group(content)
}

@Composable
fun Tile(icon: NexiIcon, tint: Color) {
    Box(Modifier.size(32.dp).clip(Squircle(10.dp)).background(tint), contentAlignment = Alignment.Center) { Icon(icon, Color.White, 18.dp) }
}

@Composable
fun Item(
    title: String,
    sub: String? = null,
    icon: NexiIcon? = null,
    tint: Color = Nexi.colors.accent,
    image: ImageBitmap? = null,
    value: String? = null,
    chevron: Boolean = false,
    danger: Boolean = false,
    onClick: (() -> Unit)? = null,
    trailing: (@Composable () -> Unit)? = null,
) {
    val c = Nexi.colors
    // A value too long to sit beside its title drops underneath it instead.
    val long = value != null && value.length > 26
    val sub = if (long) value else sub
    val value = if (long) null else value
    Row(
        Modifier.fillMaxWidth().heightIn(min = 56.dp)
            .then(if (onClick != null) Modifier.pressable(scaleTo = 0.98f, onClick = onClick) else Modifier)
            .padding(horizontal = 16.dp, vertical = 9.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        if (image != null) { Image(image, null, Modifier.size(38.dp)); Spacer(Modifier.width(14.dp)) }
        else if (icon != null) { Tile(icon, tint); Spacer(Modifier.width(14.dp)) }
        Column(Modifier.weight(1f)) {
            T(title, Nexi.type.body.copy(fontSize = 16.5.sp, fontWeight = androidx.compose.ui.text.font.FontWeight(550)), if (danger) c.danger else c.text, maxLines = 1)
            if (!sub.isNullOrEmpty()) T(sub, Nexi.type.label, c.textDim, Modifier.padding(top = 2.dp), maxLines = 2)
        }
        if (value != null) T(value, Nexi.type.body, c.textDim, Modifier.padding(start = 12.dp), maxLines = 1)
        trailing?.let { Box(Modifier.padding(start = 12.dp)) { it() } }
        if (chevron) Icon(Icons.ChevronRight, c.textFaint, 18.dp, Modifier.padding(start = 6.dp))
    }
}

@Composable
fun Toggle(title: String, on: Boolean, sub: String? = null, icon: NexiIcon? = null, tint: Color = Nexi.colors.accent, onChange: (Boolean) -> Unit) =
    Item(title, sub, icon, tint, trailing = { NexiSwitch(on, onChange) })

@Composable
fun Slide(icon: NexiIcon, title: String, value: Float, onChange: (Float) -> Unit) {
    val c = Nexi.colors
    Column(Modifier.padding(horizontal = 16.dp, vertical = 8.dp)) {
        T(title, Nexi.type.label, c.textDim, Modifier.padding(bottom = 8.dp))
        NexiSlider(value, onChange, height = 44.dp, corner = 16.dp, track = c.surfaceHigh, fill = c.accent) {
            Icon(icon, if (value > 0.14f) c.onAccent else c.textDim, 18.dp, Modifier.padding(start = 14.dp))
        }
    }
}

@Composable
fun Segments(options: List<String>, selected: Int, onSelect: (Int) -> Unit) {
    val c = Nexi.colors
    Row(Modifier.padding(horizontal = 12.dp, vertical = 6.dp).fillMaxWidth().clip(Squircle(16.dp)).background(c.surfaceHigh).padding(4.dp)) {
        options.forEachIndexed { i, o ->
            Box(
                Modifier.weight(1f).height(38.dp).clip(Squircle(13.dp)).background(if (i == selected) (if (c.dark) c.glassHigh else c.surface) else Color.Transparent)
                    .pressable(scaleTo = 0.96f, haptic = true) { onSelect(i) },
                contentAlignment = Alignment.Center,
            ) { T(o, Nexi.type.label, if (i == selected) c.text else c.textDim) }
        }
    }
}

/** Bottom sheet that picks one option from a short list. */
@Composable
fun Choice(title: String, options: List<String>, selected: Int, onDismiss: () -> Unit, onPick: (Int) -> Unit) {
    val c = Nexi.colors
    Sheet(onDismiss) {
        T(title, Nexi.type.title, modifier = Modifier.padding(start = 4.dp, bottom = 10.dp))
        options.forEachIndexed { i, o ->
            Row(
                Modifier.fillMaxWidth().height(50.dp).clip(Squircle(16.dp)).pressable(scaleTo = 0.98f) { onPick(i); onDismiss() }.padding(horizontal = 6.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                T(o, Nexi.type.body, if (i == selected) c.accent else c.text, Modifier.weight(1f))
                if (i == selected) Icon(Icons.Check, c.accent, 20.dp)
            }
        }
    }
}

@Composable
fun Field(value: String, onChange: (String) -> Unit, hint: String, password: Boolean = false, modifier: Modifier = Modifier, fill: Color = Nexi.colors.surface) {
    val c = Nexi.colors
    Box(modifier.fillMaxWidth().height(52.dp).clip(Squircle(16.dp)).background(fill).padding(horizontal = 16.dp), contentAlignment = Alignment.CenterStart) {
        if (value.isEmpty()) T(hint, Nexi.type.body, c.textFaint)
        BasicTextField(
            value, onChange, Modifier.fillMaxWidth(), singleLine = true,
            textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = SolidColor(c.accent),
            visualTransformation = if (password) PasswordVisualTransformation() else VisualTransformation.None,
            keyboardOptions = if (password) KeyboardOptions(keyboardType = KeyboardType.Password) else KeyboardOptions.Default,
        )
    }
}

@Composable
fun Confirm(title: String, text: String, action: String, onDismiss: () -> Unit, onConfirm: () -> Unit) {
    val c = Nexi.colors
    Sheet(onDismiss) {
        T(title, Nexi.type.title, modifier = Modifier.padding(start = 4.dp))
        T(text, Nexi.type.body, c.textDim, Modifier.padding(start = 4.dp, top = 6.dp, bottom = 18.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            com.nexiloop.nexios.ui.PillButton("Cancel", c.surface, c.text, Modifier.weight(1f), onDismiss)
            com.nexiloop.nexios.ui.PillButton(action, c.danger, Color.White, Modifier.weight(1f)) { onConfirm(); onDismiss() }
        }
    }
}

@Composable
fun Dot(color: Color) = Box(Modifier.size(10.dp).clip(CircleShape).background(color))

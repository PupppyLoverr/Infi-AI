package com.nexiloop.nexios.ui

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.animateColorAsState
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.waitForUpOrCancellation
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicText
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.composed
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.launch

@Composable
fun T(
    text: String,
    style: TextStyle = Nexi.type.body,
    color: Color = Nexi.colors.text,
    modifier: Modifier = Modifier,
    maxLines: Int = Int.MAX_VALUE,
    align: TextAlign? = null,
) {
    BasicText(
        text = text,
        modifier = modifier,
        style = if (align != null) style.copy(color = color, textAlign = align) else style.copy(color = color),
        maxLines = maxLines,
        overflow = TextOverflow.Ellipsis,
    )
}

/** Tap target that shrinks under the finger with a spring and can also report long presses. */
fun Modifier.pressable(
    enabled: Boolean = true,
    scaleTo: Float = 0.94f,
    haptic: Boolean = false,
    onLongClick: (() -> Unit)? = null,
    onClick: () -> Unit,
): Modifier = composed {
    val scale = remember { Animatable(1f) }
    val scope = rememberCoroutineScope()
    val click by rememberUpdatedState(onClick)
    val long by rememberUpdatedState(onLongClick)
    val feedback = LocalHapticFeedback.current
    this
        .graphicsLayer { scaleX = scale.value; scaleY = scale.value }
        .pointerInput(enabled) {
            if (!enabled) return@pointerInput
            detectTapGestures(
                onPress = {
                    scope.launch { scale.animateTo(scaleTo, Motion.snappy()) }
                    tryAwaitRelease()
                    scope.launch { scale.animateTo(1f, Motion.bouncy()) }
                },
                onLongPress = long?.let { l ->
                    {
                        feedback.performHapticFeedback(HapticFeedbackType.LongPress)
                        l()
                    }
                },
                onTap = {
                    if (haptic) feedback.performHapticFeedback(HapticFeedbackType.TextHandleMove)
                    click()
                },
            )
        }
}

@Composable
fun NexiSwitch(checked: Boolean, onChange: (Boolean) -> Unit, modifier: Modifier = Modifier) {
    val c = Nexi.colors
    val track by animateColorAsState(if (checked) Color(0xFF32C759) else if (c.dark) Color(0xFF3A3B40) else Color(0xFFDDDEE3), Motion.snappy(), label = "track")
    val x by animateFloatAsState(if (checked) 1f else 0f, Motion.bouncy(), label = "thumb")
    Box(
        modifier
            .size(52.dp, 31.dp)
            .clip(CircleShape)
            .background(track)
            .pressable(scaleTo = 0.96f, haptic = true) { onChange(!checked) }
            .padding(2.5.dp),
    ) {
        Box(
            Modifier
                .offset(x = 21.dp * x)
                .size(26.dp)
                .clip(CircleShape)
                .background(Color.White),
        )
    }
}

/** Thick slider used for brightness and volume: the whole track is the handle. */
@Composable
fun NexiSlider(
    value: Float,
    onChange: (Float) -> Unit,
    modifier: Modifier = Modifier,
    height: Dp = 52.dp,
    corner: Dp = 20.dp,
    track: Color = Nexi.colors.glassHigh,
    fill: Color = Color.White,
    content: @Composable () -> Unit = {},
) {
    var width by remember { mutableFloatStateOf(1f) }
    val current by rememberUpdatedState(value)
    val change by rememberUpdatedState(onChange)
    Box(
        modifier
            .fillMaxWidth()
            .height(height)
            .clip(RoundedCornerShape(corner))
            .background(track)
            .onSizeChanged { width = it.width.toFloat().coerceAtLeast(1f) }
            .pointerInput(Unit) {
                awaitEachGesture {
                    val down = awaitFirstDown()
                    change((down.position.x / width).coerceIn(0f, 1f))
                    waitForUpOrCancellation()
                }
            }
            .pointerInput(Unit) {
                detectHorizontalDragGestures { ch, dx ->
                    ch.consume()
                    change((current + dx / width).coerceIn(0f, 1f))
                }
            },
        contentAlignment = Alignment.CenterStart,
    ) {
        Box(Modifier.fillMaxHeight().fillMaxWidth(value.coerceIn(0f, 1f)).background(fill))
        content()
    }
}

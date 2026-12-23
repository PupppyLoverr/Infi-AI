package com.nexiloop.nexios.sys

import android.app.KeyguardManager
import android.content.Context
import androidx.compose.animation.core.Animatable
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.input.pointer.positionChanged
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.ui.Motion
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeoutOrNull
import kotlin.math.abs

/**
 * The gesture pill along the bottom edge. Swipe up to go home, swipe up and pause for recent apps,
 * swipe sideways to return to the previous app. Back stays the platform's edge swipe.
 */
object GestureBar {
    const val HEIGHT_DP = 20

    @Composable
    fun Content() {
        val ctx = LocalContext.current
        val haptic = LocalHapticFeedback.current
        val scope = rememberCoroutineScope()
        val stretch = remember { Animatable(0f) }
        Box(
            Modifier.fillMaxSize().pointerInput(Unit) {
                val swipe = 36.dp.toPx()
                val hold = 96.dp.toPx()
                awaitEachGesture {
                    val down = awaitFirstDown(requireUnconsumed = false)
                    if (locked(ctx)) return@awaitEachGesture
                    var at = down.position
                    var done = false
                    var waited = 0
                    while (true) {
                        // No movement for a moment while lifted clear of the edge means "show recents".
                        val ev = withTimeoutOrNull(220) { awaitPointerEvent() }
                        if (ev == null) {
                            waited += 220
                            // Pressing and holding the pill itself saves the screen to Nexi Space.
                            if (waited >= 440 && (at - down.position).getDistance() < swipe / 2) {
                                haptic.performHapticFeedback(HapticFeedbackType.LongPress)
                                com.nexiloop.nexios.apps.space.Space.captureScreen(ctx)
                                done = true
                                break
                            }
                            if (down.position.y - at.y > hold) {
                                haptic.performHapticFeedback(HapticFeedbackType.LongPress)
                                Tasks.showRecents(ctx)
                                done = true
                                break
                            }
                            continue
                        }
                        val c = ev.changes.firstOrNull { it.id == down.id } ?: break
                        if (c.positionChanged()) waited = 0
                        at = c.position
                        c.consume()
                        val up = (down.position.y - at.y).coerceAtLeast(0f)
                        scope.launch { stretch.snapTo((up / hold).coerceAtMost(1f)) }
                        if (!c.pressed) break
                    }
                    scope.launch { stretch.animateTo(0f, Motion.snappy()) }
                    if (done) {
                        // Swallow the rest of this touch.
                        while (true) { if (awaitPointerEvent().changes.none { it.pressed }) break }
                        return@awaitEachGesture
                    }
                    val dx = at.x - down.position.x
                    val up = down.position.y - at.y
                    when {
                        abs(dx) > swipe * 2 && abs(dx) > up * 1.5f -> Tasks.previous(ctx)
                        up > swipe -> Tasks.home(ctx)
                    }
                }
            },
            contentAlignment = Alignment.BottomCenter,
        ) {
            Box(
                Modifier.padding(bottom = 7.dp).size(118.dp, 5.dp)
                    .graphicsLayer { scaleX = 1f + stretch.value * 0.22f; alpha = 1f - stretch.value * 0.3f }
                    .background(Color.White.copy(alpha = 0.92f), CircleShape)
                    .border(0.5.dp, Color.Black.copy(alpha = 0.22f), CircleShape),
            )
        }
    }

    private fun locked(ctx: Context) = ctx.getSystemService(KeyguardManager::class.java).isKeyguardLocked
}

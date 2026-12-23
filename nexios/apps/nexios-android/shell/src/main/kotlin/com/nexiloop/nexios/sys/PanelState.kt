package com.nexiloop.nexios.sys

import androidx.compose.animation.core.AnimationState
import androidx.compose.animation.core.animateTo
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.platform.AndroidUiDispatcher
import com.nexiloop.nexios.ui.Motion
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.launch

/** Shared open/close state of the pull-down panel. 0 is closed, 1 is fully open. */
object PanelState {
    const val NOTIFICATIONS = 0
    const val CONTROLS = 1

    class Progress {
        var value by mutableFloatStateOf(0f)
            internal set
    }

    val progress = Progress()
    var page by mutableIntStateOf(CONTROLS)
    /** True from the first drag pixel until the close animation has finished. */
    var attached by mutableStateOf(false); private set
    var travelPx = 900f
    private val scope = CoroutineScope(SupervisorJob() + AndroidUiDispatcher.Main)
    private var settling: Job? = null

    fun begin(startPage: Int) {
        if (!attached) page = startPage
        attached = true
    }

    /** Follows the finger directly, with no animation in between. */
    fun dragBy(dy: Float) {
        settling?.cancel()
        attached = true
        progress.value = (progress.value + dy / travelPx).coerceIn(0f, 1f)
    }

    fun release(velocity: Float) {
        val open = if (kotlin.math.abs(velocity) > 600f) velocity > 0 else progress.value > 0.4f
        settle(open, velocity / travelPx)
    }

    fun open(startPage: Int = page) {
        begin(startPage)
        settle(true, 0f)
    }

    fun close() = settle(false, 0f)

    private fun settle(open: Boolean, v: Float) {
        settling?.cancel()
        settling = scope.launch {
            AnimationState(progress.value, v).animateTo(if (open) 1f else 0f, Motion.smooth()) {
                progress.value = value.coerceIn(0f, 1f)
            }
            if (!open) attached = false
        }
    }
}

package com.nexiloop.nexios.sys

import android.graphics.Rect
import android.view.CompositionSamplingListener
import android.view.View

/** Samples the brightness of what is drawn under the status bar so its icons can flip colour. */
class LumaSampler(private val view: View) : CompositionSamplingListener(view.context.mainExecutor) {
    private var registered = false

    override fun onSampleCollected(medianLuma: Float) {
        // Hysteresis keeps the icons from flickering on mid-grey content.
        if (BarEnv.darkIcons && medianLuma < 0.52f) BarEnv.darkIcons = false
        else if (!BarEnv.darkIcons && medianLuma > 0.66f) BarEnv.darkIcons = true
    }

    fun start(area: Rect) {
        stop()
        val stop = Hidden.surfaceControl(view) ?: return
        Hidden.tryOr(Unit) {
            register(this, view.display?.displayId ?: 0, stop, area)
            registered = true
        }
    }

    fun stop() {
        if (registered) Hidden.tryOr(Unit) { unregister(this) }
        registered = false
    }
}

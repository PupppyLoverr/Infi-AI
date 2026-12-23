package com.nexiloop.nexios.sys

import android.content.Context
import android.graphics.PixelFormat
import android.view.Gravity
import android.view.WindowManager
import androidx.compose.runtime.Composable
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.platform.ViewCompositionStrategy
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleOwner
import androidx.lifecycle.LifecycleRegistry
import androidx.lifecycle.ViewModelStore
import androidx.lifecycle.ViewModelStoreOwner
import androidx.lifecycle.setViewTreeLifecycleOwner
import androidx.lifecycle.setViewTreeViewModelStoreOwner
import androidx.savedstate.SavedStateRegistry
import androidx.savedstate.SavedStateRegistryController
import androidx.savedstate.SavedStateRegistryOwner
import androidx.savedstate.setViewTreeSavedStateRegistryOwner

/** A system window that hosts Compose content outside of an Activity. */
class ComposeOverlay(
    private val context: Context,
    val params: WindowManager.LayoutParams,
    content: @Composable () -> Unit,
) : LifecycleOwner, SavedStateRegistryOwner, ViewModelStoreOwner {
    private val wm = context.getSystemService(WindowManager::class.java)
    private val registry = LifecycleRegistry(this)
    private val saved = SavedStateRegistryController.create(this)
    override val lifecycle: Lifecycle get() = registry
    override val savedStateRegistry: SavedStateRegistry get() = saved.savedStateRegistry
    override val viewModelStore = ViewModelStore()

    /** Called for touches that land outside this window (needs FLAG_WATCH_OUTSIDE_TOUCH). */
    var onOutsideTouch: (() -> Unit)? = null
    var onTouchPhase: ((Int) -> Unit)? = null
    /** Called for the back key when the window is focusable. Return true to consume. */
    var onBack: (() -> Boolean)? = null

    private val compose = ComposeView(context).apply {
        setViewCompositionStrategy(ViewCompositionStrategy.DisposeOnDetachedFromWindow)
        setContent(content)
    }

    val view: android.view.View = object : android.widget.FrameLayout(context) {
        init { addView(compose, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT)) }

        override fun dispatchTouchEvent(ev: android.view.MotionEvent): Boolean {
            if (ev.actionMasked == android.view.MotionEvent.ACTION_OUTSIDE) {
                onOutsideTouch?.invoke()
                return false
            }
            onTouchPhase?.invoke(ev.actionMasked)
            return super.dispatchTouchEvent(ev)
        }

        override fun dispatchKeyEvent(event: android.view.KeyEvent): Boolean {
            if (event.keyCode == android.view.KeyEvent.KEYCODE_BACK && event.action == android.view.KeyEvent.ACTION_UP) {
                if (onBack?.invoke() == true) return true
            }
            return super.dispatchKeyEvent(event)
        }
    }
    var attached = false
        private set

    init {
        saved.performRestore(null)
        registry.currentState = Lifecycle.State.CREATED
        view.setViewTreeLifecycleOwner(this)
        view.setViewTreeSavedStateRegistryOwner(this)
        view.setViewTreeViewModelStoreOwner(this)
    }

    fun show() {
        if (attached) return
        wm.addView(view, params)
        attached = true
        registry.currentState = Lifecycle.State.RESUMED
    }

    fun hide() {
        if (!attached) return
        registry.currentState = Lifecycle.State.CREATED
        wm.removeViewImmediate(view)
        attached = false
    }

    fun update() {
        if (attached) wm.updateViewLayout(view, params)
    }

    companion object {
        fun params(
            type: Int,
            width: Int = WindowManager.LayoutParams.MATCH_PARENT,
            height: Int = WindowManager.LayoutParams.MATCH_PARENT,
            flags: Int = 0,
            gravity: Int = Gravity.TOP or Gravity.START,
            title: String,
        ) = WindowManager.LayoutParams(width, height, type, flags, PixelFormat.TRANSLUCENT).apply {
            this.gravity = gravity
            this.title = title
            layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
            fitInsetsTypes = 0
        }
    }
}

package com.nexiloop.nexios.sys

import android.app.NotificationManager
import android.app.Service
import android.content.BroadcastReceiver
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.res.Configuration
import android.graphics.Rect
import android.graphics.Region
import android.os.IBinder
import android.provider.Settings
import android.util.Log
import com.nexiloop.nexios.ui.Prefs
import android.view.WindowInsets
import android.view.WindowManager
import androidx.compose.runtime.snapshotFlow
import com.nexiloop.nexios.ui.NexiTheme
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.launch

/**
 * The NexiOS system UI process: owns the status bar and Nexi Dynamic window and the pull-down
 * panel window, and keeps the stock bar and shade switched off while it is alive. If this process
 * dies the platform clears those flags by itself, so the device never ends up without a status bar.
 */
class ShellService : Service() {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private lateinit var bar: ComposeOverlay
    private lateinit var panel: ComposeOverlay
    private lateinit var gestures: ComposeOverlay
    private var sampler: LumaSampler? = null

    private val receiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) {
            when (intent.action) {
                Intent.ACTION_CLOSE_SYSTEM_DIALOGS -> { PanelState.close(); Island.expanded = false }
                Intent.ACTION_BOOT_COMPLETED -> { LockLauncher.onBootCompleted(context); com.nexiloop.nexios.apps.call.Calls.claimRole(context) }
                Intent.ACTION_SCREEN_OFF -> { PanelState.close(); Island.expanded = false; LockLauncher.onScreenOff(context) }
                Intent.ACTION_POWER_CONNECTED -> Island.flash(IslandItem("charge", IslandKind.Event, com.nexiloop.nexios.ui.Icons.Bolt, "Charging", short = "${Sys.batteryLevel}%"))
            }
        }
    }

    override fun onBind(intent: Intent?): IBinder? = null
    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int = START_STICKY

    override fun onCreate() {
        super.onCreate()
        Sys.start(this)
        grantNotificationAccess()
        useGestureNavigation()
        markProvisioned()
        Media.start(this)
        disableStockBar()
        BarEnv.heightPx = Hidden.dimen(this, "status_bar_height", 28)

        bar = ComposeOverlay(this, barParams()) { NexiTheme(dark = true) { BarContent() } }
        panel = ComposeOverlay(this, panelParams()) { NexiTheme { PanelContent() } }
        panel.onBack = { PanelState.close(); true }
        bar.onOutsideTouch = { if (Island.items.firstOrNull()?.ringing != true) Island.expanded = false }
        bar.onTouchPhase = { a ->
            val t = a != android.view.MotionEvent.ACTION_UP && a != android.view.MotionEvent.ACTION_CANCEL
            if (t != BarEnv.tracking) { BarEnv.tracking = t; BarEnv.trackingState = t; bar.view.requestLayout() }
        }

        bar.view.setOnApplyWindowInsetsListener { _, insets ->
            val cutout = insets.displayCutout
            BarEnv.cutout = cutout?.boundingRectTop?.takeIf { !it.isEmpty }?.let { safe ->
                val bounds = android.graphics.RectF()
                cutout.cutoutPath?.computeBounds(bounds, true)
                val camera = Rect().also { bounds.roundOut(it) }
                if (!camera.isEmpty && safe.contains(camera)) camera else safe
            }
            insets
        }
        addInsetsProbe()
        Hidden.setTouchableRegion(bar.view) {
            Region().apply {
                if (BarEnv.tracking) op(Rect(0, 0, bar.view.width, bar.view.height), Region.Op.UNION)
                if (BarEnv.visible) op(Rect(0, 0, bar.view.width, BarEnv.heightPx), Region.Op.UNION)
                if (!BarEnv.islandRect.isEmpty) op(BarEnv.islandRect, Region.Op.UNION)
                if (!BarEnv.bubbleRect.isEmpty) op(BarEnv.bubbleRect, Region.Op.UNION)
            }
        }
        BarEnv.onRegionChanged = { bar.view.requestLayout() }
        show(bar)
        gestures = ComposeOverlay(this, gestureParams()) { NexiTheme { GestureBar.Content() } }
        show(gestures)
        Windows.start(this)
        Privacy.start(this)
        Shelf.start(this, bar.view)
        Link.start(this)
        bar.view.post {
            sampler = LumaSampler(bar.view).also { it.start(Rect(0, 0, bar.view.width, BarEnv.heightPx)) }
        }

        registerReceiver(receiver, IntentFilter().apply {
            addAction(Intent.ACTION_CLOSE_SYSTEM_DIALOGS)
            addAction(Intent.ACTION_SCREEN_OFF)
            addAction(Intent.ACTION_BOOT_COMPLETED)
            addAction(Intent.ACTION_POWER_CONNECTED)
        }, Context.RECEIVER_EXPORTED)

        scope.launch {
            snapshotFlow { PanelState.attached to BarEnv.trackingState }.distinctUntilChanged().collectLatest { (attached, tracking) ->
                // The panel window stays attached and composed so the first pull has no setup cost;
                // while closed it has no surface and takes no input.
                // Open, it takes focus so Back closes it.
                val idle = WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE or WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                panel.params.flags = if (attached && !tracking) panel.params.flags and idle.inv() else panel.params.flags or idle
                panel.view.visibility = if (attached) android.view.View.VISIBLE else android.view.View.INVISIBLE
                show(panel)
                panel.update()
            }
        }
        scope.launch {
            // Blur the screen behind the panel in step with how far it is pulled.
            snapshotFlow { (PanelState.progress.value * 24).toInt() }.distinctUntilChanged().collectLatest { step ->
                if (panel.attached) {
                    panel.params.blurBehindRadius = (step / 24f * 90 * resources.displayMetrics.density / 2.6f).toInt()
                    panel.update()
                }
            }
        }
        // Draw the panel once, fully transparent, so its first real pull does not pay for
        // composition and shader warm-up.
        panel.view.alpha = 0.01f
        panel.view.visibility = android.view.View.VISIBLE
        panel.view.postDelayed({
            if (!PanelState.attached) panel.view.visibility = android.view.View.INVISIBLE
            panel.view.alpha = 1f
        }, 1200)
        LockLauncher.onBoot(this)
        com.nexiloop.nexios.apps.clock.ClockEngine.restore()
        Log.i(TAG, "NexiOS shell started")
    }

    override fun onConfigurationChanged(newConfig: Configuration) {
        super.onConfigurationChanged(newConfig)
        BarEnv.heightPx = Hidden.dimen(this, "status_bar_height", 28)
        bar.params.height = barWindowHeight()
        Hidden.provideTopGestureInsets(bar.params, BarEnv.heightPx)
        bar.update()
        bar.view.post { sampler?.start(Rect(0, 0, bar.view.width, BarEnv.heightPx)) }
    }

    override fun onDestroy() {
        unregisterReceiver(receiver)
        sampler?.stop()
        bar.hide()
        panel.hide()
        gestures.hide()
        scope.cancel()
        super.onDestroy()
    }

    private fun show(overlay: ComposeOverlay) {
        try {
            overlay.show()
        } catch (t: Throwable) {
            Log.e(TAG, "window add failed", t)
        }
    }

    /**
     * The bar window sits above the system bars, so it is never told when an app hides them.
     * This untouchable 1px application-layer window is, and reports immersive mode to the bar.
     */
    private fun addInsetsProbe() {
        val probe = android.view.View(this)
        probe.setOnApplyWindowInsetsListener { _, insets ->
            BarEnv.visible = insets.isVisible(WindowInsets.Type.statusBars())
            bar.view.requestLayout()
            insets
        }
        val p = WindowManager.LayoutParams(
            1, WindowManager.LayoutParams.MATCH_PARENT, WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
            WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE or
                WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN,
            android.graphics.PixelFormat.TRANSPARENT,
        ).apply { title = "NexiInsetsProbe"; gravity = android.view.Gravity.START or android.view.Gravity.TOP }
        Hidden.tryOr(Unit) { getSystemService(WindowManager::class.java).addView(probe, p) }
    }

    private fun barWindowHeight() = BarEnv.heightPx + (360 * resources.displayMetrics.density).toInt()

    private fun barParams() = ComposeOverlay.params(
        type = Hidden.TYPE_NAVIGATION_BAR_PANEL,
        height = barWindowHeight(),
        flags = WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or
            WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN or
            WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS or
            WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL or
            WindowManager.LayoutParams.FLAG_WATCH_OUTSIDE_TOUCH or
            WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED,
        title = "NexiStatusBar",
    ).also { Hidden.provideTopGestureInsets(it, BarEnv.heightPx) }

    private fun gestureParams() = ComposeOverlay.params(
        type = Hidden.TYPE_NAVIGATION_BAR_PANEL,
        height = (GestureBar.HEIGHT_DP * resources.displayMetrics.density).toInt(),
        flags = WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or
            WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN or
            WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS or
            WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL or
            WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED,
        gravity = android.view.Gravity.BOTTOM or android.view.Gravity.START,
        title = "NexiGestureBar",
    )

    private fun panelParams() = ComposeOverlay.params(
        type = Hidden.TYPE_NAVIGATION_BAR_PANEL,
        flags = WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN or
            WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS or
            WindowManager.LayoutParams.FLAG_BLUR_BEHIND or
            WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or
            WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED,
        title = "NexiPanel",
    ).apply {
        softInputMode = WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE
    }

    private fun disableStockBar() {
        val ok = Hidden.statusBarDisable(
            this,
            Hidden.DISABLE_EXPAND or Hidden.DISABLE_NOTIFICATION_ICONS or Hidden.DISABLE_SYSTEM_INFO or
                Hidden.DISABLE_CLOCK or Hidden.DISABLE_ONGOING_CALL_CHIP,
            Hidden.DISABLE2_QUICK_SETTINGS or Hidden.DISABLE2_SYSTEM_ICONS or Hidden.DISABLE2_NOTIFICATION_SHADE,
        )
        Log.i(TAG, "stock bar disabled=$ok")
    }

    private fun grantNotificationAccess() {
        val me = ComponentName(this, NotifService::class.java)
        Hidden.tryOr(Unit) {
            val nm = getSystemService(NotificationManager::class.java)
            if (!nm.isNotificationListenerAccessGranted(me)) {
                nm.javaClass.getMethod("setNotificationListenerAccessGranted", ComponentName::class.java, Boolean::class.javaPrimitiveType)
                    .invoke(nm, me, true)
            }
        }
    }

    /** NexiOS navigates by gesture; switches the system over once, so a later change in Settings is kept. */
    private fun useGestureNavigation() {
        if (Prefs.bool("nav_set", false)) return
        Hidden.tryOr(Unit) {
            val om = getSystemService("overlay") ?: return
            om.javaClass.getMethod("setEnabledExclusiveInCategory", String::class.java, android.os.UserHandle::class.java)
                .invoke(om, "com.android.internal.systemui.navbar.gestural", android.os.Process.myUserHandle())
            Prefs.set("nav_set", true)
        }
    }

    /** The shell is the first thing a new device shows, so it is what tells Android that setup is over. */
    private fun markProvisioned() = Hidden.tryOr(Unit) {
        val cr = contentResolver
        if (Settings.Global.getInt(cr, Settings.Global.DEVICE_PROVISIONED, 0) == 0) Settings.Global.putInt(cr, Settings.Global.DEVICE_PROVISIONED, 1)
        if (Settings.Secure.getInt(cr, "user_setup_complete", 0) == 0) Settings.Secure.putInt(cr, "user_setup_complete", 1)
        if (!Prefs.bool("wifi_first_boot", false)) {
            Sys.changeWifi(true)
            Prefs.set("wifi_first_boot", true)
        }
    }

    companion object {
        private const val TAG = "NexiShell"
    }
}

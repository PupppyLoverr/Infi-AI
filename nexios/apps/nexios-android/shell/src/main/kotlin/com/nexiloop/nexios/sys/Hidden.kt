package com.nexiloop.nexios.sys

import android.content.Context
import android.os.IBinder
import android.util.Log

/** Calls into platform-only framework APIs. NexiOS is platform-signed, so these are permitted. */
object Hidden {
    private const val TAG = "NexiHidden"

    const val DISABLE_EXPAND = 0x00010000
    const val DISABLE_NOTIFICATION_ICONS = 0x00020000
    const val DISABLE_NOTIFICATION_ALERTS = 0x00040000
    const val DISABLE_SYSTEM_INFO = 0x00100000
    const val DISABLE_CLOCK = 0x00800000
    const val DISABLE_ONGOING_CALL_CHIP = 0x04000000
    const val DISABLE2_QUICK_SETTINGS = 1
    const val DISABLE2_SYSTEM_ICONS = 1 shl 1
    const val DISABLE2_NOTIFICATION_SHADE = 1 shl 2

    const val TYPE_NAVIGATION_BAR_PANEL = 2024
    const val TYPE_STATUS_BAR_SUB_PANEL = 2017

    fun statusBarDisable(context: Context, what: Int, what2: Int): Boolean = try {
        val sbm = context.getSystemService("statusbar")!!
        sbm.javaClass.getMethod("disable", Int::class.javaPrimitiveType).invoke(sbm, what)
        sbm.javaClass.getMethod("disable2", Int::class.javaPrimitiveType).invoke(sbm, what2)
        true
    } catch (t: Throwable) {
        Log.e(TAG, "statusBarDisable failed", t)
        false
    }

    fun service(name: String): IBinder? = try {
        Class.forName("android.os.ServiceManager").getMethod("getService", String::class.java)
            .invoke(null, name) as IBinder?
    } catch (t: Throwable) {
        Log.e(TAG, "service($name) failed", t)
        null
    }

    /** Compositor blur region bound to [view]'s window, or null when unavailable. */
    fun blurDrawable(view: android.view.View): android.graphics.drawable.Drawable? = try {
        val root = android.view.View::class.java.getMethod("getViewRootImpl").invoke(view)
        root?.javaClass?.getMethod("createBackgroundBlurDrawable")?.invoke(root) as android.graphics.drawable.Drawable?
    } catch (t: Throwable) {
        Log.w(TAG, "blurDrawable failed: $t")
        null
    }

    fun configureBlur(d: android.graphics.drawable.Drawable, radius: Int, corner: Float) {
        try {
            d.javaClass.getMethod("setBlurRadius", Int::class.javaPrimitiveType).invoke(d, radius)
            d.javaClass.getMethod("setCornerRadius", Float::class.javaPrimitiveType).invoke(d, corner)
        } catch (_: Throwable) {
        }
    }

    /**
     * Limits where [view]'s window receives touches; everything outside [provider]'s region
     * falls through to the windows below.
     */
    fun setTouchableRegion(view: android.view.View, provider: () -> android.graphics.Region) {
        try {
            val cls = Class.forName("android.view.ViewTreeObserver\$OnComputeInternalInsetsListener")
            val info = Class.forName("android.view.ViewTreeObserver\$InternalInsetsInfo")
            val setInsets = info.getMethod("setTouchableInsets", Int::class.javaPrimitiveType)
            val region = info.getField("touchableRegion")
            val proxy = java.lang.reflect.Proxy.newProxyInstance(cls.classLoader, arrayOf(cls)) { self, m, args ->
                when (m.name) {
                    "onComputeInternalInsets" -> {
                        setInsets.invoke(args[0], 3)
                        (region.get(args[0]) as android.graphics.Region).set(provider())
                        null
                    }
                    "hashCode" -> System.identityHashCode(self)
                    "equals" -> self === args?.get(0)
                    "toString" -> "NexiTouchableRegion"
                    else -> null
                }
            }
            android.view.ViewTreeObserver::class.java.getMethod("addOnComputeInternalInsetsListener", cls)
                .invoke(view.viewTreeObserver, proxy)
        } catch (t: Throwable) {
            Log.e(TAG, "setTouchableRegion failed", t)
        }
    }

    /**
     * Makes [params]' window the host of the top system-gesture area. Without this, WindowManager
     * hands every swipe that starts at the top edge over to the stock status bar window.
     */
    fun provideTopGestureInsets(params: android.view.WindowManager.LayoutParams, heightPx: Int) = tryOr(Unit) {
        val cls = Class.forName("android.view.InsetsFrameProvider")
        val provider = cls.getConstructor(Any::class.java, Int::class.javaPrimitiveType, Int::class.javaPrimitiveType)
            .newInstance(gestureOwner, 0, android.view.WindowInsets.Type.mandatorySystemGestures())
        cls.getMethod("setInsetsSize", android.graphics.Insets::class.java)
            .invoke(provider, android.graphics.Insets.of(0, heightPx, 0, 0))
        val arr = java.lang.reflect.Array.newInstance(cls, 1)
        java.lang.reflect.Array.set(arr, 0, provider)
        params.javaClass.getField("providedInsets").set(params, arr)
    }

    private val gestureOwner = android.os.Binder()

    fun surfaceControl(view: android.view.View): android.view.SurfaceControl? = try {
        val root = android.view.View::class.java.getMethod("getViewRootImpl").invoke(view)
        root?.javaClass?.getMethod("getSurfaceControl")?.invoke(root) as android.view.SurfaceControl?
    } catch (t: Throwable) {
        null
    }

    fun dimen(context: Context, name: String, fallbackDp: Int): Int {
        val id = context.resources.getIdentifier(name, "dimen", "android")
        return if (id != 0) context.resources.getDimensionPixelSize(id)
        else (fallbackDp * context.resources.displayMetrics.density).toInt()
    }

    inline fun <T> tryOr(default: T, block: () -> T): T = try {
        block()
    } catch (t: Throwable) {
        Log.w("NexiHidden", "call failed: ${(t as? java.lang.reflect.InvocationTargetException)?.targetException ?: t}")
        default
    }
}

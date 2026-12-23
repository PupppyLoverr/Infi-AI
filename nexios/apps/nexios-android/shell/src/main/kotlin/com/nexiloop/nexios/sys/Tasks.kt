package com.nexiloop.nexios.sys

import android.app.ActivityManager
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.hardware.HardwareBuffer
import android.os.Bundle
import com.nexiloop.nexios.home.HomeActivity
import com.nexiloop.nexios.lock.LockActivity
import com.nexiloop.nexios.recents.RecentsActivity

/** The apps the user has open, read from and acted on through the platform's task manager. */
object Tasks {
    class Entry(val id: Int, val pkg: String, val cls: String, val label: String)

    private val own = setOf(HomeActivity::class.java.name, LockActivity::class.java.name, RecentsActivity::class.java.name)

    private val atm: Any? by lazy {
        Hidden.tryOr(null) { Class.forName("android.app.ActivityTaskManager").getMethod("getService").invoke(null) }
    }

    private fun call(name: String, vararg args: Any?): Any? = Hidden.tryOr(null) {
        val m = atm?.javaClass?.methods?.firstOrNull { it.name == name && it.parameterTypes.size == args.size } ?: return null
        m.invoke(atm, *args)
    }

    /** Open apps, most recently used first. */
    fun recent(ctx: Context): List<Entry> = Hidden.tryOr(emptyList()) {
        val pm = ctx.packageManager
        @Suppress("DEPRECATION")
        ctx.getSystemService(ActivityManager::class.java).getRecentTasks(40, ActivityManager.RECENT_IGNORE_UNAVAILABLE)
            .mapNotNull { t ->
                val c = t.baseIntent.component ?: t.baseActivity ?: return@mapNotNull null
                if (c.packageName == ctx.packageName && c.className in own) return@mapNotNull null
                val label = t.taskDescription?.label?.takeIf { it.isNotBlank() }
                    ?: Hidden.tryOr(null) { pm.getActivityInfo(c, 0).loadLabel(pm).toString() }
                    ?: c.packageName
                Entry(t.persistentId, c.packageName, c.className, label)
            }
    }

    /** What the app last showed, or null if the platform kept no picture of it. */
    fun snapshot(id: Int): Bitmap? = Hidden.tryOr(null) {
        val snap = call("getTaskSnapshot", id, false) ?: call("getTaskSnapshot", id, false, false) ?: return null
        val buffer = snap.javaClass.getMethod("getHardwareBuffer").invoke(snap) as? HardwareBuffer ?: return null
        val space = snap.javaClass.getMethod("getColorSpace").invoke(snap) as? android.graphics.ColorSpace
        Bitmap.wrapHardwareBuffer(buffer, space).also { buffer.close() }
    }

    /** A fresh picture of a task that is on screen right now. */
    fun captureNow(id: Int): Bitmap? = Hidden.tryOr(null) {
        val snap = call("takeTaskSnapshot", id, true) ?: return null
        val buffer = snap.javaClass.getMethod("getHardwareBuffer").invoke(snap) as? HardwareBuffer ?: return null
        val space = snap.javaClass.getMethod("getColorSpace").invoke(snap) as? android.graphics.ColorSpace
        Bitmap.wrapHardwareBuffer(buffer, space).also { buffer.close() }
    }

    /** Refreshes the stored picture of a task that is on screen right now. */
    fun capture(id: Int) { call("takeTaskSnapshot", id, true) }

    fun open(ctx: Context, id: Int, options: Bundle? = null) {
        if (call("startActivityFromRecents", id, options) == null) {
            Hidden.tryOr(Unit) { ctx.getSystemService(ActivityManager::class.java).moveTaskToFront(id, 0) }
        }
    }

    fun close(id: Int) { call("removeTask", id) }

    /** Opens a task the way the user left it: with its split partner if it has one. */
    fun resume(ctx: Context, id: Int) {
        open(ctx, id)
        Windows.sync()
    }

    /** The task in front, or -1 when that is the home screen or another NexiOS surface. */
    fun front(ctx: Context): Int = Hidden.tryOr(-1) {
        @Suppress("DEPRECATION")
        val t = ctx.getSystemService(ActivityManager::class.java).getRunningTasks(12)
            .firstOrNull { !Windows.isFloating(it.taskId) } ?: return -1
        val c = t.topActivity ?: return -1
        if (c.packageName == ctx.packageName && c.className in own) -1 else t.taskId
    }

    fun home(ctx: Context) {
        Hidden.tryOr(Unit) {
            ctx.startActivity(
                Intent(ctx, HomeActivity::class.java).setAction(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_HOME)
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED),
            )
        }
    }

    fun showRecents(ctx: Context) {
        front(ctx).takeIf { it >= 0 }?.let(::capture)
        Hidden.tryOr(Unit) {
            ctx.startActivity(Intent(ctx, RecentsActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_NO_ANIMATION))
        }
    }

    /** Jumps to the app used before the one in front. */
    fun previous(ctx: Context) {
        val list = recent(ctx)
        val front = front(ctx)
        val target = list.firstOrNull { it.id != front && !Windows.isFloating(it.id) && it.id !in Windows.splitTasks } ?: return
        open(ctx, target.id)
    }
}

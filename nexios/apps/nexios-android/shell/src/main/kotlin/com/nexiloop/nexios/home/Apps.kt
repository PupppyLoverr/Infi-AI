package com.nexiloop.nexios.home

import android.app.ActivityOptions
import android.app.WallpaperManager
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.pm.LauncherApps
import android.graphics.Rect
import android.net.Uri
import android.os.Process
import android.os.UserHandle
import android.provider.MediaStore
import android.provider.Settings
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.R
import com.nexiloop.nexios.ui.Images
import com.nexiloop.nexios.ui.Prefs

data class AppEntry(val label: String, val component: ComponentName) {
    val key: String get() = component.flattenToShortString()
    val pkg: String get() = component.packageName
    val activity get() = component.className.substringAfterLast('.')
    val category get() = if (pkg == "com.android.dialer") "Connect" else when (activity) {
        "PhoneActivity", "MessagesActivity", "ContactsActivity", "PeopleActivity", "ConversationListActivity", "LinkActivity", "BrowserActivity" -> "Connect"
        "GalleryActivity", "CameraActivity", "CameraLauncher", "RecorderActivity" -> "Create"
        "NotesActivity", "AiActivity", "FilesActivity", "CalendarActivity", "AllInOneActivity", "SpaceActivity", "WeatherActivity", "ClockActivity", "MusicActivity" -> "Every day"
        else -> "Tools"
    }
}

/** The installed, launchable apps and the user's home layout. Backed by LauncherApps, so it stays live. */
object Apps {
    val all = mutableStateListOf<AppEntry>()
    /** Keys in the dock, in order. */
    var dock by mutableStateOf(listOf<String>())
        private set
    /** Keys hidden from the home pages (they stay in the drawer). */
    var hidden by mutableStateOf(setOf<String>())
        private set
    private var started = false
    private lateinit var ctx: Context
    private lateinit var launcher: LauncherApps

    fun start(context: Context) {
        if (started) return
        started = true
        ctx = context.applicationContext
        launcher = ctx.getSystemService(LauncherApps::class.java)
        launcher.registerCallback(object : LauncherApps.Callback() {
            override fun onPackageRemoved(p: String, u: UserHandle) = reload()
            override fun onPackageAdded(p: String, u: UserHandle) = reload()
            override fun onPackageChanged(p: String, u: UserHandle) { Images.clear(); reload() }
            override fun onPackagesAvailable(p: Array<out String>, u: UserHandle, replacing: Boolean) = reload()
            override fun onPackagesUnavailable(p: Array<out String>, u: UserHandle, replacing: Boolean) = reload()
        })
        reload()
        ensureWallpaper()
    }

    /** Stock apps that a NexiOS app takes the place of; they stay installed for the system but are not shown. */
    private val replaced = setOf(
        "com.android.deskclock", "com.android.gallery3d", "com.android.documentsui", "com.android.settings", "com.android.camera2",
        "com.android.quicksearchbox", "com.android.calculator2", "com.android.music", "org.chromium.webview_shell",
        "com.android.calendar", "com.android.dialer", "com.android.contacts", "com.android.messaging",
    )

    fun reload() {
        val list = launcher.getActivityList(null, Process.myUserHandle())
            .filter { it.componentName.packageName != ctx.packageName || it.componentName.className.endsWith("HomeActivity").not() }
            .filter { it.componentName.packageName !in replaced }
            .filter { com.nexiloop.nexios.apps.ai.Ai.on || !it.componentName.className.endsWith(".AiActivity") }
            .map { AppEntry(it.label.toString(), it.componentName) }
            .sortedBy { it.label.lowercase() }
        all.clear()
        all.addAll(list)
        val saved = Prefs.string("dock", "")
        dock = if (Prefs.bool("customDock", saved.isNotEmpty())) saved.split('\n').filter { k -> list.any { it.key == k } } else defaultDock(list)
        hidden = Prefs.string("hidden", "").split('\n').filter { it.isNotEmpty() }.toSet()
        Layout.sync(homeApps())
    }

    fun byKey(key: String): AppEntry? = all.firstOrNull { it.key == key }

    /** Apps laid out on the home pages: everything that is neither docked nor hidden. */
    fun homeApps(): List<AppEntry> = all.filter { it.key !in dock && it.key !in hidden }

    const val DOCK_MAX = 5

    fun setDocked(key: String, on: Boolean) {
        Prefs.set("customDock", true)
        dock = if (on) (dock + key).distinct().takeLast(DOCK_MAX) else dock - key
        Prefs.set("dock", dock.joinToString("\n"))
        Layout.sync(homeApps())
    }

    /** Puts [key] at [index] of the dock, moving it there if it is already docked. */
    fun dockAt(key: String, index: Int) {
        val rest = dock - key
        if (rest.size >= DOCK_MAX) return
        Prefs.set("customDock", true)
        dock = rest.toMutableList().apply { add(index.coerceIn(0, size), key) }
        Prefs.set("dock", dock.joinToString("\n"))
        Layout.sync(homeApps())
    }

    /** Takes [key] out of the dock; the caller has already placed it on a page. */
    fun undock(key: String) {
        Prefs.set("customDock", true)
        dock = dock - key
        Prefs.set("dock", dock.joinToString("\n"))
        Layout.sync(homeApps())
    }

    fun setHidden(key: String, on: Boolean) {
        hidden = if (on) hidden + key else hidden - key
        Prefs.set("hidden", hidden.joinToString("\n"))
        Layout.sync(homeApps())
    }

    /** Root view of the home screen; launch animations grow out of it. */
    var host: java.lang.ref.WeakReference<android.view.View>? = null

    /** Most recently opened apps, newest first. */
    fun recent(): List<AppEntry> = Prefs.string("recent_apps", "").split('\n').mapNotNull(::byKey)

    fun launch(app: AppEntry, from: Rect?) {
        Prefs.set("recent_apps", (listOf(app.key) + Prefs.string("recent_apps", "").split('\n').filter { it != app.key }).take(12).joinToString("\n"))
        val view = host?.get()
        val opts = if (from != null && view != null) ActivityOptions.makeClipRevealAnimation(view, from.left, from.top, from.width(), from.height()) else null
        try {
            launcher.startMainActivity(app.component, Process.myUserHandle(), from, opts?.toBundle())
        } catch (_: Exception) {
            reload()
        }
    }

    fun info(app: AppEntry) = try {
        launcher.startAppDetailsActivity(app.component, Process.myUserHandle(), null, null)
    } catch (_: Exception) {
    }

    fun uninstall(app: AppEntry) = try {
        ctx.startActivity(Intent(Intent.ACTION_DELETE, Uri.parse("package:${app.pkg}")).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    } catch (_: Exception) {
    }

    fun isSystem(app: AppEntry): Boolean = try {
        ctx.packageManager.getApplicationInfo(app.pkg, 0).flags and android.content.pm.ApplicationInfo.FLAG_SYSTEM != 0
    } catch (_: Exception) {
        true
    }

    private fun defaultDock(list: List<AppEntry>): List<String> {
        val pm = ctx.packageManager
        fun find(activity: String) = list.firstOrNull { it.activity == activity && it.pkg.startsWith("com.nexiloop.") }?.key
        fun resolve(i: Intent): String? = pm.resolveActivity(i, 0)?.activityInfo?.packageName
            ?.let { p -> list.firstOrNull { it.pkg == p }?.key }
        return listOfNotNull(
            find("PhoneActivity") ?: resolve(Intent(Intent.ACTION_DIAL)),
            find("MessagesActivity") ?: resolve(Intent(Intent.ACTION_SENDTO, Uri.parse("smsto:"))),
            find("BrowserActivity") ?: resolve(Intent(Intent.ACTION_VIEW, Uri.parse("https://example.com"))),
            find("MusicActivity") ?: find("CameraActivity"),
        ).distinct()
    }

    /** Index of the wallpaper a new phone starts with. */
    const val DEFAULT_WALLPAPER = 7
    /** The lock screen has its own wallpaper, so its photo can stand in front of the clock. */
    const val LOCK_WALLPAPER = 6
    const val PALS_WALLPAPER = 8
    /** The lock mountain framed for screens wider than they are tall. Not offered as a choice of its own. */
    const val LOCK_WIDE = 106

    fun wallpaperRes(index: Int): Int? = if (index == LOCK_WIDE) R.drawable.wall_peak_wide else wallpapers.getOrNull(index)?.second

    val wallpapers = listOf(
        "Aurora" to R.drawable.wall_aurora, "Ember" to R.drawable.wall_ember, "Tide" to R.drawable.wall_tide,
        "Mist" to R.drawable.wall_mist, "Graphite" to R.drawable.wall_graphite,
        "Rose" to R.drawable.wall_rose, "Summit" to R.drawable.wall_peak, "Ribbon" to R.drawable.wall_drift, "Pet Pals" to R.drawable.wall_pals,
    )

    fun applyLockWallpaper(index: Int) = Prefs.set("lock_wallpaper", index)

    fun applyWallpaper(index: Int) {
        Prefs.set("wallpaper", index)
        Thread {
            try {
                WallpaperManager.getInstance(ctx).setResource(wallpapers[index].second)
            } catch (_: Exception) {
            }
        }.start()
    }

    /** First boot: replace the stock wallpaper with ours. */
    private fun ensureWallpaper() {
        if (Prefs.int("wallpaper", -1) == -1) applyWallpaper(DEFAULT_WALLPAPER)
    }

    fun openSettings() = try {
        ctx.startActivity(Intent().setClassName(ctx, "com.nexiloop.nexios.apps.settings.SettingsActivity").addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    } catch (_: Exception) {
    }
}

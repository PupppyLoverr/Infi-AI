package com.nexiloop.nexios.apps.settings

import android.app.ActivityManager
import android.app.NotificationManager
import android.app.usage.StorageStatsManager
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.ApplicationInfo
import android.content.pm.PackageInfo
import android.content.pm.PackageManager
import android.net.wifi.ScanResult
import android.net.wifi.WifiConfiguration
import android.net.wifi.WifiManager
import android.os.BatteryManager
import android.os.Build
import android.os.Process
import android.os.SystemClock
import android.os.UserHandle
import android.os.storage.StorageManager
import android.provider.Settings
import com.nexiloop.nexios.sys.Hidden.tryOr

/** Everything the Settings app reads from or writes to the system. No UI here. */
object SettingsData {
    lateinit var ctx: Context
    private val pm get() = ctx.packageManager
    private val cr get() = ctx.contentResolver

    // ---- plain system settings -------------------------------------------------------------

    fun system(key: String, def: Int) = Settings.System.getInt(cr, key, def)
    fun setSystem(key: String, v: Int) = tryOr(false) { Settings.System.putInt(cr, key, v) }
    fun global(key: String, def: Int) = Settings.Global.getInt(cr, key, def)
    fun setGlobal(key: String, v: Int) = tryOr(false) { Settings.Global.putInt(cr, key, v) }
    fun secure(key: String, def: Int) = Settings.Secure.getInt(cr, key, def)
    fun setSecure(key: String, v: Int) = tryOr(false) { Settings.Secure.putInt(cr, key, v) }

    var fontScale: Float
        get() = Settings.System.getFloat(cr, Settings.System.FONT_SCALE, 1f)
        set(v) { tryOr(false) { Settings.System.putFloat(cr, Settings.System.FONT_SCALE, v) } }

    var deviceName: String
        get() = Settings.Global.getString(cr, Settings.Global.DEVICE_NAME) ?: Build.MODEL
        set(v) { tryOr(false) { Settings.Global.putString(cr, Settings.Global.DEVICE_NAME, v) } }

    var use24h: Boolean
        get() = android.text.format.DateFormat.is24HourFormat(ctx)
        set(v) {
            tryOr(false) { Settings.System.putString(cr, Settings.System.TIME_12_24, if (v) "24" else "12") }
            tryOr(Unit) { ctx.sendBroadcast(Intent(Intent.ACTION_TIME_CHANGED).putExtra("android.intent.extra.TIME_PREF_24_HOUR_FORMAT", if (v) 1 else 0)) }
        }

    // ---- Wi-Fi -----------------------------------------------------------------------------

    data class Net(val ssid: String, val level: Int, val secure: Boolean, val sae: Boolean, val saved: Boolean)

    private val wifi get() = ctx.getSystemService(WifiManager::class.java)

    fun scan() = tryOr(false) { @Suppress("DEPRECATION") wifi.startScan() }

    @Suppress("DEPRECATION")
    private fun savedNetworks(): List<WifiConfiguration> = try { wifi.configuredNetworks.orEmpty() } catch (_: SecurityException) { emptyList() }

    private fun ssidOf(r: ScanResult): String = r.wifiSsid?.toString()?.removeSurrounding("\"").orEmpty()

    fun networks(): List<Net> {
        val saved = savedNetworks().map { it.SSID.removeSurrounding("\"") }.toSet()
        val results: List<ScanResult> = try { wifi.scanResults.orEmpty() } catch (_: SecurityException) { emptyList() }
        return results.filter { ssidOf(it).isNotEmpty() }
            .groupBy { ssidOf(it) }
            .map { (ssid, list) ->
                val best = list.maxBy { it.level }
                val caps = best.capabilities.orEmpty()
                val psk = "PSK" in caps || "WEP" in caps
                val sae = "SAE" in caps
                Net(ssid, wifi.calculateSignalLevel(best.level), psk || sae || "EAP" in caps, sae && !psk, ssid in saved)
            }
            .sortedByDescending { it.level }
    }

    /** Joins a network; `password` is ignored for open and already-saved ones. */
    @Suppress("DEPRECATION")
    fun connect(net: Net, password: String): Boolean = tryOr(false) {
        val quoted = "\"${net.ssid}\""
        val existing = savedNetworks().firstOrNull { it.SSID == quoted }
        val id = existing?.networkId ?: wifi.addNetwork(WifiConfiguration().apply {
            SSID = quoted
            when {
                !net.secure -> setSecurityParams(WifiConfiguration.SECURITY_TYPE_OPEN)
                net.sae -> { setSecurityParams(WifiConfiguration.SECURITY_TYPE_SAE); preSharedKey = "\"$password\"" }
                else -> { setSecurityParams(WifiConfiguration.SECURITY_TYPE_PSK); preSharedKey = "\"$password\"" }
            }
        })
        id >= 0 && wifi.enableNetwork(id, true)
    }

    @Suppress("DEPRECATION")
    fun forget(ssid: String): Boolean = tryOr(false) {
        val id = savedNetworks().firstOrNull { it.SSID == "\"$ssid\"" }?.networkId ?: return@tryOr false
        wifi.removeNetwork(id)
    }

    @Suppress("DEPRECATION")
    fun wifiDetails(): List<Pair<String, String>> = tryOr(emptyList()) {
        val i = wifi.connectionInfo ?: return@tryOr emptyList()
        val ip = i.ipAddress
        listOf(
            "Signal" to "${i.rssi} dBm",
            "Link speed" to "${i.linkSpeed} Mbps",
            "Frequency" to "${i.frequency} MHz",
            "IP address" to "${ip and 0xff}.${ip shr 8 and 0xff}.${ip shr 16 and 0xff}.${ip shr 24 and 0xff}",
        )
    }

    // ---- apps, permissions, notifications ----------------------------------------------------

    data class AppRow(val pkg: String, val label: String, val system: Boolean, val uid: Int)

    fun apps(includeSystem: Boolean): List<AppRow> = pm.getInstalledApplications(0)
        .filter { includeSystem || it.flags and ApplicationInfo.FLAG_SYSTEM == 0 || pm.getLaunchIntentForPackage(it.packageName) != null }
        .map { AppRow(it.packageName, it.loadLabel(pm).toString(), it.flags and ApplicationInfo.FLAG_SYSTEM != 0, it.uid) }
        .sortedBy { it.label.lowercase() }

    fun label(pkg: String): String = tryOr(pkg) { pm.getApplicationInfo(pkg, 0).loadLabel(pm).toString() }

    fun info(pkg: String): PackageInfo? = tryOr(null) { pm.getPackageInfo(pkg, PackageManager.GET_PERMISSIONS) }

    data class Sizes(val app: Long, val data: Long, val cache: Long)

    fun sizes(pkg: String): Sizes? = tryOr(null) {
        val s = ctx.getSystemService(StorageStatsManager::class.java).queryStatsForPackage(StorageManager.UUID_DEFAULT, pkg, Process.myUserHandle())
        Sizes(s.appBytes, s.dataBytes - s.cacheBytes, s.cacheBytes)
    }

    fun forceStop(pkg: String) = tryOr(false) {
        val am = ctx.getSystemService(ActivityManager::class.java)
        am.javaClass.getMethod("forceStopPackage", String::class.java).invoke(am, pkg); true
    }

    fun clearCache(pkg: String) = tryOr(false) {
        val observer = Class.forName("android.content.pm.IPackageDataObserver")
        pm.javaClass.getMethod("deleteApplicationCacheFiles", String::class.java, observer).invoke(pm, pkg, null); true
    }

    fun uninstall(pkg: String) = tryOr(Unit) {
        ctx.startActivity(Intent(Intent.ACTION_DELETE, android.net.Uri.parse("package:$pkg")).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    }

    fun launch(pkg: String) = tryOr(Unit) {
        pm.getLaunchIntentForPackage(pkg)?.let { ctx.startActivity(it.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }
    }

    private val inm: Any? by lazy { tryOr(null) { NotificationManager::class.java.getMethod("getService").invoke(null) } }

    fun notificationsOn(pkg: String, uid: Int): Boolean = tryOr(true) {
        inm!!.javaClass.getMethod("areNotificationsEnabledForPackage", String::class.java, Int::class.java).invoke(inm, pkg, uid) as Boolean
    }

    fun setNotifications(pkg: String, uid: Int, on: Boolean) = tryOr(false) {
        inm!!.javaClass.getMethod("setNotificationsEnabledForPackage", String::class.java, Int::class.java, Boolean::class.java).invoke(inm, pkg, uid, on); true
    }

    class PermGroup(val name: String, val perms: List<String>)

    val groups = listOf(
        PermGroup("Camera", listOf("android.permission.CAMERA")),
        PermGroup("Microphone", listOf("android.permission.RECORD_AUDIO")),
        PermGroup("Location", listOf("android.permission.ACCESS_FINE_LOCATION", "android.permission.ACCESS_COARSE_LOCATION")),
        PermGroup("Contacts", listOf("android.permission.READ_CONTACTS", "android.permission.WRITE_CONTACTS")),
        PermGroup("Photos and videos", listOf("android.permission.READ_MEDIA_IMAGES", "android.permission.READ_MEDIA_VIDEO")),
        PermGroup("Music and audio", listOf("android.permission.READ_MEDIA_AUDIO")),
        PermGroup("Phone", listOf("android.permission.READ_PHONE_STATE", "android.permission.CALL_PHONE", "android.permission.READ_CALL_LOG")),
        PermGroup("Messages", listOf("android.permission.READ_SMS", "android.permission.SEND_SMS", "android.permission.RECEIVE_SMS")),
        PermGroup("Calendar", listOf("android.permission.READ_CALENDAR", "android.permission.WRITE_CALENDAR")),
        PermGroup("Nearby devices", listOf("android.permission.BLUETOOTH_CONNECT", "android.permission.BLUETOOTH_SCAN")),
        PermGroup("Notifications", listOf("android.permission.POST_NOTIFICATIONS")),
    )

    fun requested(info: PackageInfo, g: PermGroup): List<String> = info.requestedPermissions?.filter { it in g.perms } ?: emptyList()

    fun granted(pkg: String, perms: List<String>) = perms.any { pm.checkPermission(it, pkg) == PackageManager.PERMISSION_GRANTED }

    /** Apps that ask for anything in the group, with whether they currently hold it. */
    fun holders(g: PermGroup): List<Pair<AppRow, Boolean>> = pm.getInstalledPackages(PackageManager.GET_PERMISSIONS)
        .filter { requested(it, g).isNotEmpty() && it.packageName != ctx.packageName }
        .mapNotNull { p ->
            val ai = p.applicationInfo ?: return@mapNotNull null
            AppRow(p.packageName, ai.loadLabel(pm).toString(), ai.flags and ApplicationInfo.FLAG_SYSTEM != 0, ai.uid) to granted(p.packageName, requested(p, g))
        }
        .sortedWith(compareBy({ it.first.system }, { it.first.label.lowercase() }))

    /** Grants or revokes; returns the state the system actually ended up in. */
    fun setGranted(pkg: String, perms: List<String>, on: Boolean): Boolean {
        val name = if (on) "grantRuntimePermission" else "revokeRuntimePermission"
        val m = pm.javaClass.getMethod(name, String::class.java, String::class.java, UserHandle::class.java)
        perms.forEach { p -> tryOr(Unit) { m.invoke(pm, pkg, p, Process.myUserHandle()) } }
        return granted(pkg, perms)
    }

    // ---- storage, battery, device ---------------------------------------------------------

    class Storage(val total: Long, val free: Long, val apps: Long, val images: Long, val video: Long, val audio: Long) {
        val used get() = total - free
        val other get() = (used - apps - images - video - audio).coerceAtLeast(0)
    }

    fun storage(): Storage {
        val ssm = ctx.getSystemService(StorageStatsManager::class.java)
        val id = StorageManager.UUID_DEFAULT
        val user = Process.myUserHandle()
        val total = tryOr(0L) { ssm.getTotalBytes(id) }
        val free = tryOr(0L) { ssm.getFreeBytes(id) }
        val apps = tryOr(0L) { ssm.queryStatsForUser(id, user).let { it.appBytes + it.dataBytes } }
        val ext = tryOr(null) { ssm.queryExternalStatsForUser(id, user) }
        return Storage(total, free, apps, ext?.imageBytes ?: 0, ext?.videoBytes ?: 0, ext?.audioBytes ?: 0)
    }

    fun battery(): List<Pair<String, String>> {
        val i = ctx.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED)) ?: return emptyList()
        val bm = ctx.getSystemService(BatteryManager::class.java)
        val health = when (i.getIntExtra(BatteryManager.EXTRA_HEALTH, 0)) {
            BatteryManager.BATTERY_HEALTH_GOOD -> "Good"
            BatteryManager.BATTERY_HEALTH_OVERHEAT -> "Overheating"
            BatteryManager.BATTERY_HEALTH_COLD -> "Too cold"
            BatteryManager.BATTERY_HEALTH_DEAD -> "Needs replacing"
            BatteryManager.BATTERY_HEALTH_OVER_VOLTAGE -> "Over voltage"
            else -> "Unknown"
        }
        val source = when (i.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0)) {
            BatteryManager.BATTERY_PLUGGED_AC -> "Wall charger"
            BatteryManager.BATTERY_PLUGGED_USB -> "USB"
            BatteryManager.BATTERY_PLUGGED_WIRELESS -> "Wireless"
            BatteryManager.BATTERY_PLUGGED_DOCK -> "Dock"
            else -> "On battery"
        }
        val out = mutableListOf(
            "Power source" to source,
            "Health" to health,
            "Temperature" to "%.1f °C".format(i.getIntExtra(BatteryManager.EXTRA_TEMPERATURE, 0) / 10f),
            "Voltage" to "%.2f V".format(i.getIntExtra(BatteryManager.EXTRA_VOLTAGE, 0) / 1000f),
        )
        i.getStringExtra(BatteryManager.EXTRA_TECHNOLOGY)?.takeIf { it.isNotBlank() }?.let { out += "Technology" to it }
        val uah = bm.getIntProperty(BatteryManager.BATTERY_PROPERTY_CHARGE_COUNTER)
        if (uah > 0) out += "Charge" to "${uah / 1000} mAh"
        val toFull = tryOr(-1L) { bm.computeChargeTimeRemaining() }
        if (toFull > 0) out += "Full in" to duration(toFull)
        return out
    }

    fun duration(ms: Long): String {
        val m = ms / 60000
        return when {
            m >= 1440 -> "${m / 1440} d ${m % 1440 / 60} h"
            m >= 60 -> "${m / 60} h ${m % 60} min"
            else -> "$m min"
        }
    }

    fun about(): List<Pair<String, String>> {
        val mem = ActivityManager.MemoryInfo().also { ctx.getSystemService(ActivityManager::class.java).getMemoryInfo(it) }
        val version = tryOr("") { pm.getPackageInfo(ctx.packageName, 0).versionName.orEmpty() }
        return listOf(
            "NexiOS version" to version,
            "Android version" to "${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT})",
            "Security update" to Build.VERSION.SECURITY_PATCH,
            "Model" to Build.MODEL,
            "Processor" to (Build.SOC_MODEL.takeIf { it.isNotBlank() && it != Build.UNKNOWN } ?: Build.SUPPORTED_ABIS.first()),
            "Cores" to Runtime.getRuntime().availableProcessors().toString(),
            "Memory" to "%.1f GB".format(mem.totalMem / 1e9),
            "Kernel" to System.getProperty("os.version").orEmpty(),
            "Build" to Build.DISPLAY,
            "Up time" to duration(SystemClock.elapsedRealtime()),
        )
    }

    /** Opens a screen of Android's own settings for the few things NexiOS hands off. */
    fun stock(action: String) = tryOr(Unit) { ctx.startActivity(Intent(action).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }
}

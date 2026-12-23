package com.nexiloop.nexios.sys

import android.app.NotificationManager
import android.app.UiModeManager
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.res.Configuration
import android.database.ContentObserver
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraManager
import android.location.LocationManager
import android.media.AudioManager
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.wifi.WifiInfo
import android.net.wifi.WifiManager
import android.os.BatteryManager
import android.os.Handler
import android.os.Looper
import android.os.PowerManager
import android.os.Process
import android.provider.Settings
import android.telephony.SignalStrength
import android.telephony.TelephonyCallback
import android.telephony.TelephonyDisplayInfo
import android.telephony.TelephonyManager
import android.view.KeyEvent
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.sys.Hidden.tryOr

/** Live device state for the shell, plus the actions that change it. Everything here is real. */
object Sys {
    private lateinit var ctx: Context
    private val main = Handler(Looper.getMainLooper())
    private var started = false

    var now by mutableLongStateOf(System.currentTimeMillis()); private set
    var batteryLevel by mutableIntStateOf(100); private set
    var charging by mutableStateOf(false); private set
    var powerSave by mutableStateOf(false); private set

    var wifiEnabled by mutableStateOf(false); private set
    var wifiConnected by mutableStateOf(false); private set
    var wifiLevel by mutableIntStateOf(0); private set
    var wifiName by mutableStateOf(""); private set

    var cellLevel by mutableIntStateOf(0); private set
    var cellType by mutableStateOf(""); private set
    var simReady by mutableStateOf(false); private set
    var carrier by mutableStateOf(""); private set
    var mobileData by mutableStateOf(false); private set

    var btEnabled by mutableStateOf(false); private set
    var btDevice by mutableStateOf(""); private set
    var airplane by mutableStateOf(false); private set
    var locationOn by mutableStateOf(false); private set
    var torch by mutableStateOf(false); private set
    var autoRotate by mutableStateOf(false); private set
    var dnd by mutableStateOf(false); private set
    var ringer by mutableIntStateOf(AudioManager.RINGER_MODE_NORMAL); private set
    var darkMode by mutableStateOf(true); private set
    var hotspot by mutableStateOf(false); private set

    var brightness by mutableFloatStateOf(0.5f); private set
    var autoBrightness by mutableStateOf(false); private set
    var volume by mutableFloatStateOf(0.5f); private set

    private val wifi get() = ctx.getSystemService(WifiManager::class.java)
    private val cm get() = ctx.getSystemService(ConnectivityManager::class.java)
    private val tm get() = ctx.getSystemService(TelephonyManager::class.java)
    private val audio get() = ctx.getSystemService(AudioManager::class.java)
    private val power get() = ctx.getSystemService(PowerManager::class.java)
    private val nm get() = ctx.getSystemService(NotificationManager::class.java)
    private val cam get() = ctx.getSystemService(CameraManager::class.java)
    private val bt: BluetoothAdapter? get() = ctx.getSystemService(BluetoothManager::class.java)?.adapter
    private var torchId: String? = null

    fun start(context: Context) {
        if (started) return
        started = true
        ctx = context.applicationContext

        val filter = IntentFilter().apply {
            addAction(Intent.ACTION_TIME_TICK)
            addAction(Intent.ACTION_TIME_CHANGED)
            addAction(Intent.ACTION_TIMEZONE_CHANGED)
            addAction(Intent.ACTION_BATTERY_CHANGED)
            addAction(PowerManager.ACTION_POWER_SAVE_MODE_CHANGED)
            addAction(WifiManager.WIFI_STATE_CHANGED_ACTION)
            addAction(WifiManager.RSSI_CHANGED_ACTION)
            addAction(WifiManager.NETWORK_STATE_CHANGED_ACTION)
            addAction("android.net.wifi.WIFI_AP_STATE_CHANGED")
            addAction(BluetoothAdapter.ACTION_STATE_CHANGED)
            addAction(BluetoothAdapter.ACTION_CONNECTION_STATE_CHANGED)
            addAction(Intent.ACTION_AIRPLANE_MODE_CHANGED)
            addAction(LocationManager.MODE_CHANGED_ACTION)
            addAction(AudioManager.RINGER_MODE_CHANGED_ACTION)
            addAction("android.media.VOLUME_CHANGED_ACTION")
            addAction(NotificationManager.ACTION_INTERRUPTION_FILTER_CHANGED)
            addAction(Intent.ACTION_CONFIGURATION_CHANGED)
            addAction("android.intent.action.SIM_STATE_CHANGED")
        }
        val sticky = ctx.registerReceiver(object : BroadcastReceiver() {
            override fun onReceive(c: Context, i: Intent) = onBroadcast(i)
        }, filter, Context.RECEIVER_EXPORTED)
        sticky?.let(::onBroadcast)

        val observer = object : ContentObserver(main) {
            override fun onChange(selfChange: Boolean) = readSettings()
        }
        val cr = ctx.contentResolver
        listOf(
            Settings.System.getUriFor(Settings.System.SCREEN_BRIGHTNESS),
            Settings.System.getUriFor(Settings.System.SCREEN_BRIGHTNESS_MODE),
            Settings.System.getUriFor(Settings.System.ACCELEROMETER_ROTATION),
            Settings.Global.getUriFor("mobile_data"),
        ).forEach { cr.registerContentObserver(it, false, observer) }

        tryOr(Unit) {
            cm.registerDefaultNetworkCallback(object : ConnectivityManager.NetworkCallback() {
                override fun onCapabilitiesChanged(network: Network, caps: NetworkCapabilities) = main.post(::readNetwork).let { }
                override fun onLost(network: Network) = main.post(::readNetwork).let { }
            })
        }
        tryOr(Unit) {
            tm.registerTelephonyCallback(ctx.mainExecutor, object : TelephonyCallback(),
                TelephonyCallback.SignalStrengthsListener,
                TelephonyCallback.DisplayInfoListener,
                TelephonyCallback.DataConnectionStateListener {
                override fun onSignalStrengthsChanged(s: SignalStrength) { cellLevel = s.level }
                override fun onDisplayInfoChanged(info: TelephonyDisplayInfo) { cellType = networkLabel(info) }
                override fun onDataConnectionStateChanged(state: Int, networkType: Int) = readSettings()
            })
        }
        tryOr(Unit) {
            torchId = cam.cameraIdList.firstOrNull {
                cam.getCameraCharacteristics(it).get(CameraCharacteristics.FLASH_INFO_AVAILABLE) == true
            }
            cam.registerTorchCallback(object : CameraManager.TorchCallback() {
                override fun onTorchModeChanged(cameraId: String, enabled: Boolean) {
                    if (cameraId == torchId) torch = enabled
                }
            }, main)
        }
        readAll()
    }

    private fun onBroadcast(i: Intent) {
        when (i.action) {
            Intent.ACTION_TIME_TICK, Intent.ACTION_TIME_CHANGED, Intent.ACTION_TIMEZONE_CHANGED ->
                now = System.currentTimeMillis()
            Intent.ACTION_BATTERY_CHANGED -> {
                val level = i.getIntExtra(BatteryManager.EXTRA_LEVEL, 100)
                val scale = i.getIntExtra(BatteryManager.EXTRA_SCALE, 100).coerceAtLeast(1)
                batteryLevel = level * 100 / scale
                val status = i.getIntExtra(BatteryManager.EXTRA_STATUS, 0)
                charging = status == BatteryManager.BATTERY_STATUS_CHARGING || status == BatteryManager.BATTERY_STATUS_FULL
            }
            else -> readAll()
        }
    }

    private fun readAll() {
        readSettings()
        readNetwork()
        powerSave = power.isPowerSaveMode
        airplane = Settings.Global.getInt(ctx.contentResolver, Settings.Global.AIRPLANE_MODE_ON, 0) == 1
        locationOn = tryOr(false) { ctx.getSystemService(LocationManager::class.java).isLocationEnabled }
        ringer = audio.ringerMode
        dnd = nm.currentInterruptionFilter != NotificationManager.INTERRUPTION_FILTER_ALL
        val max = audio.getStreamMaxVolume(AudioManager.STREAM_MUSIC).coerceAtLeast(1)
        volume = audio.getStreamVolume(AudioManager.STREAM_MUSIC) / max.toFloat()
        darkMode = android.content.res.Resources.getSystem().configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES
        btEnabled = tryOr(false) { bt?.isEnabled == true }
        btDevice = try {
            bt?.bondedDevices?.firstOrNull { d ->
                d.javaClass.getMethod("isConnected").invoke(d) as Boolean
            }?.name.orEmpty()
        } catch (_: SecurityException) { "" } catch (_: ReflectiveOperationException) { "" }
        hotspot = tryOr(false) { wifi.javaClass.getMethod("isWifiApEnabled").invoke(wifi) as Boolean }
        simReady = tryOr(false) { tm.simState == TelephonyManager.SIM_STATE_READY }
        carrier = tryOr("") { tm.networkOperatorName.orEmpty() }
    }

    private fun readSettings() {
        val cr = ctx.contentResolver
        brightness = gammaToLinearInverse(Settings.System.getInt(cr, Settings.System.SCREEN_BRIGHTNESS, 128))
        autoBrightness = Settings.System.getInt(cr, Settings.System.SCREEN_BRIGHTNESS_MODE, 0) == 1
        autoRotate = Settings.System.getInt(cr, Settings.System.ACCELEROMETER_ROTATION, 0) == 1
        mobileData = try { tm.isDataEnabled } catch (_: SecurityException) { false } catch (_: UnsupportedOperationException) { false }
    }

    private fun readNetwork() {
        wifiEnabled = tryOr(false) { wifi.isWifiEnabled }
        val caps = tryOr(null) { cm.getNetworkCapabilities(cm.activeNetwork) }
        wifiConnected = caps?.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) == true
        val info: WifiInfo? = tryOr(null) { @Suppress("DEPRECATION") wifi.connectionInfo }
        wifiLevel = if (wifiConnected && info != null) wifi.calculateSignalLevel(info.rssi).coerceIn(0, 4) else 0
        wifiName = if (wifiConnected) info?.ssid?.trim('"')?.takeIf { it != "<unknown ssid>" }.orEmpty() else ""
    }

    private fun networkLabel(info: TelephonyDisplayInfo): String = when {
        info.overrideNetworkType == TelephonyDisplayInfo.OVERRIDE_NETWORK_TYPE_NR_NSA ||
            info.overrideNetworkType == TelephonyDisplayInfo.OVERRIDE_NETWORK_TYPE_NR_ADVANCED ||
            info.networkType == TelephonyManager.NETWORK_TYPE_NR -> "5G"
        info.networkType == TelephonyManager.NETWORK_TYPE_LTE -> "LTE"
        info.networkType == TelephonyManager.NETWORK_TYPE_UNKNOWN -> ""
        info.networkType in setOf(
            TelephonyManager.NETWORK_TYPE_HSPA, TelephonyManager.NETWORK_TYPE_HSPAP,
            TelephonyManager.NETWORK_TYPE_HSDPA, TelephonyManager.NETWORK_TYPE_HSUPA,
            TelephonyManager.NETWORK_TYPE_UMTS,
        ) -> "3G"
        else -> "2G"
    }

    // Perceptual brightness: the slider moves evenly to the eye, not evenly in backlight units.
    private fun gammaToLinearInverse(raw: Int): Float = Math.pow((raw.coerceIn(1, 255) / 255.0), 1 / 2.2).toFloat()
    private fun sliderToRaw(v: Float): Int = (Math.pow(v.coerceIn(0.02f, 1f).toDouble(), 2.2) * 255).toInt().coerceIn(1, 255)

    // ---- Actions ----

    fun changeBrightness(v: Float) {
        brightness = v
        Settings.System.putInt(ctx.contentResolver, Settings.System.SCREEN_BRIGHTNESS_MODE, 0)
        Settings.System.putInt(ctx.contentResolver, Settings.System.SCREEN_BRIGHTNESS, sliderToRaw(v))
    }

    fun changeAutoBrightness(on: Boolean) {
        Settings.System.putInt(ctx.contentResolver, Settings.System.SCREEN_BRIGHTNESS_MODE, if (on) 1 else 0)
    }

    fun changeVolume(v: Float) {
        volume = v
        val max = audio.getStreamMaxVolume(AudioManager.STREAM_MUSIC)
        audio.setStreamVolume(AudioManager.STREAM_MUSIC, (v * max).toInt(), 0)
    }

    fun changeWifi(on: Boolean) = tryOr(Unit) { @Suppress("DEPRECATION") wifi.setWifiEnabled(on); wifiEnabled = on }

    fun changeBluetooth(on: Boolean) = tryOr(Unit) {
        @Suppress("DEPRECATION", "MissingPermission")
        if (on) bt?.enable() else bt?.disable()
        btEnabled = on
    }

    fun changeMobileData(on: Boolean) = tryOr(Unit) { tm.isDataEnabled = on; mobileData = on }

    fun changeAirplane(on: Boolean) = tryOr(Unit) {
        cm.javaClass.getMethod("setAirplaneMode", Boolean::class.javaPrimitiveType).invoke(cm, on)
        airplane = on
    }

    fun changeLocation(on: Boolean) = tryOr(Unit) {
        val lm = ctx.getSystemService(LocationManager::class.java)
        lm.javaClass.getMethod("setLocationEnabledForUser", Boolean::class.javaPrimitiveType, android.os.UserHandle::class.java)
            .invoke(lm, on, Process.myUserHandle())
        locationOn = on
    }

    fun changeTorch(on: Boolean) = tryOr(Unit) { torchId?.let { cam.setTorchMode(it, on) } }

    fun changeAutoRotate(on: Boolean) {
        Settings.System.putInt(ctx.contentResolver, Settings.System.ACCELEROMETER_ROTATION, if (on) 1 else 0)
    }

    fun changeDnd(on: Boolean) = tryOr(Unit) {
        // Zen mode 1 = priority only, 0 = off.
        nm.javaClass.getMethod("setZenMode", Int::class.javaPrimitiveType, android.net.Uri::class.java, String::class.java)
            .invoke(nm, if (on) 1 else 0, null, "NexiOS")
        dnd = on
    }

    fun cycleRinger() = selectRinger((ringer + 2) % 3)

    fun selectRinger(next: Int) {
        tryOr(Unit) {
            audio.javaClass.getMethod("setRingerModeInternal", Int::class.javaPrimitiveType).invoke(audio, next)
        }
        ringer = audio.ringerMode
    }

    fun changeDarkMode(on: Boolean) = tryOr(Unit) {
        val ui = ctx.getSystemService(UiModeManager::class.java)
        ui.javaClass.getMethod("setNightModeActivated", Boolean::class.javaPrimitiveType).invoke(ui, on)
        darkMode = on
    }

    fun changePowerSave(on: Boolean) = tryOr(Unit) {
        power.javaClass.getMethod("setPowerSaveModeEnabled", Boolean::class.javaPrimitiveType).invoke(power, on)
        powerSave = on
    }

    fun changeHotspot(on: Boolean) = tryOr(Unit) {
        val tether = ctx.getSystemService("tethering")!!
        val cls = tether.javaClass
        if (on) {
            val reqBuilder = Class.forName("android.net.TetheringManager\$TetheringRequest\$Builder")
                .getConstructor(Int::class.javaPrimitiveType).newInstance(0)
            val req = reqBuilder.javaClass.getMethod("build").invoke(reqBuilder)
            val cbClass = Class.forName("android.net.TetheringManager\$StartTetheringCallback")
            val cb = java.lang.reflect.Proxy.newProxyInstance(cbClass.classLoader, arrayOf(cbClass)) { _, _, _ -> null }
            cls.getMethod("startTethering", req.javaClass, java.util.concurrent.Executor::class.java, cbClass)
                .invoke(tether, req, ctx.mainExecutor, cb)
        } else {
            cls.getMethod("stopTethering", Int::class.javaPrimitiveType).invoke(tether, 0)
        }
        hotspot = on
    }

    /** Sends a key through the input system; used for the screenshot chord and media keys. */
    fun injectKey(code: Int) = tryOr(Unit) {
        val im = ctx.getSystemService(android.hardware.input.InputManager::class.java)
        val inject = im.javaClass.getMethod("injectInputEvent", android.view.InputEvent::class.java, Int::class.javaPrimitiveType)
        val t = android.os.SystemClock.uptimeMillis()
        inject.invoke(im, KeyEvent(t, t, KeyEvent.ACTION_DOWN, code, 0), 0)
        inject.invoke(im, KeyEvent(t, t, KeyEvent.ACTION_UP, code, 0), 0)
    }

    fun screenshot() = injectKey(KeyEvent.KEYCODE_SYSRQ)

    fun context(): Context = ctx
}

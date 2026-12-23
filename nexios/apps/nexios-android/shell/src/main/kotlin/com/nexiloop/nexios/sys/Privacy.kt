package com.nexiloop.nexios.sys

import android.app.AppOpsManager
import android.content.Context
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.sys.Hidden.tryOr

/** Which apps are using the camera, microphone or location, and the switches that cut them off. */
object Privacy {
    enum class Sensor(val label: String, val op: String, val id: Int) {
        Camera("Camera", AppOpsManager.OPSTR_CAMERA, 2),
        Mic("Microphone", AppOpsManager.OPSTR_RECORD_AUDIO, 1),
        Location("Location", AppOpsManager.OPSTR_FINE_LOCATION, 0),
    }

    class Access(val pkg: String, val sensor: Sensor, val time: Long, val running: Boolean)

    /** Packages using each sensor right now. */
    val active = mutableStateMapOf<Sensor, Set<String>>()
    var cameraBlocked by mutableStateOf(false); private set
    var micBlocked by mutableStateOf(false); private set

    private lateinit var ctx: Context
    private val ops get() = ctx.getSystemService(AppOpsManager::class.java)

    fun inUse(s: Sensor) = !active[s].isNullOrEmpty()

    fun start(context: Context) {
        ctx = context.applicationContext
        tryOr(Unit) {
            ops.startWatchingActive(
                arrayOf(Sensor.Camera.op, Sensor.Mic.op, Sensor.Location.op, AppOpsManager.OPSTR_COARSE_LOCATION, "android:phone_call_microphone", "android:phone_call_camera"),
                ctx.mainExecutor,
            ) { op, _, pkg, on ->
                val s = when (op) {
                    Sensor.Camera.op, "android:phone_call_camera" -> Sensor.Camera
                    Sensor.Mic.op, "android:phone_call_microphone" -> Sensor.Mic
                    else -> Sensor.Location
                }
                val now = active[s].orEmpty()
                active[s] = if (on) now + pkg else now - pkg
            }
        }
        refresh()
    }

    private val um get() = ctx.getSystemService(android.os.UserManager::class.java)
    private fun rule(s: Sensor) = if (s == Sensor.Camera) "no_camera" else android.os.UserManager.DISALLOW_UNMUTE_MICROPHONE

    fun refresh() {
        cameraBlocked = tryOr(false) { um.hasUserRestriction(rule(Sensor.Camera)) }
        micBlocked = tryOr(false) { um.hasUserRestriction(rule(Sensor.Mic)) }
    }

    /** Cuts the camera or microphone off for every app: the camera refuses to open and the microphone records silence. */
    fun block(s: Sensor, on: Boolean) {
        tryOr(Unit) {
            @Suppress("DEPRECATION")
            um.setUserRestriction(rule(s), on)
            if (s == Sensor.Mic) ctx.getSystemService(android.media.AudioManager::class.java).isMicrophoneMute = on
        }
        refresh()
    }

    /** Every use of the camera, microphone and location in the last day, newest first. */
    fun history(): List<Access> = tryOr(emptyList()) {
        val names = arrayOf(Sensor.Camera.op, Sensor.Mic.op, Sensor.Location.op)
        @Suppress("UNCHECKED_CAST")
        val pkgs = AppOpsManager::class.java.getMethod("getPackagesForOps", Array<String>::class.java).invoke(ops, names) as? List<Any> ?: return emptyList()
        val since = System.currentTimeMillis() - 24 * 3600_000L
        val out = ArrayList<Access>()
        for (p in pkgs) {
            val pkg = p.javaClass.getMethod("getPackageName").invoke(p) as String
            if (pkg == ctx.packageName) continue
            @Suppress("UNCHECKED_CAST")
            val entries = p.javaClass.getMethod("getOps").invoke(p) as List<Any>
            for (e in entries) {
                val op = e.javaClass.getMethod("getOpStr").invoke(e) as String
                val s = Sensor.entries.firstOrNull { it.op == op } ?: continue
                val t = e.javaClass.getMethod("getLastAccessTime", Int::class.javaPrimitiveType).invoke(e, 31) as Long
                val running = e.javaClass.getMethod("isRunning").invoke(e) as Boolean
                if (t >= since || running) out.add(Access(pkg, s, t, running))
            }
        }
        out.sortedWith(compareByDescending<Access> { it.running }.thenByDescending { it.time })
    }
}

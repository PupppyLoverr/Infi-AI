package com.nexiloop.nexios.apps.clock

import android.app.AlarmManager
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.media.AudioAttributes
import android.media.Ringtone
import android.media.RingtoneManager
import android.os.VibrationEffect
import android.os.Vibrator
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.NexiApp
import com.nexiloop.nexios.R
import com.nexiloop.nexios.ui.Prefs
import java.util.Calendar

data class Alarm(val id: Int, val hour: Int, val minute: Int, val days: Int, val enabled: Boolean, val label: String) {
    /** Next time this alarm fires after [from], or null when it is off. Bit 0 of [days] is Monday. */
    fun next(from: Long = System.currentTimeMillis()): Long? {
        if (!enabled) return null
        val c = Calendar.getInstance().apply {
            timeInMillis = from
            set(Calendar.HOUR_OF_DAY, hour); set(Calendar.MINUTE, minute); set(Calendar.SECOND, 0); set(Calendar.MILLISECOND, 0)
        }
        if (c.timeInMillis <= from) c.add(Calendar.DAY_OF_YEAR, 1)
        if (days != 0) repeat(7) {
            val bit = (c.get(Calendar.DAY_OF_WEEK) + 5) % 7
            if (days and (1 shl bit) != 0) return c.timeInMillis
            c.add(Calendar.DAY_OF_YEAR, 1)
        }
        return c.timeInMillis
    }

    fun encode() = "$id|$hour|$minute|$days|$enabled|${label.replace('|', ' ').replace('\n', ' ')}"

    companion object {
        fun decode(s: String): Alarm? = s.split('|', limit = 6).takeIf { it.size == 6 }?.let {
            runCatching { Alarm(it[0].toInt(), it[1].toInt(), it[2].toInt(), it[3].toInt(), it[4].toBoolean(), it[5]) }.getOrNull()
        }
    }
}

/** What is ringing right now, shown by [RingActivity]. */
data class Ringing(val timer: Boolean, val title: String, val alarmId: Int = -1)

/**
 * Timer, stopwatch and alarms. All times are wall-clock anchors saved to preferences, so state
 * survives the process and a reboot; nothing ticks while the screen is not showing it.
 */
object ClockEngine {
    private const val LIVE = "clock_live"
    private const val RING = "clock_ring"
    private const val N_TIMER = 41
    private const val N_STOPWATCH = 42
    private const val N_RING = 43
    const val ACT_TIMER_DONE = "com.nexiloop.nexios.clock.TIMER_DONE"
    const val ACT_ALARM = "com.nexiloop.nexios.clock.ALARM"
    const val ACT_TIMER_TOGGLE = "com.nexiloop.nexios.clock.TIMER_TOGGLE"
    const val ACT_TIMER_CANCEL = "com.nexiloop.nexios.clock.TIMER_CANCEL"
    const val ACT_SW_TOGGLE = "com.nexiloop.nexios.clock.SW_TOGGLE"
    const val ACT_SW_RESET = "com.nexiloop.nexios.clock.SW_RESET"
    const val ACT_DISMISS = "com.nexiloop.nexios.clock.DISMISS"
    const val ACT_SNOOZE = "com.nexiloop.nexios.clock.SNOOZE"

    private val ctx: Context get() = NexiApp.instance
    private val nm get() = ctx.getSystemService(NotificationManager::class.java)
    private val am get() = ctx.getSystemService(AlarmManager::class.java)

    // Timer: running when timerEnd > 0, paused when timerLeft > 0.
    var timerTotal by mutableLongStateOf(Prefs.string("clk_t_total", "0").toLong()); private set
    var timerEnd by mutableLongStateOf(Prefs.string("clk_t_end", "0").toLong()); private set
    var timerLeft by mutableLongStateOf(Prefs.string("clk_t_left", "0").toLong()); private set
    val timerActive get() = timerEnd > 0 || timerLeft > 0

    // Stopwatch: running when swStart > 0; swBase is time banked before the current run.
    var swStart by mutableLongStateOf(Prefs.string("clk_s_start", "0").toLong()); private set
    var swBase by mutableLongStateOf(Prefs.string("clk_s_base", "0").toLong()); private set
    val laps = mutableStateListOf<Long>().apply {
        addAll(Prefs.string("clk_s_laps", "").split(',').mapNotNull { it.toLongOrNull() })
    }

    val alarms = mutableStateListOf<Alarm>().apply {
        addAll(Prefs.string("clk_alarms", "").split('\n').mapNotNull(Alarm::decode))
    }
    val cities = mutableStateListOf<String>().apply {
        addAll(Prefs.string("clk_cities", "Europe/London\nAmerica/New_York\nAsia/Tokyo").split('\n').filter { it.isNotEmpty() })
    }

    var ringing by mutableStateOf<Ringing?>(null); private set
    private var tone: Ringtone? = null

    private fun channels() {
        if (nm.getNotificationChannel(LIVE) == null) {
            nm.createNotificationChannel(NotificationChannel(LIVE, "Timers and stopwatch", NotificationManager.IMPORTANCE_LOW).apply { setShowBadge(false) })
            nm.createNotificationChannel(NotificationChannel(RING, "Alarms", NotificationManager.IMPORTANCE_HIGH).apply {
                setSound(null, null); setBypassDnd(true); lockscreenVisibility = Notification.VISIBILITY_PUBLIC
            })
        }
    }

    private fun broadcast(action: String, id: Int = 0): PendingIntent = PendingIntent.getBroadcast(
        ctx, id, Intent(action).setClass(ctx, ClockReceiver::class.java).putExtra("id", id),
        PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
    )

    private fun openApp(tab: Int): PendingIntent = PendingIntent.getActivity(
        ctx, tab, Intent(ctx, ClockActivity::class.java).putExtra("tab", tab).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_SINGLE_TOP),
        PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
    )

    private fun action(label: String, pi: PendingIntent) =
        Notification.Action.Builder(null, label, pi).build()

    // ---- Timer ----

    fun startTimer(millis: Long) {
        if (millis <= 0) return
        timerTotal = millis
        timerLeft = 0
        timerEnd = System.currentTimeMillis() + millis
        saveTimer()
    }

    fun toggleTimer() {
        if (timerEnd > 0) {
            timerLeft = (timerEnd - System.currentTimeMillis()).coerceAtLeast(1)
            timerEnd = 0
        } else if (timerLeft > 0) {
            timerEnd = System.currentTimeMillis() + timerLeft
            timerLeft = 0
        }
        saveTimer()
    }

    fun addToTimer(millis: Long) {
        if (timerEnd > 0) timerEnd += millis else if (timerLeft > 0) timerLeft += millis else return
        timerTotal += millis
        saveTimer()
    }

    fun cancelTimer() {
        timerEnd = 0; timerLeft = 0
        saveTimer()
    }

    private fun saveTimer() {
        Prefs.set("clk_t_total", timerTotal.toString())
        Prefs.set("clk_t_end", timerEnd.toString())
        Prefs.set("clk_t_left", timerLeft.toString())
        am.cancel(broadcast(ACT_TIMER_DONE))
        if (timerEnd > 0) schedule(timerEnd, broadcast(ACT_TIMER_DONE))
        showTimer()
    }

    private fun schedule(at: Long, intent: PendingIntent, alarm: Boolean = false) {
        try {
            if (alarm) am.setAlarmClock(AlarmManager.AlarmClockInfo(at, openApp(0)), intent)
            else am.setExactAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, at, intent)
        } catch (_: SecurityException) {
            am.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, at, intent)
            android.widget.Toast.makeText(ctx, "Allow Alarms & reminders for precise timing", android.widget.Toast.LENGTH_LONG).show()
        }
    }

    private fun showTimer() {
        channels()
        if (!timerActive) return nm.cancel(N_TIMER)
        val running = timerEnd > 0
        val b = Notification.Builder(ctx, LIVE)
            .setSmallIcon(R.drawable.ic_stat_timer)
            .setContentTitle("Timer")
            .setContentText(if (running) "Running" else "Paused, ${format(timerLeft)} left")
            .setCategory(Notification.CATEGORY_ALARM)
            .setOngoing(true).setOnlyAlertOnce(true).setContentIntent(openApp(3))
            .addAction(action(if (running) "Pause" else "Resume", broadcast(ACT_TIMER_TOGGLE)))
            .addAction(action("Cancel", broadcast(ACT_TIMER_CANCEL)))
        if (running) b.setWhen(timerEnd).setUsesChronometer(true).setChronometerCountDown(true).setShowWhen(true)
        else b.setShowWhen(false)
        nm.notify(N_TIMER, b.build())
    }

    // ---- Stopwatch ----

    fun stopwatchElapsed(now: Long = System.currentTimeMillis()) = swBase + if (swStart > 0) now - swStart else 0

    fun toggleStopwatch() {
        val now = System.currentTimeMillis()
        if (swStart > 0) { swBase += now - swStart; swStart = 0 } else swStart = now
        saveStopwatch()
    }

    fun lap() {
        if (swStart > 0) { laps.add(0, stopwatchElapsed()); saveStopwatch() }
    }

    fun resetStopwatch() {
        swStart = 0; swBase = 0; laps.clear()
        saveStopwatch()
    }

    private fun saveStopwatch() {
        Prefs.set("clk_s_start", swStart.toString())
        Prefs.set("clk_s_base", swBase.toString())
        Prefs.set("clk_s_laps", laps.joinToString(","))
        showStopwatch()
    }

    private fun showStopwatch() {
        channels()
        if (swStart == 0L && swBase == 0L) return nm.cancel(N_STOPWATCH)
        val running = swStart > 0
        val b = Notification.Builder(ctx, LIVE)
            .setSmallIcon(R.drawable.ic_stat_timer)
            .setContentTitle("Stopwatch")
            .setContentText(if (running) "Running" else "Paused at ${format(swBase)}")
            .setCategory(Notification.CATEGORY_STOPWATCH)
            .setOngoing(running).setOnlyAlertOnce(true).setContentIntent(openApp(2))
            .addAction(action(if (running) "Pause" else "Resume", broadcast(ACT_SW_TOGGLE)))
            .addAction(action("Reset", broadcast(ACT_SW_RESET)))
        if (running) b.setWhen(swStart - swBase).setUsesChronometer(true).setShowWhen(true) else b.setShowWhen(false)
        nm.notify(N_STOPWATCH, b.build())
    }

    // ---- Alarms ----

    fun saveAlarm(a: Alarm) {
        val i = alarms.indexOfFirst { it.id == a.id }
        if (i >= 0) alarms[i] = a else alarms.add(a)
        alarms.sortBy { it.hour * 60 + it.minute }
        persistAlarms()
    }

    fun deleteAlarm(id: Int) {
        alarms.removeAll { it.id == id }
        am.cancel(broadcast(ACT_ALARM, id))
        persistAlarms()
    }

    fun newAlarmId() = (alarms.maxOfOrNull { it.id } ?: 100) + 1

    private fun persistAlarms() {
        Prefs.set("clk_alarms", alarms.joinToString("\n") { it.encode() })
        scheduleAlarms()
    }

    /** Re-arms every enabled alarm; called after edits, after one fires and after boot. */
    fun scheduleAlarms() {
        alarms.forEach { a ->
            val pi = broadcast(ACT_ALARM, a.id)
            val at = a.next()
            if (at == null) am.cancel(pi) else schedule(at, pi, alarm = true)
        }
    }

    fun saveCities() = Prefs.set("clk_cities", cities.joinToString("\n"))

    // ---- Ringing ----

    fun onTimerDone() {
        if (timerEnd == 0L) return
        timerEnd = 0; timerLeft = 0
        saveTimer()
        ring(Ringing(true, "Timer finished"))
    }

    fun onAlarm(id: Int) {
        val a = alarms.firstOrNull { it.id == id } ?: return
        // A one-off alarm switches itself off; a repeating one is armed for its next day.
        if (a.days == 0) saveAlarm(a.copy(enabled = false)) else scheduleAlarms()
        ring(Ringing(false, a.label.ifEmpty { "Alarm" }, id))
    }

    private fun ring(r: Ringing) {
        channels()
        ringing = r
        val full = PendingIntent.getActivity(
            ctx, 9, Intent(ctx, RingActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_NO_USER_ACTION),
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE,
        )
        val b = Notification.Builder(ctx, RING)
            .setSmallIcon(R.drawable.ic_stat_timer)
            .setContentTitle(r.title)
            .setContentText(if (r.timer) "Time is up" else format24(System.currentTimeMillis()))
            .setCategory(Notification.CATEGORY_ALARM)
            .setOngoing(true).setAutoCancel(false)
            .setFullScreenIntent(full, true).setContentIntent(full)
            .addAction(action("Dismiss", broadcast(ACT_DISMISS)))
        if (!r.timer) b.addAction(action("Snooze", broadcast(ACT_SNOOZE)))
        nm.notify(N_RING, b.build())
        runCatching {
            val uri = RingtoneManager.getDefaultUri(if (r.timer) RingtoneManager.TYPE_NOTIFICATION else RingtoneManager.TYPE_ALARM)
                ?: RingtoneManager.getDefaultUri(RingtoneManager.TYPE_RINGTONE)
            tone = RingtoneManager.getRingtone(ctx, uri)?.apply {
                audioAttributes = AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_ALARM).build()
                isLooping = true
                play()
            }
            ctx.getSystemService(Vibrator::class.java).vibrate(
                VibrationEffect.createWaveform(longArrayOf(0, 500, 500), 0),
                AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_ALARM).build(),
            )
        }
        // Stop by itself after ten minutes so an unattended phone does not ring forever.
        schedule(System.currentTimeMillis() + 600_000, broadcast(ACT_DISMISS))
    }

    fun dismiss(snooze: Boolean = false) {
        val r = ringing
        runCatching { tone?.stop(); ctx.getSystemService(Vibrator::class.java).cancel() }
        tone = null
        ringing = null
        nm.cancel(N_RING)
        am.cancel(broadcast(ACT_DISMISS))
        if (snooze && r != null && !r.timer) {
            schedule(System.currentTimeMillis() + 540_000, broadcast(ACT_ALARM, r.alarmId), alarm = true)
        }
    }

    /** After boot or a process restart: re-arm alarms and put live notifications back. */
    fun restore() {
        if (timerEnd in 1..System.currentTimeMillis()) { timerEnd = 0; timerLeft = 0 }
        if (timerActive) saveTimer()
        if (swStart > 0 || swBase > 0) showStopwatch()
        scheduleAlarms()
    }

    fun format(ms: Long): String {
        val s = (ms + 999) / 1000
        return if (s >= 3600) "%d:%02d:%02d".format(s / 3600, s % 3600 / 60, s % 60) else "%d:%02d".format(s / 60, s % 60)
    }

    fun format24(t: Long): String = android.text.format.DateFormat.getTimeFormat(ctx).format(java.util.Date(t))
}

class ClockReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        when (intent.action) {
            ClockEngine.ACT_TIMER_DONE -> ClockEngine.onTimerDone()
            ClockEngine.ACT_ALARM -> ClockEngine.onAlarm(intent.getIntExtra("id", -1))
            ClockEngine.ACT_TIMER_TOGGLE -> ClockEngine.toggleTimer()
            ClockEngine.ACT_TIMER_CANCEL -> ClockEngine.cancelTimer()
            ClockEngine.ACT_SW_TOGGLE -> ClockEngine.toggleStopwatch()
            ClockEngine.ACT_SW_RESET -> ClockEngine.resetStopwatch()
            ClockEngine.ACT_DISMISS -> ClockEngine.dismiss()
            ClockEngine.ACT_SNOOZE -> ClockEngine.dismiss(snooze = true)
        }
    }
}

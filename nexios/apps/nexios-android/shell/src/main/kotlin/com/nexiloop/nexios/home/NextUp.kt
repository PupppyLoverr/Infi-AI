package com.nexiloop.nexios.home

import android.app.AlarmManager
import android.content.Context
import android.os.UserManager
import android.text.format.DateFormat
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.NexiIcon
import org.json.JSONObject
import java.time.LocalDate
import java.time.LocalDateTime
import java.time.LocalTime
import java.time.ZoneId
import java.util.Date

/** The next thing in the user's day: a calendar event within a day, otherwise the next alarm. */
class NextUp(val icon: NexiIcon, val title: String, val detail: String, val wait: String, val widget: WidgetKind) {
    companion object {
        fun find(ctx: Context, now: Long): NextUp? {
            val zone = ZoneId.systemDefault()
            // Calendar data stays encrypted until the first unlock after a restart.
            val saved = if (ctx.getSystemService(UserManager::class.java).isUserUnlocked) ctx.getSharedPreferences("apps.calendar.CalendarActivity", Context.MODE_PRIVATE).all.values else emptyList()
            val event = saved.mapNotNull { raw ->
                runCatching {
                    val o = JSONObject(raw as String)
                    val at = LocalDateTime.of(LocalDate.parse(o.getString("day")), LocalTime.parse(o.getString("time"))).atZone(zone).toInstant().toEpochMilli()
                    Triple(at, o.getString("title"), o.getString("place"))
                }.getOrNull()
            }.filter { it.first in now..now + 86_400_000 }.minByOrNull { it.first }
            if (event != null) {
                return NextUp(Icons.Calendar, event.second, listOf(clock(ctx, event.first), event.third).filter { it.isNotBlank() }.joinToString(" · "), until(event.first - now), WidgetKind.Calendar)
            }
            val alarm = ctx.getSystemService(AlarmManager::class.java).nextAlarmClock ?: return null
            if (alarm.triggerTime - now > 86_400_000) return null
            return NextUp(Icons.Alarm, "Alarm", clock(ctx, alarm.triggerTime), until(alarm.triggerTime - now), WidgetKind.Clock)
        }

        private fun clock(ctx: Context, at: Long) = DateFormat.getTimeFormat(ctx).format(Date(at))

        fun until(ms: Long): String {
            val min = (ms / 60_000).coerceAtLeast(0)
            return if (min < 60) "$min min" else if (min % 60 == 0L) "${min / 60} h" else "${min / 60} h ${min % 60} min"
        }
    }
}

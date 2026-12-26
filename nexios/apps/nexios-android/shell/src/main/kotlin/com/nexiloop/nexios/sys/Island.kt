package com.nexiloop.nexios.sys

import android.app.Notification
import android.app.PendingIntent
import android.graphics.drawable.Icon
import android.os.Handler
import android.os.Looper
import android.service.notification.StatusBarNotification
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.graphics.ImageBitmap
import com.nexiloop.nexios.apps.call.CallService
import com.nexiloop.nexios.apps.call.Calls
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.NexiIcon

enum class IslandKind(val priority: Int) {
    Call(0), Navigation(1), Timer(2), Live(3), Media(4), Transfer(5), Desktop(6), Recording(7), Hotspot(8), Event(9), Shelf(10)
}

/** One live activity shown in Nexi Dynamic. */
data class IslandItem(
    val id: String,
    val kind: IslandKind,
    val glyph: NexiIcon,
    val title: String,
    val text: String = "",
    /** Short value shown on the trailing side of the pill, such as "4 min". */
    val short: String = "",
    val progress: Float? = null,
    /** Wall-clock anchor for a running timer; the pill renders the elapsed or remaining time. */
    val chronoBase: Long? = null,
    val countDown: Boolean = false,
    val art: ImageBitmap? = null,
    val smallIcon: Icon? = null,
    val pkg: String = "",
    val open: PendingIntent? = null,
    val actions: List<Notification.Action> = emptyList(),
    val transient: Boolean = false,
    /** An incoming call or sounding alarm: stays open, ahead of everything, until handled. */
    val ringing: Boolean = false,
)

/**
 * Nexi Dynamic's model. Items come from the media session, ongoing notifications
 * (calls, timers, navigation, transfers, Android Live Updates), system events and Nexi Link.
 */
object Island {
    private const val FLAG_PROMOTED_ONGOING = 1 shl 18
    private val main = Handler(Looper.getMainLooper())
    private val events = mutableStateListOf<IslandItem>()
    private val external = mutableStateListOf<IslandItem>()

    /** Id of the item the user pinned to the front by tapping its bubble. */
    var focusId by mutableStateOf<String?>(null)
    var expanded by mutableStateOf(false)

    val items: List<IslandItem> by derivedStateOf {
        val list = ArrayList<IslandItem>()
        list += events
        NotifStore.items.forEach { sbn -> fromNotification(sbn)?.let(list::add) }
        if (Media.active) {
            list += IslandItem(
                id = "media", kind = IslandKind.Media, glyph = Icons.Music,
                title = Media.title.ifEmpty { "Playing" }, text = Media.artist, art = Media.art, pkg = Media.pkg,
            )
        }
        if (Sys.hotspot) list += IslandItem("hotspot", IslandKind.Hotspot, Icons.Hotspot, "Hotspot on", "Sharing connection")
        list += external
        val sorted = list.distinctBy { it.id }.sortedBy { if (it.ringing) -2 else if (it.transient) -1 else it.kind.priority }
        val f = focusId
        if (f != null && sorted.any { it.id == f } && !sorted.first().transient && !sorted.first().ringing) {
            listOf(sorted.first { it.id == f }) + sorted.filter { it.id != f }
        } else sorted
    }

    /** Briefly shows a system event (charging, ringer change, device connected). */
    fun flash(item: IslandItem, millis: Long = 2600) {
        val e = item.copy(transient = true, kind = IslandKind.Event)
        events.removeAll { it.id == e.id }
        events.add(0, e)
        main.postDelayed({ events.removeAll { it.id == e.id } }, millis)
    }

    private val seen = HashSet<String>()

    /**
     * Heads-up: an important notification drops out of the island as an expanded card for a few
     * seconds. Ringing alarms and incoming calls stay in the island until they are handled.
     */
    fun headsUp(sbn: StatusBarNotification, importance: Int) {
        if (sbn.notification.channelId == CallService.CHANNEL && Calls.onScreen) return
        val n = sbn.notification
        val first = seen.add(sbn.key)
        if (!first && n.flags and Notification.FLAG_ONLY_ALERT_ONCE != 0) return
        if (importance < android.app.NotificationManager.IMPORTANCE_HIGH && n.fullScreenIntent == null) return
        if (n.flags and Notification.FLAG_GROUP_SUMMARY != 0 || PanelState.attached) return
        val item = fromNotification(sbn)
        if (item != null) {
            // Already a live activity: bring it forward and open it.
            if (n.fullScreenIntent != null) main.post { focusId = item.id; expanded = true }
            return
        }
        val x = n.extras
        val title = x.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
        val text = x.getCharSequence(Notification.EXTRA_TEXT)?.toString().orEmpty()
        if (title.isEmpty() && text.isEmpty()) return
        main.post {
            flash(
                IslandItem(
                    id = sbn.key, kind = IslandKind.Event, glyph = when (n.channelId) { "link_approvals" -> Icons.Laptop; "texts" -> Icons.Message; else -> Icons.Bell }, title = title.ifEmpty { text },
                    text = if (title.isEmpty()) "" else text, smallIcon = n.smallIcon, pkg = sbn.packageName,
                    open = n.contentIntent, actions = n.actions?.toList().orEmpty().take(3),
                ),
                5200,
            )
            expanded = true
        }
    }

    fun forget(key: String) {
        seen.remove(key)
        main.post { events.removeAll { it.id == key } }
    }

    /** Adds or updates an item owned by another subsystem (Nexi Link desktop tasks, Clock). */
    fun put(item: IslandItem) {
        val i = external.indexOfFirst { it.id == item.id }
        if (i >= 0) external[i] = item else external.add(item)
    }

    fun remove(id: String) {
        external.removeAll { it.id == id }
    }

    private fun fromNotification(sbn: StatusBarNotification): IslandItem? {
        val n = sbn.notification
        val x = n.extras
        if (x.containsKey(Notification.EXTRA_MEDIA_SESSION)) return null
        if (n.channelId == CallService.CHANNEL && Calls.onScreen) return null
        val ongoing = n.flags and Notification.FLAG_ONGOING_EVENT != 0
        val promoted = n.flags and FLAG_PROMOTED_ONGOING != 0 || x.getBoolean("android.requestPromotedOngoing", false)
        val title = x.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
        val text = x.getCharSequence(Notification.EXTRA_TEXT)?.toString().orEmpty()
        val max = x.getInt(Notification.EXTRA_PROGRESS_MAX, 0)
        val progress = if (max > 0 && !x.getBoolean(Notification.EXTRA_PROGRESS_INDETERMINATE, false)) {
            x.getInt(Notification.EXTRA_PROGRESS, 0) / max.toFloat()
        } else null
        val chrono = x.getBoolean(Notification.EXTRA_SHOW_CHRONOMETER, false)
        val down = x.getBoolean(Notification.EXTRA_CHRONOMETER_COUNT_DOWN, false)
        val short = x.getCharSequence("android.shortCriticalText")?.toString().orEmpty()
        val isCall = n.category == Notification.CATEGORY_CALL || x.containsKey("android.callType")
            // Dialers built on the old in-call UI mark an active call only by channel.
            || ongoing && n.channelId.orEmpty().contains("call", ignoreCase = true)

        val kind = when {
            isCall && ongoing -> IslandKind.Call
            ongoing && n.fullScreenIntent != null -> IslandKind.Call
            n.category == Notification.CATEGORY_NAVIGATION && ongoing -> IslandKind.Navigation
            chrono && (ongoing || n.category == Notification.CATEGORY_ALARM || n.category == Notification.CATEGORY_STOPWATCH) -> IslandKind.Timer
            promoted -> IslandKind.Live
            ongoing && progress != null -> IslandKind.Transfer
            else -> return null
        }
        val glyph = when (kind) {
            IslandKind.Call -> if (isCall) Icons.Phone else Icons.Alarm
            IslandKind.Navigation -> Icons.Navigation
            IslandKind.Timer -> if (down) Icons.Timer else Icons.Stopwatch
            IslandKind.Transfer -> Icons.Download
            else -> Icons.Bolt
        }
        return IslandItem(
            id = sbn.key, kind = kind, glyph = glyph, title = title.ifEmpty { text }, text = if (title.isEmpty()) "" else text,
            short = short, progress = progress, chronoBase = if (chrono) n.`when` else null, countDown = down,
            smallIcon = n.smallIcon, pkg = sbn.packageName, open = n.contentIntent,
            actions = n.actions?.toList().orEmpty().take(3),
            ringing = kind == IslandKind.Call && n.fullScreenIntent != null && !chrono,
        )
    }
}

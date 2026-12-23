package com.nexiloop.nexios.apps.calendar

import android.app.DatePickerDialog
import android.app.TimePickerDialog
import android.os.Bundle
import android.text.format.DateFormat
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.apps.settings.Field
import com.nexiloop.nexios.apps.settings.Group
import com.nexiloop.nexios.apps.settings.Item
import com.nexiloop.nexios.ui.*
import org.json.JSONObject
import java.time.LocalDate
import java.time.LocalTime
import java.time.format.DateTimeFormatter
import java.time.format.TextStyle
import java.time.temporal.WeekFields
import java.util.Locale
import java.util.UUID

internal fun monthCells(date: LocalDate, locale: Locale): List<LocalDate?> {
    val start = date.withDayOfMonth(1)
    val shift = (start.dayOfWeek.value - WeekFields.of(locale).firstDayOfWeek.value + 7) % 7
    val days = date.lengthOfMonth()
    return List(((shift + days + 6) / 7) * 7) { i ->
        if (i in shift until shift + days) start.plusDays((i - shift).toLong()) else null
    }
}

private data class Event(val id: String, val date: LocalDate, val time: LocalTime, val title: String, val place: String)

class CalendarActivity : ComponentActivity() {
    private val store by lazy { getPreferences(MODE_PRIVATE) }
    private val events = mutableStateListOf<Event>()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        events += store.all.mapNotNull { (key, raw) ->
            runCatching {
                val obj = JSONObject(raw as String)
                Event(key, LocalDate.parse(obj.getString("day")), LocalTime.parse(obj.getString("time")),
                    obj.getString("title"), obj.getString("place"))
            }.getOrNull()
        }
        setContent { NexiTheme { Calendar() } }
    }

    private fun save(event: Event) {
        val data = JSONObject().put("day", event.date.toString()).put("time", event.time.toString())
            .put("title", event.title).put("place", event.place)
        store.edit().putString(event.id, data.toString()).apply()
        events.removeAll { it.id == event.id }
        events.add(event)
    }

    /** Each event keeps one colour everywhere it appears. */
    private fun hue(e: Event) = AccentPresets[Math.floorMod(e.id.hashCode(), AccentPresets.size)]

    @Composable
    private fun Calendar() {
        val c = Nexi.colors
        val locale = Locale.getDefault()
        val today = LocalDate.now()
        var day by rememberSaveable { mutableStateOf(today) }
        var editing by rememberSaveable { mutableStateOf<String?>(null) }
        val timeFormat = DateTimeFormatter.ofPattern(if (DateFormat.is24HourFormat(this)) "HH:mm" else "h:mm a")
        val shortDate = DateTimeFormatter.ofPattern("EEE, d MMM yyyy")
        fun add() { editing = UUID.randomUUID().toString() }
        BoxWithConstraints(Modifier.fillMaxSize().background(c.bg).systemBarsPadding(), Alignment.TopCenter) {
            val wide = maxWidth >= 690.dp
            val grid = @Composable {
                Box {
                    Column(Modifier.fillMaxWidth()) {
                        Row(Modifier.padding(vertical = 12.dp)) {
                            val first = WeekFields.of(locale).firstDayOfWeek
                            repeat(7) { i ->
                                T(first.plus(i.toLong()).getDisplayName(TextStyle.NARROW, locale), Nexi.type.caption,
                                    c.textDim, Modifier.weight(1f), align = TextAlign.Center)
                            }
                        }
                        monthCells(day, locale).chunked(7).forEach { week ->
                            Row {
                                week.forEach { date ->
                                    Box(Modifier.weight(1f).height(44.dp), Alignment.Center) {
                                        if (date != null) {
                                            Box(Modifier.size(36.dp).clip(CircleShape)
                                                .background(if (day == date) c.accent else Color.Transparent)
                                                .pressable { day = date }, Alignment.Center) {
                                                T(date.dayOfMonth.toString(), Nexi.type.body,
                                                    when (date) { day -> c.onAccent; today -> c.accent; else -> c.text })
                                            }
                                            Row(Modifier.align(Alignment.BottomCenter), Arrangement.spacedBy(3.dp)) {
                                                events.filter { it.date == date }.sortedBy { it.time }.take(3).forEach {
                                                    Box(Modifier.size(4.dp).clip(CircleShape).background(hue(it)))
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            val agenda = @Composable {
                Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
                    Box(Modifier.fillMaxWidth().height(.6.dp).background(c.stroke))
                    T(if (day == today) "Today" else day.format(shortDate), Nexi.type.headline)
                    val list = events.filter { it.date == day }.sortedBy { it.time }
                    if (list.isEmpty()) Group { Item("Add an event", "Saved on this phone", Icons.Plus, onClick = ::add) }
                    list.forEach { event ->
                        Row(Modifier.fillMaxWidth().height(IntrinsicSize.Min)) {
                            T(event.time.format(timeFormat), Nexi.type.label, c.textDim, Modifier.width(66.dp).padding(top = 4.dp))
                            Row(Modifier.weight(1f).heightIn(min = 58.dp).fillMaxHeight().clip(Squircle(14.dp)).background(hue(event).copy(if (c.dark) .24f else .13f))
                                .pressable(scaleTo = .98f) { editing = event.id }) {
                                Box(Modifier.width(4.dp).fillMaxHeight().background(hue(event)))
                                Column(Modifier.padding(horizontal = 14.dp, vertical = 10.dp)) {
                                    T(event.title, Nexi.type.headline, maxLines = 2)
                                    if (event.place.isNotBlank()) T(event.place, Nexi.type.label, c.textDim, maxLines = 1)
                                }
                            }
                        }
                    }
                }
            }
            Column(Modifier.widthIn(max = if (wide) 1080.dp else 540.dp).fillMaxSize().verticalScroll(rememberScrollState())
                .padding(18.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
                Row(Modifier.padding(top = if (wide) 8.dp else 44.dp), verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        T(day.month.getDisplayName(TextStyle.FULL, locale), Nexi.type.display, maxLines = 1)
                        if (day.year != today.year) T("${day.year}", Nexi.type.label, c.textDim)
                    }
                    if (day != today) T("Today", Nexi.type.headline, c.accent, Modifier.pressable { day = today }.padding(12.dp))
                    Row(Modifier.clip(CircleShape).background(c.surface)) {
                        RoundButton(Icons.ChevronLeft, c.surface, c.text, 44.dp) { day = day.minusMonths(1) }
                        RoundButton(Icons.ChevronRight, c.surface, c.text, 44.dp) { day = day.plusMonths(1) }
                        RoundButton(Icons.Plus, c.surface, c.text, 44.dp, ::add)
                    }
                }
                if (wide) Row(horizontalArrangement = Arrangement.spacedBy(18.dp)) {
                    Box(Modifier.weight(1f)) { grid() }
                    Box(Modifier.weight(1f)) { agenda() }
                } else { grid(); agenda() }
            }
            editing?.let { id ->
                val event = events.find { it.id == id }
                var title by rememberSaveable(id) { mutableStateOf(event?.title.orEmpty()) }
                var place by rememberSaveable(id) { mutableStateOf(event?.place.orEmpty()) }
                var date by rememberSaveable(id) { mutableStateOf(event?.date ?: day) }
                var time by rememberSaveable(id) { mutableStateOf(event?.time ?: LocalTime.of(9, 0)) }
                var confirm by remember { mutableStateOf(false) }
                BackHandler { editing = null }
                Sheet({ editing = null }) {
                    Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                        T(if (event == null) "New event" else "Edit event", Nexi.type.title)
                        Field(title, { title = it.take(180) }, "Event title")
                        Field(place, { place = it.take(200) }, "Location")
                        Group {
                            Item("Date", value = date.format(shortDate), onClick = {
                                DatePickerDialog(this@CalendarActivity, { _, y, m, d -> date = LocalDate.of(y, m + 1, d) },
                                    date.year, date.monthValue - 1, date.dayOfMonth).show()
                            })
                            Item("Start", value = time.format(timeFormat), onClick = {
                                TimePickerDialog(this@CalendarActivity, { _, h, m -> time = LocalTime.of(h, m) },
                                    time.hour, time.minute, DateFormat.is24HourFormat(this@CalendarActivity)).show()
                            })
                        }
                        Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                            if (event != null) PillButton(if (confirm) "Confirm" else "Delete", c.surface, c.danger, Modifier.weight(1f)) {
                                if (!confirm) confirm = true else {
                                    store.edit().remove(id).apply()
                                    events.remove(event)
                                    editing = null
                                }
                            }
                            PillButton("Save", if (title.isBlank()) c.textFaint else c.accent, c.onAccent, Modifier.weight(1f)) {
                                if (title.isNotBlank()) {
                                    save(Event(id, date, time, title.trim(), place.trim()))
                                    day = date
                                    editing = null
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

package com.nexiloop.nexios.apps.clock

import android.content.Intent
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.snapping.rememberSnapFlingBehavior
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.runtime.withFrameMillis
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.ui.Empty
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.RoundButton
import com.nexiloop.nexios.ui.Sheet
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Motion
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiIcon
import com.nexiloop.nexios.ui.NexiSwitch
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.delay
import java.time.ZoneId
import java.time.ZonedDateTime
import java.time.format.DateTimeFormatter
import kotlin.math.abs

private val Tabular = "tnum"
private fun TextStyle.digits() = copy(fontFeatureSettings = Tabular)

class ClockActivity : ComponentActivity() {
    private var tab by mutableIntStateOf(0)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        tab = intent.getIntExtra("tab", savedInstanceState?.getInt("tab") ?: 0)
        setContent { NexiTheme { ClockApp(tab) { tab = it } } }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        if (intent.hasExtra("tab")) tab = intent.getIntExtra("tab", 0)
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        outState.putInt("tab", tab)
    }
}

/** Current time, refreshed every frame while [fast], otherwise once a second. Only runs while composed. */
@Composable
private fun rememberNow(fast: Boolean): Long {
    var now by remember { mutableLongStateOf(System.currentTimeMillis()) }
    LaunchedEffect(fast) {
        while (true) {
            if (fast) withFrameMillis { } else delay(1000 - System.currentTimeMillis() % 1000)
            now = System.currentTimeMillis()
        }
    }
    return now
}

@Composable
private fun ClockApp(tab: Int, onTab: (Int) -> Unit) {
    val c = Nexi.colors
    var editing by remember { mutableStateOf<Alarm?>(null) }
    var addingCity by remember { mutableStateOf(false) }
    BackHandler(editing != null || addingCity) { editing = null; addingCity = false }
    Box(Modifier.fillMaxSize().background(c.bg)) {
        Column(Modifier.fillMaxSize().statusBarsPadding()) {
            Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 16.dp, top = com.nexiloop.nexios.ui.appTitleInset, bottom = 6.dp), verticalAlignment = Alignment.CenterVertically) {
                T(listOf("Alarm", "World clock", "Stopwatch", "Timer")[tab], Nexi.type.display, modifier = Modifier.weight(1f))
                if (tab < 2) RoundButton(Icons.Plus, c.surface, c.text, 44.dp) {
                    if (tab == 0) {
                        val now = java.util.Calendar.getInstance()
                        editing = Alarm(-1, now.get(java.util.Calendar.HOUR_OF_DAY), now.get(java.util.Calendar.MINUTE), 0, true, "")
                    } else addingCity = true
                }
            }
            Box(Modifier.weight(1f).fillMaxWidth()) {
                when (tab) {
                    0 -> AlarmTab { editing = it }
                    1 -> WorldTab()
                    2 -> StopwatchTab()
                    else -> TimerTab()
                }
            }
        }
        TabBar(tab, onTab, Modifier.align(Alignment.BottomCenter))
        editing?.let { a -> AlarmEditor(a) { editing = null } }
        if (addingCity) CityPicker { addingCity = false }
    }
}

@Composable
private fun TabBar(tab: Int, onTab: (Int) -> Unit, modifier: Modifier) {
    val c = Nexi.colors
    val tabs = listOf(Icons.Alarm to "Alarm", Icons.Globe to "World", Icons.Stopwatch to "Stopwatch", Icons.Timer to "Timer")
    Row(
        modifier.navigationBarsPadding().padding(bottom = 14.dp).height(64.dp).clip(CircleShape).background(c.surfaceHigh).padding(6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        tabs.forEachIndexed { i, (icon, label) ->
            val on by animateFloatAsState(if (i == tab) 1f else 0f, Motion.snappy(), label = "tab")
            Row(
                Modifier.height(52.dp).clip(CircleShape).background(c.accent.copy(alpha = on)).pressable(scaleTo = 0.92f) { onTab(i) }
                    .padding(horizontal = 18.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Icon(icon, if (i == tab) c.onAccent else c.textDim, 22.dp)
                if (i == tab) {
                    Spacer(Modifier.width(8.dp))
                    T(label, Nexi.type.label, c.onAccent)
                }
            }
        }
    }
}



// ---- Alarm ----

private val DayNames = listOf("M", "T", "W", "T", "F", "S", "S")

private fun daysText(days: Int): String = when (days) {
    0 -> "Once"
    0x7F -> "Every day"
    0x1F -> "Weekdays"
    0x60 -> "Weekends"
    else -> listOf("Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun").filterIndexed { i, _ -> days and (1 shl i) != 0 }.joinToString(" ")
}

private fun untilText(at: Long, now: Long): String {
    val m = ((at - now) / 60000).coerceAtLeast(0) + 1
    return when {
        m >= 1440 -> "in ${m / 1440} d ${m % 1440 / 60} h"
        m >= 60 -> "in ${m / 60} h ${m % 60} min"
        else -> "in $m min"
    }
}

@Composable
private fun AlarmTab(onEdit: (Alarm) -> Unit) {
    val c = Nexi.colors
    val now = rememberNow(false)
    if (ClockEngine.alarms.isEmpty()) return Empty(Icons.Alarm, "No alarms", "Tap + to add one")
    LazyColumn(contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 10.dp, bottom = 120.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        items(ClockEngine.alarms, key = { it.id }) { a ->
            Row(
                Modifier.fillMaxWidth().clip(Squircle(26.dp)).background(c.surface).pressable(scaleTo = 0.98f) { onEdit(a) }
                    .padding(start = 22.dp, end = 18.dp, top = 16.dp, bottom = 16.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Column(Modifier.weight(1f)) {
                    T(
                        "%02d:%02d".format(a.hour, a.minute),
                        Nexi.type.display.copy(fontSize = 40.sp, lineHeight = 44.sp, fontWeight = FontWeight(560)).digits(),
                        if (a.enabled) c.text else c.textFaint,
                    )
                    val next = a.next(now)
                    T(
                        listOfNotNull(a.label.ifEmpty { null }, daysText(a.days), next?.let { untilText(it, now) }).joinToString("  ·  "),
                        Nexi.type.label, if (a.enabled) c.textDim else c.textFaint, maxLines = 1,
                    )
                }
                NexiSwitch(a.enabled, { ClockEngine.saveAlarm(a.copy(enabled = it)) })
            }
        }
    }
}


/** A snapping number wheel. [count] values starting at zero, wrapping around. */
@Composable
private fun Wheel(count: Int, value: Int, onChange: (Int) -> Unit, modifier: Modifier = Modifier, label: String = "") {
    val c = Nexi.colors
    val item = 56.dp
    val base = count * 200
    val state = rememberLazyListState(base + value - 1)
    val centre by remember { androidx.compose.runtime.derivedStateOf { state.firstVisibleItemIndex + 1 + if (state.firstVisibleItemScrollOffset > state.layoutInfo.visibleItemsInfo.firstOrNull()?.size?.div(2) ?: Int.MAX_VALUE) 1 else 0 } }
    LaunchedEffect(Unit) { snapshotFlow { centre }.collect { onChange(it % count) } }
    Box(modifier.height(item * 3), contentAlignment = Alignment.Center) {
        LazyColumn(state = state, flingBehavior = rememberSnapFlingBehavior(state), horizontalAlignment = Alignment.CenterHorizontally, modifier = Modifier.fillMaxWidth()) {
            items(count * 400) { i ->
                Box(Modifier.height(item).fillMaxWidth(), contentAlignment = Alignment.Center) {
                    val d = abs(i - centre)
                    T(
                        "%02d".format(i % count),
                        Nexi.type.display.copy(fontSize = 44.sp, fontWeight = FontWeight(if (d == 0) 600 else 450)).digits(),
                        if (d == 0) c.text else c.textFaint,
                    )
                }
            }
        }
        if (label.isNotEmpty()) T(label, Nexi.type.label, c.textDim, Modifier.align(Alignment.CenterEnd).padding(end = 6.dp, top = 14.dp))
    }
}


@Composable
private fun AlarmEditor(initial: Alarm, onDone: () -> Unit) {
    val c = Nexi.colors
    var a by remember { mutableStateOf(initial) }
    Sheet(onDone) {
        T(if (initial.id < 0) "New alarm" else "Edit alarm", Nexi.type.title)
        Row(Modifier.fillMaxWidth().padding(vertical = 10.dp), horizontalArrangement = Arrangement.Center, verticalAlignment = Alignment.CenterVertically) {
            Wheel(24, initial.hour, { a = a.copy(hour = it) }, Modifier.width(110.dp))
            T(":", Nexi.type.display.copy(fontSize = 40.sp), c.textDim)
            Wheel(60, initial.minute, { a = a.copy(minute = it) }, Modifier.width(110.dp))
        }
        Row(Modifier.fillMaxWidth().padding(vertical = 8.dp), horizontalArrangement = Arrangement.SpaceBetween) {
            DayNames.forEachIndexed { i, d ->
                val on = a.days and (1 shl i) != 0
                Box(
                    Modifier.size(40.dp).clip(CircleShape).background(if (on) c.accent else c.glassHigh)
                        .pressable(scaleTo = 0.88f) { a = a.copy(days = a.days xor (1 shl i)) },
                    contentAlignment = Alignment.Center,
                ) { T(d, Nexi.type.label, if (on) c.onAccent else c.textDim) }
            }
        }
        Box(Modifier.padding(vertical = 8.dp).fillMaxWidth().height(52.dp).clip(Squircle(18.dp)).background(c.glassHigh).padding(horizontal = 16.dp), contentAlignment = Alignment.CenterStart) {
            if (a.label.isEmpty()) T("Label", Nexi.type.body, c.textFaint)
            BasicTextField(a.label, { a = a.copy(label = it.take(40)) }, Modifier.fillMaxWidth(), textStyle = Nexi.type.body.copy(color = c.text), singleLine = true, cursorBrush = SolidColor(c.accent))
        }
        Row(Modifier.fillMaxWidth().padding(top = 10.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            if (initial.id >= 0) PillButton("Delete", c.danger.copy(alpha = 0.16f), c.danger, Modifier.weight(1f)) { ClockEngine.deleteAlarm(initial.id); onDone() }
            else PillButton("Cancel", c.glassHigh, c.text, Modifier.weight(1f), onDone)
            PillButton("Save", c.accent, c.onAccent, Modifier.weight(1f)) {
                ClockEngine.saveAlarm(a.copy(id = if (a.id < 0) ClockEngine.newAlarmId() else a.id, enabled = true))
                onDone()
            }
        }
    }
}

// ---- World clock ----

private fun cityName(zone: String) = zone.substringAfterLast('/').replace('_', ' ')

@Composable
private fun WorldTab() {
    val c = Nexi.colors
    val now = rememberNow(false)
    val here = remember(now / 60000) { ZonedDateTime.now() }
    val fmt = remember { DateTimeFormatter.ofPattern("HH:mm") }
    LazyColumn(contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 4.dp, bottom = 120.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        item {
            Column(Modifier.fillMaxWidth().padding(start = 8.dp, top = 8.dp, bottom = 18.dp)) {
                T(
                    remember(now / 1000) { ZonedDateTime.now().format(DateTimeFormatter.ofPattern("HH:mm:ss")) },
                    Nexi.type.display.copy(fontSize = 64.sp, lineHeight = 68.sp, fontWeight = FontWeight(560), letterSpacing = (-0.04).em).digits(),
                )
                T("${cityName(ZoneId.systemDefault().id)}  ·  ${here.format(DateTimeFormatter.ofPattern("EEEE d MMMM"))}", Nexi.type.body, c.textDim)
            }
        }
        items(ClockEngine.cities.toList(), key = { it }) { zone ->
            val there = remember(now / 60000, zone) { runCatching { ZonedDateTime.now(ZoneId.of(zone)) }.getOrNull() } ?: return@items
            val diff = (there.offset.totalSeconds - here.offset.totalSeconds) / 60
            val day = there.toLocalDate().compareTo(here.toLocalDate())
            Row(
                Modifier.fillMaxWidth().clip(Squircle(26.dp)).background(c.surface)
                    .pressable(scaleTo = 0.98f, onLongClick = { ClockEngine.cities.remove(zone); ClockEngine.saveCities() }) {}
                    .padding(horizontal = 22.dp, vertical = 16.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Column(Modifier.weight(1f)) {
                    T(cityName(zone), Nexi.type.headline)
                    val rel = when {
                        diff == 0 -> "Same time"
                        diff % 60 == 0 -> "${abs(diff) / 60} h ${if (diff > 0) "ahead" else "behind"}"
                        else -> "${abs(diff) / 60} h ${abs(diff) % 60} min ${if (diff > 0) "ahead" else "behind"}"
                    }
                    T(listOf(if (day > 0) "Tomorrow" else if (day < 0) "Yesterday" else "Today", rel).joinToString("  ·  "), Nexi.type.label, c.textDim)
                }
                T(there.format(fmt), Nexi.type.display.copy(fontSize = 34.sp, fontWeight = FontWeight(560)).digits())
            }
        }
        item { T("Hold a city to remove it", Nexi.type.caption, c.textFaint, Modifier.fillMaxWidth().padding(top = 6.dp), align = TextAlign.Center) }
    }
}

@Composable
private fun CityPicker(onDone: () -> Unit) {
    val c = Nexi.colors
    var q by remember { mutableStateOf("") }
    val zones = remember { ZoneId.getAvailableZoneIds().filter { it.contains('/') && !it.startsWith("Etc") && !it.startsWith("System") }.sortedBy { cityName(it) } }
    val list = remember(q) { zones.filter { cityName(it).contains(q.trim(), true) || it.contains(q.trim(), true) } }
    Sheet(onDone) {
        T("Add city", Nexi.type.title)
        Row(Modifier.padding(vertical = 12.dp).fillMaxWidth().height(50.dp).clip(CircleShape).background(c.glassHigh).padding(horizontal = 16.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.Search, c.textDim, 18.dp)
            Spacer(Modifier.width(10.dp))
            Box(Modifier.weight(1f)) {
                if (q.isEmpty()) T("Search cities", Nexi.type.body, c.textFaint)
                BasicTextField(q, { q = it }, Modifier.fillMaxWidth(), textStyle = Nexi.type.body.copy(color = c.text), singleLine = true, cursorBrush = SolidColor(c.accent))
            }
        }
        LazyColumn(Modifier.height(340.dp)) {
            items(list, key = { it }) { z ->
                val added = z in ClockEngine.cities
                Row(
                    Modifier.fillMaxWidth().height(52.dp).pressable(scaleTo = 0.98f) {
                        if (!added) { ClockEngine.cities.add(z); ClockEngine.saveCities() }
                        onDone()
                    }.padding(horizontal = 6.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Column(Modifier.weight(1f)) {
                        T(cityName(z), Nexi.type.body.copy(fontWeight = FontWeight(550)))
                        T(z.substringBefore('/'), Nexi.type.caption, c.textDim)
                    }
                    if (added) Icon(Icons.Check, c.accent, 18.dp)
                }
            }
        }
    }
}

// ---- Stopwatch ----

private fun precise(ms: Long): String = "%02d:%02d.%02d".format(ms / 60000, ms / 1000 % 60, ms / 10 % 100)

@Composable
private fun StopwatchTab() {
    val c = Nexi.colors
    val running = ClockEngine.swStart > 0
    val now = rememberNow(running)
    val elapsed = ClockEngine.stopwatchElapsed(now)
    Column(Modifier.fillMaxSize(), horizontalAlignment = Alignment.CenterHorizontally) {
        T(
            precise(elapsed),
            Nexi.type.display.copy(fontSize = 68.sp, lineHeight = 72.sp, fontWeight = FontWeight(540), letterSpacing = (-0.04).em).digits(),
            modifier = Modifier.padding(top = 56.dp, bottom = 28.dp),
        )
        LazyColumn(Modifier.weight(1f).fillMaxWidth(), contentPadding = PaddingValues(horizontal = 28.dp)) {
            val laps = ClockEngine.laps
            itemsIndexed(laps.toList()) { i, total ->
                val split = total - (laps.getOrNull(i + 1) ?: 0)
                Row(Modifier.fillMaxWidth().height(46.dp), verticalAlignment = Alignment.CenterVertically) {
                    T("Lap ${laps.size - i}", Nexi.type.body, c.textDim, Modifier.weight(1f))
                    T("+${precise(split)}", Nexi.type.body.digits(), c.textDim, Modifier.padding(end = 22.dp))
                    T(precise(total), Nexi.type.body.copy(fontWeight = FontWeight(600)).digits())
                }
            }
        }
        Row(Modifier.padding(bottom = 108.dp, top = 12.dp).navigationBarsPadding(), horizontalArrangement = Arrangement.spacedBy(28.dp), verticalAlignment = Alignment.CenterVertically) {
            RoundButton(if (running) Icons.Layers else Icons.Refresh, c.surfaceHigh, if (elapsed > 0) c.text else c.textFaint, 60.dp) {
                if (running) ClockEngine.lap() else ClockEngine.resetStopwatch()
            }
            RoundButton(if (running) Icons.Pause else Icons.Play, if (running) c.surfaceHigh else c.accent, if (running) c.text else c.onAccent, 84.dp) { ClockEngine.toggleStopwatch() }
            Spacer(Modifier.size(60.dp))
        }
    }
}

// ---- Timer ----

@Composable
private fun TimerTab() {
    val c = Nexi.colors
    if (!ClockEngine.timerActive) {
        var h by remember { mutableIntStateOf(0) }
        var m by remember { mutableIntStateOf(5) }
        var s by remember { mutableIntStateOf(0) }
        var preset by remember { mutableIntStateOf(0) }
        Column(Modifier.fillMaxSize(), horizontalAlignment = Alignment.CenterHorizontally) {
            Spacer(Modifier.height(24.dp))
            androidx.compose.runtime.key(preset) {
                Row(Modifier.fillMaxWidth().padding(horizontal = 20.dp), horizontalArrangement = Arrangement.Center) {
                    Wheel(100, h, { h = it }, Modifier.weight(1f), "h")
                    Wheel(60, m, { m = it }, Modifier.weight(1f), "m")
                    Wheel(60, s, { s = it }, Modifier.weight(1f), "s")
                }
            }
            Row(Modifier.padding(top = 30.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                listOf(1, 3, 10, 25).forEach { min ->
                    Box(
                        Modifier.height(44.dp).clip(CircleShape).background(c.surface).pressable(scaleTo = 0.93f) { h = 0; m = min; s = 0; preset++ }.padding(horizontal = 18.dp),
                        contentAlignment = Alignment.Center,
                    ) { T("$min min", Nexi.type.label, c.text) }
                }
            }
            Spacer(Modifier.weight(1f))
            val total = (h * 3600L + m * 60 + s) * 1000
            Box(Modifier.padding(bottom = 108.dp).navigationBarsPadding()) {
                RoundButton(Icons.Play, if (total > 0) c.accent else c.surfaceHigh, if (total > 0) c.onAccent else c.textFaint, 84.dp) { ClockEngine.startTimer(total) }
            }
        }
        return
    }
    val running = ClockEngine.timerEnd > 0
    val now = rememberNow(running)
    val left = if (running) (ClockEngine.timerEnd - now).coerceAtLeast(0) else ClockEngine.timerLeft
    val frac = (left.toFloat() / ClockEngine.timerTotal.coerceAtLeast(1)).coerceIn(0f, 1f)
    Column(Modifier.fillMaxSize(), horizontalAlignment = Alignment.CenterHorizontally) {
        Box(Modifier.padding(horizontal = 44.dp, vertical = 26.dp).fillMaxWidth().aspectRatio(1f), contentAlignment = Alignment.Center) {
            val track = c.surfaceHigh
            val accent = c.accent
            Canvas(Modifier.fillMaxSize()) {
                val w = 12.dp.toPx()
                val inset = Offset(w / 2, w / 2)
                val sz = Size(size.width - w, size.height - w)
                drawArc(track, 0f, 360f, false, inset, sz, style = Stroke(w))
                drawArc(accent, -90f, 360f * frac, false, inset, sz, style = Stroke(w, cap = StrokeCap.Round))
            }
            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                T(
                    ClockEngine.format(left),
                    Nexi.type.display.copy(fontSize = 60.sp, lineHeight = 64.sp, fontWeight = FontWeight(540), letterSpacing = (-0.04).em).digits(),
                )
                T(
                    if (running) "Ends at ${ClockEngine.format24(ClockEngine.timerEnd)}" else "Paused",
                    Nexi.type.body, c.textDim, Modifier.padding(top = 4.dp),
                )
            }
        }
        Box(
            Modifier.height(44.dp).clip(CircleShape).background(c.surface).pressable(scaleTo = 0.93f) { ClockEngine.addToTimer(60_000) }.padding(horizontal = 20.dp),
            contentAlignment = Alignment.Center,
        ) { T("+1:00", Nexi.type.label.digits(), c.text) }
        Spacer(Modifier.weight(1f))
        Row(Modifier.padding(bottom = 108.dp).navigationBarsPadding(), horizontalArrangement = Arrangement.spacedBy(28.dp), verticalAlignment = Alignment.CenterVertically) {
            RoundButton(Icons.Close, c.surfaceHigh, c.text, 60.dp) { ClockEngine.cancelTimer() }
            RoundButton(if (running) Icons.Pause else Icons.Play, if (running) c.surfaceHigh else c.accent, if (running) c.text else c.onAccent, 84.dp) { ClockEngine.toggleTimer() }
            Spacer(Modifier.size(60.dp))
        }
    }
}

// ---- Ringing ----

/** Full-screen alarm or finished-timer screen; shows over the lock screen and wakes the display. */
class RingActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setShowWhenLocked(true)
        setTurnScreenOn(true)
        window.setDecorFitsSystemWindows(false)
        setContent {
            BackHandler { }
            NexiTheme(dark = true) {
                val r = ClockEngine.ringing
                LaunchedEffect(r) { if (r == null) finish() }
                val c = Nexi.colors
                val now = rememberNow(false)
                Column(
                    Modifier.fillMaxSize().background(Color(0xFF07080B)).statusBarsPadding().navigationBarsPadding().padding(28.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    Spacer(Modifier.weight(0.6f))
                    Box(Modifier.size(92.dp).clip(CircleShape).background(c.accent.copy(alpha = 0.18f)), contentAlignment = Alignment.Center) {
                        Icon(if (r?.timer == true) Icons.Timer else Icons.Alarm, c.accent, 40.dp)
                    }
                    T(
                        ClockEngine.format24(now),
                        Nexi.type.display.copy(fontSize = 84.sp, lineHeight = 88.sp, fontWeight = FontWeight(600), letterSpacing = (-0.045).em).digits(),
                        Color.White, Modifier.padding(top = 26.dp),
                    )
                    T(r?.title.orEmpty(), Nexi.type.title, Color.White.copy(alpha = 0.8f), Modifier.padding(top = 6.dp))
                    Spacer(Modifier.weight(1f))
                    if (r?.timer == false) PillButton("Snooze 9 min", c.surfaceHigh, Color.White, Modifier.fillMaxWidth()) { ClockEngine.dismiss(snooze = true) }
                    Spacer(Modifier.height(12.dp))
                    PillButton("Dismiss", c.accent, c.onAccent, Modifier.fillMaxWidth()) { ClockEngine.dismiss() }
                    Spacer(Modifier.height(12.dp))
                }
            }
        }
    }

}

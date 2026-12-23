package com.nexiloop.nexios.lock

import android.content.Context
import android.content.Intent
import android.text.format.DateFormat
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalDensity
import com.nexiloop.nexios.ui.Arc
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.apps.calc.CalcActivity
import com.nexiloop.nexios.apps.clock.ClockActivity
import com.nexiloop.nexios.apps.notes.NotesActivity
import com.nexiloop.nexios.apps.space.SpaceActivity
import com.nexiloop.nexios.sys.Sys
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiIcon
import com.nexiloop.nexios.ui.Prefs
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import java.util.Date

/** What the user chose for the lock screen. Everything here is read live, so edits show at once. */
object LockStyle {
    val clocks = listOf("Arc", "Stacked", "Side", "Light")
    val colors = listOf(Color(0xFFFFE2D7), Color.White, Color(0xFFB8E4FF), Color(0xFFFFC2D4), Color(0xFFC9F5D3), Color(0xFF111318))
    val infos = listOf("Nothing", "Battery", "Next alarm", "Essentials")
    val notifs = listOf("Cards", "Icons only", "Hidden")

    class Shortcut(val label: String, val icon: NexiIcon?, val run: ((Context) -> Unit)?, val needsUnlock: Boolean = true)

    private fun open(cls: Class<*>): (Context) -> Unit = { it.startActivity(Intent(it, cls).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }

    val shortcuts = listOf(
        Shortcut("None", null, null),
        Shortcut("Torch", Icons.Torch, { Sys.changeTorch(!Sys.torch) }, needsUnlock = false),
        Shortcut("Camera", Icons.Camera, open(com.nexiloop.nexios.apps.camera.CameraActivity::class.java)),
        Shortcut("Clock", Icons.Timer, open(ClockActivity::class.java)),
        Shortcut("Calculator", Icons.Calculator, open(CalcActivity::class.java)),
        Shortcut("Notes", Icons.Note, open(NotesActivity::class.java)),
        Shortcut("Nexi Space", Icons.Layers, open(SpaceActivity::class.java)),
    )

    val clock get() = Prefs.int("lock_clock", 0).coerceIn(0, clocks.lastIndex)
    val color get() = Prefs.int("lock_color", 0).coerceIn(0, colors.lastIndex)
    val info get() = Prefs.int("lock_info", 3).coerceIn(0, infos.lastIndex)
    val depth get() = Prefs.int("wallpaper", 5) == 6 && clock == 0 && Prefs.bool("depth", true)
    val notif get() = Prefs.int("lock_notifs", 0).coerceIn(0, notifs.lastIndex)
    val left get() = Prefs.int("lock_left", 1).coerceIn(0, shortcuts.lastIndex)
    val right get() = Prefs.int("lock_right", 2).coerceIn(0, shortcuts.lastIndex)
}

@Composable
fun LockClock(modifier: Modifier = Modifier, preview: Boolean = false) {
    val ctx = LocalContext.current
    val now = Sys.now
    val tint = LockStyle.colors[LockStyle.color]
    val date = remember(now) { DateFormat.format("EEEE, d MMMM", now).toString() }
    val time = java.text.SimpleDateFormat(if (DateFormat.is24HourFormat(ctx)) "HH:mm" else "hh:mm", java.util.Locale.ROOT).format(Date(now))
    val config = LocalConfiguration.current
    val compact = config.screenHeightDp < 520
    val depth = LockStyle.depth && !compact && !preview && config.screenHeightDp > config.screenWidthDp * 1.75f
    val side = LockStyle.clock == 2
    Column(modifier.widthIn(max = if (preview) 360.dp else 640.dp).fillMaxWidth().padding(horizontal = if (side) 30.dp else 0.dp), horizontalAlignment = if (side) Alignment.Start else Alignment.CenterHorizontally) {
        val dateStyle = Nexi.type.headline.copy(fontWeight = FontWeight(550))
        if (!side) T(date, dateStyle, Color.White)
        BoxWithConstraints(Modifier.padding(top = 6.dp)) {
            val height = (maxWidth * .475f).coerceAtMost((config.screenHeightDp * if (preview) .20f else .265f).dp)
            val size = with(LocalDensity.current) { height.toSp() }
            val base = Nexi.type.display.copy(fontSize = size, lineHeight = size, letterSpacing = 0.em)
            when (LockStyle.clock) {
                1 -> {
                    val big = base.copy(fontSize = size * .60f, lineHeight = size * .59f, letterSpacing = (-0.055).em)
                    T(time.replace(":", "\n"), big, tint, align = androidx.compose.ui.text.style.TextAlign.Center)
                }
                2, 3 -> T(time, base.copy(fontSize = size * .61f, lineHeight = size * .72f,
                    fontWeight = FontWeight(if (side) 620 else 290), letterSpacing = (-0.046).em), tint)
                else -> T(time, base.copy(fontFamily = Arc, fontWeight = FontWeight.Normal), tint,
                    maxLines = 1)
            }
        }
        if (side) T(date, dateStyle, tint)
        if (!compact && !depth && LockStyle.info != 0) {
            Row(Modifier.padding(top = 12.dp), horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
                val glass = Modifier.height(56.dp).clip(CircleShape).background(Color(0x33140520)).border(1.dp, Color(0x55FFFFFF), CircleShape)
                if (LockStyle.info != 2) {
                    Column(glass.width(56.dp), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) {
                        Icon(if (Sys.charging) Icons.Bolt else Icons.Battery, Color.White, 15.dp)
                        T("${Sys.batteryLevel}%", Nexi.type.caption, Color.White)
                    }
                }
                val temp = com.nexiloop.nexios.apps.weather.currentTemperature(now)
                if (LockStyle.info == 3 && temp.isNotBlank()) {
                    Box(glass.width(56.dp), Alignment.Center) { T(temp, Nexi.type.body, Color.White) }
                }
                if (LockStyle.info != 1) {
                    val alarm = remember(now) { ctx.getSystemService(android.app.AlarmManager::class.java).nextAlarmClock }
                    Row(glass.padding(horizontal = 16.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        Icon(Icons.Alarm, Color.White, 22.dp)
                        Column {
                            T(alarm?.let { DateFormat.getTimeFormat(ctx).format(Date(it.triggerTime)) } ?: "No alarm", Nexi.type.body, Color.White)
                            if (alarm != null) T(DateFormat.format("EEEE", alarm.triggerTime).toString(), Nexi.type.caption, Color.White)
                        }
                    }
                }
            }
        }
    }
}

/** The two round shortcuts at the bottom corners. */
@Composable
fun LockShortcuts(modifier: Modifier = Modifier, onRun: (LockStyle.Shortcut) -> Unit) {
    Row(modifier.fillMaxWidth().padding(horizontal = 34.dp), horizontalArrangement = Arrangement.SpaceBetween) {
        listOf(LockStyle.left, LockStyle.right).forEach { i ->
            val s = LockStyle.shortcuts[i]
            if (s.icon == null) Spacer(Modifier.width(58.dp)) else {
                val lit = s.label == "Torch" && Sys.torch
                Box(
                    Modifier.size(50.dp).clip(CircleShape).background(if (lit) Color.White else Color(0x41201026)).pressable(scaleTo = 0.9f) { onRun(s) },
                    contentAlignment = Alignment.Center,
                ) { Icon(s.icon, if (lit) Color(0xFF111318) else Color.White, 24.dp) }
            }
        }
    }
}

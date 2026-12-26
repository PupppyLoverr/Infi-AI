package com.nexiloop.nexios.lock

import android.content.Context
import android.content.Intent
import android.text.format.DateFormat
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import com.nexiloop.nexios.ui.liquid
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
    val clocks = listOf("Tall", "Stacked", "Side", "Light", "Bold")
    val motions = listOf("None", "Glint", "Wiggle", "Pet Pal")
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
    val color get() = Prefs.int("lock_color", 1).coerceIn(0, colors.lastIndex)
    val info get() = Prefs.int("lock_info", 3).coerceIn(0, infos.lastIndex)
    val depthReady get() = Prefs.int("wallpaper", com.nexiloop.nexios.home.Apps.DEFAULT_WALLPAPER) == 6
    val depth get() = depthReady && Prefs.bool("depth", true)
    val motion get() = Prefs.int("lock_motion", 1).coerceIn(0, motions.lastIndex)
    /** Clock size and place, set by dragging it or with the sliders in the editor. */
    val width get() = Prefs.int("lock_width", 50) / 100f
    val height get() = Prefs.int("lock_height", 40) / 100f
    val x get() = Prefs.int("lock_x", 0)
    val y get() = Prefs.int("lock_y", 0)
    val notif get() = Prefs.int("lock_notifs", 0).coerceIn(0, notifs.lastIndex)
    val left get() = Prefs.int("lock_left", 1).coerceIn(0, shortcuts.lastIndex)
    val right get() = Prefs.int("lock_right", 2).coerceIn(0, shortcuts.lastIndex)
}

/** The date and clock, drawn at the size and place the user chose. */
@Composable
fun LockClock(modifier: Modifier = Modifier, preview: Boolean = false) {
    val ctx = LocalContext.current
    val now = Sys.now
    val date = remember(now) { DateFormat.format("EEEE, d MMMM", now).toString() }
    val time = java.text.SimpleDateFormat(if (DateFormat.is24HourFormat(ctx)) "HH:mm" else "hh:mm", java.util.Locale.ROOT).format(Date(now))
    val config = LocalConfiguration.current
    val compact = config.screenHeightDp < 520
    val style = LockStyle.clock
    val side = style == 2
    val room = config.screenWidthDp.coerceAtMost(if (compact) 360 else 560)
    val natural = room * when (style) { 0 -> .80f; 1 -> .52f; else -> .72f }
    val w = natural * (.66f + .68f * LockStyle.width)
    val limit = config.screenHeightDp * if (compact) .34f else .46f
    val h = (natural / naturalAspect(style) * (.72f + .85f * LockStyle.height)).coerceAtMost(limit)
    Column(modifier.fillMaxWidth().offset(LockStyle.x.dp, LockStyle.y.dp).padding(horizontal = if (side) 28.dp else 0.dp), horizontalAlignment = if (side) Alignment.Start else Alignment.CenterHorizontally) {
        T(date, Nexi.type.headline.copy(fontWeight = FontWeight(600)), Color.White)
        ClockFace(time, style, LockStyle.colors[LockStyle.color], com.nexiloop.nexios.ui.GlassStyle.on && Prefs.bool("lock_glass", true),
            LockStyle.depth && config.screenHeightDp > config.screenWidthDp * 1.5f, LockStyle.motion, preview, Modifier.padding(top = if (LockStyle.motion == 3) 60.dp else 12.dp).size(w.dp, h.dp))
    }
}

/** The row of small glances under the clock. */
@Composable
fun LockInfo(modifier: Modifier = Modifier) {
    if (LockStyle.info == 0) return
    val ctx = LocalContext.current
    val now = Sys.now
    Row(modifier.padding(top = 14.dp), horizontalArrangement = Arrangement.spacedBy(9.dp), verticalAlignment = Alignment.CenterVertically) {
        if (LockStyle.info != 2) {
            Column(Modifier.size(56.dp).liquid(28.dp), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) {
                Icon(if (Sys.charging) Icons.Bolt else Icons.Battery, Color.White, 16.dp)
                T("${Sys.batteryLevel}%", Nexi.type.caption, Color.White)
            }
        }
        val temp = com.nexiloop.nexios.apps.weather.currentTemperature(now)
        if (LockStyle.info == 3 && temp.isNotBlank()) {
            Column(Modifier.size(56.dp).liquid(28.dp), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) {
                Icon(Icons.Cloud, Color.White, 16.dp)
                T(temp, Nexi.type.caption, Color.White)
            }
        }
        if (LockStyle.info != 1) {
            val next = remember(now / 60_000) { com.nexiloop.nexios.home.NextUp.find(ctx, now) }
            Row(Modifier.height(56.dp).widthIn(max = 220.dp).liquid(28.dp).padding(horizontal = 16.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(9.dp)) {
                Icon(next?.icon ?: Icons.Alarm, Color.White, 21.dp)
                Column {
                    T(next?.title ?: "No alarm", Nexi.type.label, Color.White, maxLines = 1)
                    if (next != null) T(next.detail, Nexi.type.caption, Color.White.copy(alpha = .85f), maxLines = 1)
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
                    Modifier.size(54.dp).then(if (lit) Modifier.clip(CircleShape).background(Color.White) else Modifier.liquid(27.dp)).pressable(scaleTo = 0.9f) { onRun(s) },
                    contentAlignment = Alignment.Center,
                ) { Icon(s.icon, if (lit) Color(0xFF111318) else Color.White, 24.dp) }
            }
        }
    }
}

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
import com.nexiloop.nexios.sys.Hidden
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
    val clocks = listOf("Tall", "Stack", "Side", "Thin", "Round")
    val motions = listOf("None", "Glint", "Wiggle", "Pet Pal")
    val colors = listOf(Color(0xFFF3B27A), Color.White, Color(0xFFB8E4FF), Color(0xFFFFC2D4), Color(0xFFC9F5D3), Color(0xFF111318))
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

    val wall get() = Prefs.int("lock_wallpaper", com.nexiloop.nexios.home.Apps.LOCK_WALLPAPER)
    /** The version of [wall] that suits the way the screen is held. */
    @Composable
    fun shown(): Int {
        val c = LocalConfiguration.current
        return if (wall == com.nexiloop.nexios.home.Apps.LOCK_WALLPAPER && c.screenWidthDp > c.screenHeightDp) com.nexiloop.nexios.home.Apps.LOCK_WIDE else wall
    }
    /** The cut-out of whatever stands in front of the clock, or 0 when the photo has none. */
    val mask get() = when (wall) {
        com.nexiloop.nexios.home.Apps.LOCK_WALLPAPER -> com.nexiloop.nexios.R.drawable.wall_peak_mask
        com.nexiloop.nexios.home.Apps.PALS_WALLPAPER -> com.nexiloop.nexios.R.drawable.wall_pals_mask
        else -> 0
    }
    /** Text straight on the wallpaper: dark blue on the pale ones, white on the rest. */
    val ink get() = if (wall == 3 || wall == com.nexiloop.nexios.home.Apps.PALS_WALLPAPER) Color(0xFF143A5C) else Color.White
    val clock get() = Prefs.int("lock_clock", 0).coerceIn(0, clocks.lastIndex)
    val color get() = Prefs.int("lock_color", 1).coerceIn(0, colors.lastIndex)
    val info get() = Prefs.int("lock_info", 3).coerceIn(0, infos.lastIndex)
    val depthReady get() = mask != 0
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
    val date = remember(now) { DateFormat.format("EEEE d MMMM", now).toString() }
    val time = java.text.SimpleDateFormat(if (DateFormat.is24HourFormat(ctx)) "HH:mm" else "hh:mm", java.util.Locale.ROOT).format(Date(now))
    val config = LocalConfiguration.current
    val compact = config.screenHeightDp < 520
    val style = LockStyle.clock
    val side = style == 2
    val room = config.screenWidthDp.coerceAtMost(if (compact) 390 else 620)
    // Width and height at the editor's resting position, as shares of the space the clock may fill.
    val w = room * (when (style) { 0 -> .82f; 1 -> .52f; 2 -> .5f; else -> .78f } * (.7f + .6f * LockStyle.width)).coerceAtMost(.92f)
    val tall = when (style) { 0 -> .335f; 1 -> .36f; 2 -> .13f; else -> .2f } * (.6f + LockStyle.height)
    val h = config.screenHeightDp * (if (compact) .5f else tall.coerceAtMost(.46f))
    Column(modifier.fillMaxWidth().offset(LockStyle.x.dp, LockStyle.y.dp).padding(horizontal = if (side) 28.dp else 0.dp), horizontalAlignment = if (side) Alignment.Start else Alignment.CenterHorizontally) {
        T(date, Nexi.type.headline.copy(fontSize = 18.sp, fontWeight = FontWeight(600)), LockStyle.ink)
        ClockFace(time, style, LockStyle.colors[LockStyle.color], com.nexiloop.nexios.ui.GlassStyle.on && Prefs.bool("lock_glass", true),
            if (!LockStyle.depth) 0 else if (LockStyle.shown() == com.nexiloop.nexios.home.Apps.LOCK_WIDE) com.nexiloop.nexios.R.drawable.wall_peak_wide_mask else LockStyle.mask, LockStyle.motion, preview, Modifier.padding(top = if (LockStyle.motion == 3) 60.dp else if (compact) 10.dp else 24.dp).size(w.dp, h.dp))
    }
}

/** Rings under the clock: phone charge, headphones when they report it, storage used and the day so far. */
@Composable
fun LockInfo(modifier: Modifier = Modifier) {
    if (LockStyle.info == 0) return
    val ctx = LocalContext.current
    val now = Sys.now
    val next = remember(now / 60_000) { com.nexiloop.nexios.home.NextUp.find(ctx, now) }
    val temp = com.nexiloop.nexios.apps.weather.currentTemperature(now)
    val used = remember(now / 600_000) { Hidden.tryOr(0f) { com.nexiloop.nexios.apps.files.FilesEngine.storage().let { (u, t) -> u.toFloat() / t.coerceAtLeast(1) } } }
    val battery: @Composable () -> Unit = { Ring(Sys.batteryLevel / 100f, if (Sys.charging) Icons.Bolt else Icons.Device, "${Sys.batteryLevel}%") }
    val alarm: @Composable () -> Unit = {
        val ahead = next?.at?.minus(now) ?: 0L
        Ring(if (next == null) 0f else 1f - (ahead / 86_400_000f).coerceIn(0f, 1f), next?.icon ?: Icons.Alarm, next?.time ?: "None")
    }
    Row(modifier.widthIn(max = 460.dp).fillMaxWidth().padding(horizontal = 30.dp), horizontalArrangement = if (LockStyle.info == 3) Arrangement.SpaceBetween else Arrangement.Center) {
        if (LockStyle.info != 2) battery()
        if (LockStyle.info == 3) Ring(used, Icons.Storage, "${(used * 100).toInt()}%")
        if (LockStyle.info != 1) alarm()
        if (LockStyle.info == 3) {
            if (temp.isNotBlank()) Ring(((temp.filter { it.isDigit() || it == '-' }.toIntOrNull() ?: 0) / 45f), Icons.Cloud, temp)
            else Ring(java.time.LocalTime.now().toSecondOfDay() / 86_400f, Icons.Sun, "Today")
        }
    }
}

@Composable
private fun Ring(value: Float, icon: NexiIcon, label: String) {
    val ink = LockStyle.ink
    Column(horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(5.dp)) {
        Box(Modifier.size(52.dp), Alignment.Center) {
            androidx.compose.foundation.Canvas(Modifier.size(47.dp)) {
                val s = androidx.compose.ui.graphics.drawscope.Stroke(4.5.dp.toPx(), cap = androidx.compose.ui.graphics.StrokeCap.Round)
                drawCircle(Color.Black.copy(alpha = .14f))
                drawArc(ink.copy(alpha = .26f), 0f, 360f, false, style = s)
                drawArc(ink, -90f, 360f * value.coerceIn(0f, 1f), false, style = s)
            }
            Icon(icon, ink, 19.dp)
        }
        T(label, Nexi.type.caption.copy(fontSize = 12.sp, fontWeight = FontWeight(600)), ink, maxLines = 1)
    }
}

/** The two round shortcuts at the bottom corners. */
@Composable
fun LockShortcuts(modifier: Modifier = Modifier, onRun: (LockStyle.Shortcut) -> Unit) {
    Row(modifier.fillMaxWidth().padding(horizontal = 30.dp), horizontalArrangement = Arrangement.SpaceBetween) {
        listOf(LockStyle.left, LockStyle.right).forEach { i ->
            val s = LockStyle.shortcuts[i]
            if (s.icon == null) Spacer(Modifier.width(58.dp)) else {
                val lit = s.label == "Torch" && Sys.torch
                Box(
                    Modifier.size(52.dp).then(if (lit) Modifier.clip(CircleShape).background(Color.White) else Modifier.liquid(26.dp)).pressable(scaleTo = 0.9f) { onRun(s) },
                    contentAlignment = Alignment.Center,
                ) { Icon(s.icon, if (lit) Color(0xFF111318) else Color.White, 24.dp) }
            }
        }
    }
}

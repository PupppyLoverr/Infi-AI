package com.nexiloop.nexios.home

import android.content.Context
import android.content.Intent
import android.text.format.DateFormat
import android.text.format.Formatter
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.apps.files.FilesEngine
import com.nexiloop.nexios.apps.music.Music
import com.nexiloop.nexios.apps.notes.DONE
import com.nexiloop.nexios.apps.notes.Notes
import com.nexiloop.nexios.apps.notes.noteTints
import com.nexiloop.nexios.sys.Sys
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import java.util.Calendar
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

private val Surface = Color(0xE614161C)
private val Dim = Color.White.copy(alpha = 0.62f)
private val Faint = Color.White.copy(alpha = 0.34f)

private fun Context.open(cls: String) = try {
    startActivity(Intent().setClassName(this, "com.nexiloop.nexios.apps.$cls").addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
} catch (_: Exception) {
}

/** What tapping a widget opens. */
fun openWidget(ctx: Context, kind: WidgetKind) = when (kind) {
    WidgetKind.Clock -> ctx.open("clock.ClockActivity")
    WidgetKind.Calendar -> ctx.open("calendar.CalendarActivity")
    WidgetKind.Battery -> ctx.open("settings.SettingsActivity")
    WidgetKind.Music -> ctx.open("music.MusicActivity")
    WidgetKind.Notes -> ctx.open("notes.NotesActivity")
    WidgetKind.Storage -> ctx.open("files.FilesActivity")
}

/** The face of a widget, filling whatever space it is given. */
@Composable
fun WidgetFace(kind: WidgetKind, modifier: Modifier = Modifier) {
    val pale = kind == WidgetKind.Battery || kind == WidgetKind.Calendar || kind == WidgetKind.Clock
    Box(modifier.clip(Squircle(26.dp)).background(if (pale) Color(0xF4FFFFFF) else Surface)) {
        when (kind) {
            WidgetKind.Clock -> ClockFace()
            WidgetKind.Calendar -> CalendarFace()
            WidgetKind.Battery -> BatteryFace()
            WidgetKind.Music -> MusicFace()
            WidgetKind.Notes -> NotesFace()
            WidgetKind.Storage -> StorageFace()
        }
    }
}

@Composable
private fun ClockFace() {
    val now = Sys.now
    val accent = Color(0xFFFC543A)
    val cal = remember(now / 60000) { Calendar.getInstance() }
    Box(Modifier.fillMaxSize().padding(14.dp), contentAlignment = Alignment.Center) {
        Canvas(Modifier.fillMaxHeight().aspectRatio(1f)) {
            val r = size.minDimension / 2
            val c = Offset(size.width / 2, size.height / 2)
            fun at(angle: Float, len: Float) = Offset(c.x + len * sin(angle), c.y - len * cos(angle))
            for (i in 0 until 60) {
                val a = (i / 60f * 2 * PI).toFloat()
                val major = i % 5 == 0
                drawLine(
                    Color(0xFF171925).copy(alpha = if (major) 0.85f else 0.22f),
                    at(a, r * (if (major) 0.86f else 0.92f)), at(a, r * 0.98f),
                    strokeWidth = (if (major) 2.2f else 1.2f).dp.toPx(), cap = StrokeCap.Round,
                )
            }
            val m = cal.get(Calendar.MINUTE)
            val h = cal.get(Calendar.HOUR) + m / 60f
            drawLine(Color(0xFF171925), c, at((h / 12f * 2 * PI).toFloat(), r * 0.5f), strokeWidth = 5.dp.toPx(), cap = StrokeCap.Round)
            drawLine(accent, c, at((m / 60f * 2 * PI).toFloat(), r * 0.76f), strokeWidth = 3.6.dp.toPx(), cap = StrokeCap.Round)
            drawCircle(Color(0xFF171925), 4.5.dp.toPx(), c)
            drawCircle(Color(0xFF14161C), 1.8.dp.toPx(), c)
        }
    }
}

@Composable
private fun CalendarFace() {
    val now = Sys.now
    val accent = Nexi.colors.accent
    val day = now / 86_400_000 + java.util.TimeZone.getDefault().getOffset(now) / 86_400_000
    val cal = remember(day, now / 3_600_000) { Calendar.getInstance() }
    Row(Modifier.fillMaxSize().padding(horizontal = 18.dp, vertical = 14.dp), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(0.8f)) {
            T(DateFormat.format("EEEE", cal).toString().uppercase(), Nexi.type.caption.copy(fontWeight = FontWeight(700), letterSpacing = 0.08.em), accent, maxLines = 1)
            T(cal.get(Calendar.DAY_OF_MONTH).toString(), Nexi.type.display.copy(fontSize = 58.sp, lineHeight = 60.sp, fontWeight = FontWeight(600), letterSpacing = (-0.04).em), Color(0xFF171925))
            T(DateFormat.format("MMMM yyyy", cal).toString(), Nexi.type.label, Color(0xFF656974), maxLines = 1)
        }
        Column(Modifier.weight(1.2f).fillMaxHeight(), verticalArrangement = Arrangement.SpaceEvenly) {
            val first = (cal.clone() as Calendar).apply { set(Calendar.DAY_OF_MONTH, 1) }
            val lead = (first.get(Calendar.DAY_OF_WEEK) - cal.firstDayOfWeek + 7) % 7
            val days = cal.getActualMaximum(Calendar.DAY_OF_MONTH)
            val today = cal.get(Calendar.DAY_OF_MONTH)
            Row(Modifier.fillMaxWidth()) {
                repeat(7) { i ->
                    val d = (cal.firstDayOfWeek - 1 + i) % 7
                    T("SMTWTFS"[d].toString(), Nexi.type.caption.copy(fontSize = 10.sp, fontWeight = FontWeight(650)), Color(0xFF868994), Modifier.weight(1f), align = TextAlign.Center)
                }
            }
            repeat((lead + days + 6) / 7) { week ->
                Row(Modifier.fillMaxWidth()) {
                    repeat(7) { i ->
                        val n = week * 7 + i - lead + 1
                        Box(Modifier.weight(1f), contentAlignment = Alignment.Center) {
                            if (n in 1..days) {
                                Box(
                                    Modifier.size(19.dp).clip(CircleShape).background(if (n == today) accent else Color.Transparent),
                                    contentAlignment = Alignment.Center,
                                ) {
                                    T(
                                        n.toString(),
                                        Nexi.type.caption.copy(fontSize = 10.5.sp, lineHeight = 12.sp, fontWeight = FontWeight(if (n == today) 700 else 520)),
                                        if (n == today) Color.White else Color(0xFF171925).copy(alpha = 0.8f),
                                    )
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun BatteryFace() {
    val level = Sys.batteryLevel
    val c = Nexi.colors
    val tone = if (Sys.charging || level > 20) c.good else if (level > 10) c.warn else c.danger
    Column(Modifier.fillMaxSize().padding(14.dp), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) {
        Box(Modifier.weight(1f).aspectRatio(1f), contentAlignment = Alignment.Center) {
            Canvas(Modifier.fillMaxSize().padding(5.dp)) {
                val stroke = Stroke(9.dp.toPx(), cap = StrokeCap.Round)
                drawArc(Color(0xFF171925).copy(alpha = 0.12f), 0f, 360f, false, style = stroke)
                drawArc(tone, -90f, 360f * level / 100f, false, style = stroke)
            }
            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                if (Sys.charging) Icon(Icons.Bolt, tone, 15.dp)
                T("$level%", Nexi.type.headline.copy(fontSize = 21.sp, fontWeight = FontWeight(650), letterSpacing = (-0.02).em), Color(0xFF171925))
            }
        }
        T(if (Sys.charging) "Charging" else if (Sys.powerSave) "Power saving" else "On battery", Nexi.type.caption, Color(0xFF656974), Modifier.padding(top = 6.dp))
    }
}

@Composable
private fun MusicFace() {
    LaunchedEffect(Unit) { Music.start() }
    val t = Music.current
    val art = t?.let { Music.art[it.albumId] }
    LaunchedEffect(t?.albumId) { t?.let { Music.loadArt(it) } }
    Row(Modifier.fillMaxSize().padding(14.dp), verticalAlignment = Alignment.CenterVertically) {
        Box(
            Modifier.fillMaxHeight().aspectRatio(1f).clip(Squircle(22.dp))
                .background(Brush.linearGradient(listOf(Nexi.colors.accent, Color(0xFF7A5CFF)))),
            contentAlignment = Alignment.Center,
        ) {
            if (art != null) Image(remember(art) { art.asImageBitmap() }, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
            else Icon(Icons.Music, Color.White, 34.dp)
        }
        Column(Modifier.weight(1f).fillMaxHeight().padding(start = 14.dp), verticalArrangement = Arrangement.SpaceBetween) {
            Column {
                T(t?.title ?: "Nothing playing", Nexi.type.body.copy(fontWeight = FontWeight(640)), Color.White, maxLines = 1)
                T(t?.artist ?: "Open Music to pick a song", Nexi.type.label, Dim, Modifier.padding(top = 2.dp), maxLines = 1)
            }
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
                val on = t != null
                Box(Modifier.size(44.dp).pressable(enabled = on, scaleTo = 0.8f) { Music.previous() }, contentAlignment = Alignment.Center) {
                    Icon(Icons.Prev, if (on) Color.White else Faint, 22.dp)
                }
                Box(
                    Modifier.size(48.dp).clip(CircleShape).background(Color.White.copy(alpha = if (on) 1f else 0.14f))
                        .pressable(enabled = on, scaleTo = 0.85f, haptic = true) { Music.toggle() },
                    contentAlignment = Alignment.Center,
                ) { Icon(if (Music.playing) Icons.Pause else Icons.Play, if (on) Color.Black else Faint, 22.dp) }
                Box(Modifier.size(44.dp).pressable(enabled = on, scaleTo = 0.8f) { Music.next() }, contentAlignment = Alignment.Center) {
                    Icon(Icons.Next, if (on) Color.White else Faint, 22.dp)
                }
            }
        }
    }
}

@Composable
private fun NotesFace() {
    LaunchedEffect(Unit) { Notes.load() }
    val n = Notes.all.filter { it.pinned }.maxByOrNull { it.modified } ?: Notes.all.maxByOrNull { it.modified }
    val tint = n?.let { noteTints.getOrNull(it.color) }?.takeIf { it != Color.Transparent } ?: Color(0xFFF5B83D)
    Column(Modifier.fillMaxSize().background(tint.copy(alpha = 0.16f)).padding(14.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.Note, tint, 15.dp)
            Spacer(Modifier.width(6.dp))
            T(if (n?.pinned == true) "PINNED" else "NOTES", Nexi.type.caption.copy(fontSize = 10.5.sp, fontWeight = FontWeight(700), letterSpacing = 0.08.em), tint)
        }
        if (n == null) {
            T("No notes yet", Nexi.type.label, Dim, Modifier.padding(top = 8.dp))
        } else {
            if (n.title.isNotEmpty()) T(n.title, Nexi.type.body.copy(fontWeight = FontWeight(640)), Color.White, Modifier.padding(top = 7.dp), maxLines = 1)
            val body = if (n.checklist) n.body.lines().filter { it.isNotBlank() }.joinToString("\n") { if (it.startsWith(DONE)) "✓ " + it.drop(1) else "○ $it" } else n.body
            T(body, Nexi.type.label.copy(lineHeight = 17.sp), Color.White.copy(alpha = 0.78f), Modifier.padding(top = 4.dp), maxLines = if (n.title.isEmpty()) 6 else 4)
        }
    }
}

@Composable
private fun StorageFace() {
    val ctx = LocalContext.current
    val (used, total) = remember(Sys.now / 600_000) { try { FilesEngine.storage() } catch (_: Exception) { 0L to 1L } }
    val f = (used.toFloat() / total.coerceAtLeast(1)).coerceIn(0f, 1f)
    val accent = Nexi.colors.accent
    Column(Modifier.fillMaxSize().padding(14.dp), verticalArrangement = Arrangement.SpaceBetween) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.Storage, accent, 15.dp)
            Spacer(Modifier.width(6.dp))
            T("STORAGE", Nexi.type.caption.copy(fontSize = 10.5.sp, fontWeight = FontWeight(700), letterSpacing = 0.08.em), accent)
        }
        Column {
            T(Formatter.formatShortFileSize(ctx, total - used), Nexi.type.title.copy(fontSize = 26.sp, fontWeight = FontWeight(640), letterSpacing = (-0.03).em), Color.White, maxLines = 1)
            T("free of ${Formatter.formatShortFileSize(ctx, total)}", Nexi.type.caption, Dim, maxLines = 1)
        }
        Canvas(Modifier.fillMaxWidth().height(8.dp)) {
            val r = size.height / 2
            drawRoundRect(Color.White.copy(alpha = 0.12f), size = size, cornerRadius = androidx.compose.ui.geometry.CornerRadius(r))
            drawRoundRect(accent, size = Size(size.width * f.coerceAtLeast(0.03f), size.height), cornerRadius = androidx.compose.ui.geometry.CornerRadius(r))
        }
    }
}

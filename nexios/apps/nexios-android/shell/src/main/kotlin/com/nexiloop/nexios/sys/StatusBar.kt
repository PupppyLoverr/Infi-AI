package com.nexiloop.nexios.sys

import androidx.compose.ui.graphics.asAndroidBitmap
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.draw.drawBehind
import com.nexiloop.nexios.ui.liveGlass
import android.graphics.Rect
import android.text.format.DateFormat
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.animateContentSize
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateDpAsState
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.scaleIn
import androidx.compose.animation.scaleOut
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.Orientation
import androidx.compose.foundation.gestures.draggable
import androidx.compose.foundation.gestures.rememberDraggableState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.layout.boundsInWindow
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Prefs
import com.nexiloop.nexios.ui.Images
import com.nexiloop.nexios.ui.Motion
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.delay
import java.util.Date

/** Geometry and tint shared between the bar window and its Compose content. */
object BarEnv {
    var trackingState by mutableStateOf(false)
    /** True while a finger that went down on the bar is still down. */
    @Volatile var tracking = false
    var heightPx by mutableStateOf(0)
    var cutout by mutableStateOf<Rect?>(null)
    /** True when the content under the bar is light, so icons must be dark. */
    var darkIcons by mutableStateOf(false)
    /** False while an app is in immersive mode and the system bars are hidden. */
    var visible by mutableStateOf(true)
    val islandRect = Rect()
    val bubbleRect = Rect()
    var onRegionChanged: () -> Unit = {}
}

@Composable
fun BarContent() {
    val density = LocalDensity.current
    val barH = with(density) { BarEnv.heightPx.toDp() }
    Box(Modifier.fillMaxSize()) {
        val alpha by androidx.compose.animation.core.animateFloatAsState(if (BarEnv.visible) 1f else 0f, Motion.snappy(), label = "bar")
        if (alpha > 0.01f) {
            StatusStrip(barH, Modifier.fillMaxWidth().height(barH).then(Modifier.offset(y = 0.dp)), alpha)
        }
        IslandHost(barH)
    }
}

@Composable
internal fun StatusStrip(barH: Dp, modifier: Modifier, alpha: Float) {
    val fg by animateColorAsState(if (BarEnv.darkIcons && !PanelState.attached) Color(0xFF111318) else Color.White, tween(220), label = "fg")
    val ctx = LocalContext.current
    val wide = LocalConfiguration.current.screenWidthDp
    val live = Island.items.isNotEmpty()
    val crowded = live && wide < 540
    val cutout = BarEnv.cutout
    val inset = with(LocalDensity.current) {
        if (cutout != null && cutout.centerX() < wide.dp.toPx() * .28f) cutout.right.toDp() + 8.dp else 0.dp
    }
    val drag = rememberDraggableState { PanelState.dragBy(it) }
    var downX by remember { mutableStateOf(0f) }
    val widthPx = with(LocalDensity.current) { wide.dp.toPx() }
    Row(
        modifier
            .draggable(
                state = drag,
                orientation = Orientation.Vertical,
                onDragStarted = { o ->
                    downX = o.x
                    PanelState.begin(if (o.x < widthPx / 2f) PanelState.NOTIFICATIONS else PanelState.CONTROLS)
                },
                onDragStopped = { v -> PanelState.release(v) },
            )
            .padding(start = maxOf(inset, if (crowded) 14.dp else 23.dp), end = if (crowded) 14.dp else 23.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        val time = remember(Sys.now) { DateFormat.getTimeFormat(ctx).format(Date(Sys.now)).replace(Regex("\\s?[AaPp][Mm]"), "") }
        T(time, Nexi.type.label.copy(fontSize = 15.sp, fontWeight = FontWeight(650)), fg.copy(alpha = alpha))
        if (!crowded && NotifStore.items.isNotEmpty()) {
            Spacer(Modifier.width(8.dp))
            NotifDots(fg.copy(alpha = alpha * 0.9f))
        }
        Spacer(Modifier.weight(1f))
        Row(horizontalArrangement = Arrangement.spacedBy(if (crowded) 4.dp else 6.dp), verticalAlignment = Alignment.CenterVertically) {
            val tint = fg.copy(alpha = alpha)
            if (!crowded) {
            if (Sys.dnd) Icon(Icons.Moon, tint, 14.dp)
            if (Sys.ringer == android.media.AudioManager.RINGER_MODE_VIBRATE) Icon(Icons.Vibrate, tint, 14.dp)
            if (Sys.ringer == android.media.AudioManager.RINGER_MODE_SILENT) Icon(Icons.Mute, tint, 14.dp)
            if (Sys.btEnabled && Sys.btDevice.isNotEmpty()) Icon(Icons.Bluetooth, tint, 14.dp)
            }
            // Privacy indicators: something is using the camera, microphone or location right now.
            listOf(Privacy.Sensor.Camera to Color(0xFF34D17A), Privacy.Sensor.Mic to Color(0xFFFF9F2E), Privacy.Sensor.Location to Color(0xFF4C8DFF)).forEach { (s, col) ->
                if (Privacy.inUse(s)) Box(Modifier.size(8.dp).clip(CircleShape).background(col.copy(alpha = alpha)))
            }
            if (Sys.airplane) {
                Icon(Icons.Airplane, tint, 15.dp)
            } else {
                if (Sys.simReady && !(crowded && wide < 380 && Sys.wifiConnected)) {
                    CellBars(Sys.cellLevel, tint)
                    if (!crowded && Sys.cellType.isNotEmpty() && !Sys.wifiConnected) {
                        T(Sys.cellType, Nexi.type.caption.copy(fontSize = 11.sp, fontWeight = FontWeight(700)), tint)
                    }
                }
                if (Sys.wifiConnected) WifiArcs(Sys.wifiLevel, tint)
            }
            BatteryPill(Sys.batteryLevel, Sys.charging, Sys.powerSave, fg, alpha)
        }
    }
}

@Composable
private fun NotifDots(tint: Color) {
    // One small app glyph per distinct app, at most three, as in the stock bar but quieter.
    val pkgs = NotifStore.items.filter { it.isClearable }.map { it.packageName to it.notification.smallIcon }.distinctBy { it.first }.take(3)
    Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
        pkgs.forEach { (pkg, icon) ->
            val bmp = remember(pkg) { Images.small(icon, pkg) }
            if (bmp != null) {
                Image(bmp, null, Modifier.size(13.dp), colorFilter = androidx.compose.ui.graphics.ColorFilter.tint(tint))
            }
        }
    }
}

@Composable
private fun CellBars(level: Int, tint: Color) {
    Canvas(Modifier.size(16.dp, 12.dp)) {
        val w = size.width / 4f
        for (i in 0 until 4) {
            val h = size.height * (0.4f + 0.2f * i)
            drawRoundRect(
                color = if (i < level.coerceIn(0, 4)) tint else tint.copy(alpha = tint.alpha * 0.3f),
                topLeft = Offset(i * w + w * 0.14f, size.height - h),
                size = Size(w * 0.72f, h),
                cornerRadius = CornerRadius(w * 0.3f),
            )
        }
    }
}

@Composable
private fun WifiArcs(level: Int, tint: Color) {
    Canvas(Modifier.size(16.dp, 12.dp)) {
        val cx = size.width / 2f
        val cy = size.height * 0.96f
        val stroke = size.height * 0.17f
        for (i in 0 until 3) {
            val r = size.height * (0.36f + 0.29f * i)
            drawArc(
                color = if (level > i) tint else tint.copy(alpha = tint.alpha * 0.3f),
                startAngle = 225f, sweepAngle = 90f, useCenter = false,
                topLeft = Offset(cx - r, cy - r), size = Size(r * 2, r * 2),
                style = Stroke(stroke, cap = StrokeCap.Round),
            )
        }
        drawCircle(tint, stroke * 0.62f, Offset(cx, cy - stroke * 0.5f))
    }
}

@Composable
private fun BatteryPill(level: Int, charging: Boolean, saver: Boolean, fg: Color, alpha: Float) {
    val fill = when {
        charging -> Color(0xFF34D17A)
        saver -> Color(0xFFF4B942)
        level <= 15 -> Color(0xFFFF5449)
        else -> fg
    }
    val textColor = if (fill == fg) (if (BarEnv.darkIcons) Color.White else Color(0xFF111318)) else Color.White
    Box(
        Modifier
            .size(27.dp, 14.dp)
            .clip(RoundedCornerShape(5.dp))
            .background(fg.copy(alpha = 0.32f * alpha)),
        contentAlignment = Alignment.Center,
    ) {
        Box(
            Modifier
                .align(Alignment.CenterStart)
                .width(27.dp * (level.coerceIn(6, 100) / 100f))
                .height(14.dp)
                .background(fill.copy(alpha = alpha)),
        )
        T(level.toString(), Nexi.type.caption.copy(fontSize = 10.sp, fontWeight = FontWeight(750)), textColor.copy(alpha = alpha))
    }
}

// ---------------------------------------------------------------------------------------------
// Nexi Dynamic

private val IslandBlack = Color(0xFF060609)

/** The album's own colours, brightened, for the glow under the open island and its level bars. */
@Composable
private fun glow(art: androidx.compose.ui.graphics.ImageBitmap?): Pair<Color, Color>? = remember(art) {
    art ?: return@remember null
    Hidden.tryOr(null) {
        val bmp = art.asAndroidBitmap().let { if (it.config == android.graphics.Bitmap.Config.HARDWARE) it.copy(android.graphics.Bitmap.Config.ARGB_8888, false) else it }
        val small = android.graphics.Bitmap.createScaledBitmap(bmp, 8, 8, true)
        // Of 64 samples, the two most colourful ones that sit in different halves of the cover.
        fun pick(xs: IntRange): Color {
            val hsv = FloatArray(3)
            val best = xs.flatMap { x -> (0..7).map { small.getPixel(x, it) } }.maxByOrNull { android.graphics.Color.colorToHSV(it, hsv); hsv[1] * (.3f + hsv[2]) } ?: 0
            android.graphics.Color.colorToHSV(best, hsv)
            hsv[2] = hsv[2].coerceAtLeast(.85f)
            return Color(android.graphics.Color.HSVToColor(hsv))
        }
        pick(0..3) to pick(4..7)
    }
}

@Composable
private fun IslandHost(barH: Dp) {
    val items = Island.items
    val density = LocalDensity.current
    val screenW = LocalConfiguration.current.screenWidthDp.dp
    val cut = BarEnv.cutout
    val top = ((barH - 34.dp) / 2).coerceAtLeast(4.dp)
    val first = items.firstOrNull()
    val second = items.getOrNull(1)?.takeIf { screenW >= 365.dp }
    val expandedW = (screenW - 28.dp).coerceAtMost(478.dp)
    val safeWidth = (screenW - 198.dp).coerceIn(94.dp, 218.dp)
    val avoid = cut != null && with(density) { kotlin.math.abs(cut.centerX() - screenW.toPx() / 2) < (safeWidth.toPx() + cut.width()) / 2 }
    val lens = with(density) { cut?.let { maxOf(it.width(), it.height()).toDp() } ?: 17.dp }
    val centered = cut != null && with(density) { kotlin.math.abs(cut.centerX() - screenW.toPx() / 2) < 4.dp.toPx() }
    val wrapLens = centered && lens <= 32.dp && safeWidth >= 142.dp
    val y = when {
        Island.expanded && cut != null -> with(density) { cut.centerY().toDp() - 20.dp }.coerceAtLeast(6.dp)
        wrapLens -> with(density) { cut!!.centerY().toDp() - 17.dp }.coerceAtLeast(0.dp)
        avoid -> barH + 3.dp
        else -> top
    }
    val idle = first == null && BarEnv.visible && !PanelState.attached && Prefs.bool("lens", true) &&
        LocalConfiguration.current.smallestScreenWidthDp < 600 && LocalConfiguration.current.orientation == android.content.res.Configuration.ORIENTATION_PORTRAIT
    if (idle && (cut == null || wrapLens)) {
        Box(Modifier.fillMaxWidth().height(barH), Alignment.Center) {
            Canvas(Modifier.size(if (cut == null) lens else lens + 2.dp)) {
                drawCircle(Color.Black)
                drawCircle(Color(0xFF272834), size.width * .32f)
                drawCircle(Color(0xFF090912), size.width * .25f)
                drawCircle(Color(0xFFA5BCF3), size.width * .057f, center - Offset(1.5.dp.toPx(), 1.5.dp.toPx()))
            }
        }
    }

    LaunchedEffect(first?.id) { if (first == null) Island.expanded = false }
    LaunchedEffect(Island.expanded, first?.id, first?.ringing) {
        if (Island.expanded && first?.ringing != true) {
            delay(7000)
            Island.expanded = false
        }
    }

    Box(Modifier.fillMaxWidth().offset(y = y), contentAlignment = Alignment.TopCenter) {
        Row(verticalAlignment = Alignment.Top, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            val balance = wrapLens && second != null && !Island.expanded
            if (balance) Spacer(Modifier.width(34.dp))
            if (first != null) {
                val under = glow(first.art)
                val corner by animateDpAsState(if (Island.expanded) 44.dp else 17.dp, Motion.bouncy(), label = "corner")
                Box(
                    Modifier
                        .onGloballyPositioned { c ->
                            val b = c.boundsInWindow()
                            BarEnv.islandRect.set(b.left.toInt(), b.top.toInt(), b.right.toInt(), b.bottom.toInt())
                            BarEnv.onRegionChanged()
                        }
                        .then(if (Island.expanded) Modifier.liveGlass(corner) else Modifier.clip(RoundedCornerShape(corner)).background(IslandBlack))
                        .drawBehind {
                            if (Island.expanded && under != null) {
                                drawRect(Brush.radialGradient(listOf(under.first.copy(alpha = .42f), Color.Transparent), Offset(size.width * .28f, size.height * 1.12f), size.width * .5f))
                                drawRect(Brush.radialGradient(listOf(under.second.copy(alpha = .34f), Color.Transparent), Offset(size.width * .8f, size.height * 1.14f), size.width * .46f))
                            }
                        }
                        .border(if (Shelf.hover) 2.dp else 0.7.dp, if (Shelf.hover) Nexi.colors.accent else if (Island.expanded) Color.Transparent else Color.White.copy(alpha = .13f), RoundedCornerShape(corner))
                        .animateContentSize(Motion.bouncy())
                        .pressable(
                            scaleTo = 0.97f,
                            onLongClick = { Island.expanded = !Island.expanded },
                        ) {
                            if (Island.expanded) { if (first.kind == IslandKind.Call) openIsland(first); Island.expanded = false } else openIsland(first)
                        },
                ) {
                    AnimatedContent(
                        targetState = first to Island.expanded,
                        transitionSpec = {
                            (fadeIn(tween(160, 60)) + scaleIn(Motion.smooth(), 0.92f)) togetherWith
                                (fadeOut(tween(90)) + scaleOut(Motion.smooth(), 0.96f))
                        },
                        contentKey = { it.first.id + it.second },
                        label = "island",
                    ) { (item, expanded) ->
                        if (expanded && item.kind == IslandKind.Shelf) ShelfExpanded(expandedW)
                        else if (expanded) IslandExpanded(item, expandedW)
                        else IslandCompact(item, safeWidth - when {
                            balance -> 80.dp
                            second != null -> 40.dp
                            else -> 0.dp
                        }, wrapLens)
                    }
                }
            } else {
                LaunchedEffect(Unit) { BarEnv.islandRect.setEmpty(); BarEnv.onRegionChanged() }
            }
            if (second != null && !Island.expanded) {
                Box(
                    Modifier
                        .size(34.dp)
                        .onGloballyPositioned { c ->
                            val b = c.boundsInWindow()
                            BarEnv.bubbleRect.set(b.left.toInt(), b.top.toInt(), b.right.toInt(), b.bottom.toInt())
                            BarEnv.onRegionChanged()
                        }
                        .clip(CircleShape)
                        .background(IslandBlack)
                        .border(0.6.dp, Color.White.copy(alpha = 0.1f), CircleShape)
                        .pressable { Island.focusId = second.id },
                    contentAlignment = Alignment.Center,
                ) { IslandGlyph(second, 18.dp) }
            } else {
                LaunchedEffect(Unit) { BarEnv.bubbleRect.setEmpty(); BarEnv.onRegionChanged() }
            }
        }
    }
}

private fun openIsland(item: IslandItem) {
    when {
        item.kind == IslandKind.Media -> Media.open()
        item.open != null -> Hidden.tryOr(Unit) { item.open.send() }
        else -> Island.expanded = true
    }
}

private fun kindColor(kind: IslandKind): Color = when (kind) {
    IslandKind.Call -> Color(0xFF34D17A)
    IslandKind.Timer -> Color(0xFFFF9F2E)
    IslandKind.Navigation -> Color(0xFF4C8DFF)
    IslandKind.Transfer -> Color(0xFF4C8DFF)
    IslandKind.Desktop -> Color(0xFFB48CFF)
    IslandKind.Recording -> Color(0xFFFF555E)
    IslandKind.Hotspot -> Color(0xFF34D17A)
    else -> Color.White
}

@Composable
private fun IslandGlyph(item: IslandItem, size: Dp) {
    val art = item.art
    if (art != null) {
        Image(art, null, Modifier.size(size + 4.dp).clip(RoundedCornerShape(7.dp)), contentScale = ContentScale.Crop)
        return
    }
    val small = remember(item.id, item.smallIcon) { Images.small(item.smallIcon, item.pkg) }
    if (small != null && item.kind == IslandKind.Live) {
        Image(small, null, Modifier.size(size), colorFilter = androidx.compose.ui.graphics.ColorFilter.tint(Color.White))
    } else {
        Icon(item.glyph, kindColor(item.kind), size)
    }
}

@Composable
private fun chronoText(item: IslandItem): String {
    val base = item.chronoBase ?: return item.short
    var now by remember { mutableLongStateOf(System.currentTimeMillis()) }
    LaunchedEffect(base) {
        while (true) {
            now = System.currentTimeMillis()
            delay(1000 - now % 1000)
        }
    }
    val s = (if (item.countDown) base - now else now - base).coerceAtLeast(0) / 1000
    return if (s >= 3600) "%d:%02d:%02d".format(s / 3600, s % 3600 / 60, s % 60) else "%d:%02d".format(s / 60, s % 60)
}

@Composable
private fun IslandCompact(item: IslandItem, width: Dp, camera: Boolean) {
    Row(
        Modifier.width(width.coerceAtMost(166.dp)).height(34.dp).padding(horizontal = 11.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        IslandGlyph(item, 18.dp)
        if (camera) {
            Spacer(Modifier.weight(1f))
            if (item.kind == IslandKind.Media) Equalizer(Media.playing)
            else if (item.progress != null && width < 134.dp) Ring(item.progress, kindColor(item.kind))
            else {
                val value = chronoText(item)
                T(value.ifEmpty { item.title }, Nexi.type.label.copy(fontSize = if (width < 138.dp || value.length > 5) 11.sp else 13.sp,
                    fontFeatureSettings = "'tnum'"), kindColor(item.kind),
                    Modifier.widthIn(max = width.coerceAtMost(166.dp) / 2 - 26.dp), maxLines = 1)
            }
            return@Row
        }
        when (item.kind) {
            IslandKind.Media -> {
                T(item.title, Nexi.type.label.copy(fontSize = 12.5.sp), Color.White.copy(alpha = 0.92f), Modifier.weight(1f), maxLines = 1)
                Equalizer(Media.playing)
            }
            IslandKind.Event, IslandKind.Hotspot, IslandKind.Desktop, IslandKind.Shelf -> {
                T(item.title, Nexi.type.label.copy(fontSize = 12.5.sp), Color.White, Modifier.weight(1f), maxLines = 1)
                if (item.short.isNotEmpty()) T(item.short, Nexi.type.label.copy(fontSize = 12.5.sp), kindColor(item.kind))
                item.progress?.let { Ring(it, kindColor(item.kind)) }
            }
            else -> {
                val trailing = chronoText(item)
                if (trailing.isEmpty()) {
                    T(item.title, Nexi.type.label, Color.White, Modifier.weight(1f), maxLines = 1)
                } else Spacer(Modifier.weight(1f))
                if (trailing.isNotEmpty()) {
                    T(trailing, Nexi.type.label.copy(fontSize = 13.sp, fontWeight = FontWeight(650), fontFeatureSettings = "tnum"), kindColor(item.kind))
                } else item.progress?.let { Ring(it, kindColor(item.kind)) }
            }
        }
    }
}

@Composable
private fun Ring(progress: Float, color: Color) {
    Canvas(Modifier.size(18.dp)) {
        val s = Stroke(size.minDimension * 0.16f, cap = StrokeCap.Round)
        drawArc(color.copy(alpha = 0.25f), 0f, 360f, false, style = s)
        drawArc(color, -90f, 360f * progress.coerceIn(0f, 1f), false, style = s)
    }
}

@Composable
private fun Equalizer(playing: Boolean) {
    val tints = glow(Media.art) ?: (Color(0xFFFF8A5C) to Color(0xFFFFB347))
    val t = rememberInfiniteTransition(label = "eq")
    Row(Modifier.height(16.dp), horizontalArrangement = Arrangement.spacedBy(2.dp), verticalAlignment = Alignment.CenterVertically) {
        for (i in 0 until 6) {
            val h by if (playing) {
                t.animateFloat(0.25f, 1f, infiniteRepeatable(tween(340 + i * 137 % 420), RepeatMode.Reverse), label = "bar$i")
            } else remember { mutableStateOf(0.3f) }
            Box(Modifier.width(2.5.dp).height(16.dp * h).clip(CircleShape).background(if (i % 2 == 0) tints.first else tints.second))
        }
    }
}

@Composable
internal fun IslandExpanded(item: IslandItem, width: Dp) {
    if (item.kind in listOf(IslandKind.Timer, IslandKind.Recording, IslandKind.Call) && item.actions.isNotEmpty() && item.actions.size <= 2) {
        Row(Modifier.width(width).padding(start = 16.dp, end = 16.dp, top = if (width < 380.dp || BarEnv.cutout == null) 20.dp else 24.dp, bottom = 18.dp), horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.size(50.dp).clip(CircleShape).background(kindColor(item.kind).copy(alpha = .18f)), Alignment.Center) {
                IslandGlyph(item, 22.dp)
            }
            Column(Modifier.weight(1f)) {
                val time = chronoText(item)
                T(time.ifBlank { item.title }, Nexi.type.title.copy(fontFeatureSettings = "'tnum'"), Color.White, maxLines = 1)
                T(if (time.isEmpty()) item.text else item.title, Nexi.type.caption, Color.LightGray, maxLines = 1)
            }
            item.actions.forEach { a ->
                val title = a.title.toString()
                val low = title.lowercase()
                val end = low in listOf("decline", "hang up", "end call", "reject")
                val icon = when (low) {
                    "answer", "decline", "hang up", "end call", "reject" -> Icons.Phone
                    "turn speaker on", "turn speaker off", "speaker" -> Icons.Volume
                    "pause" -> Icons.Pause
                    "resume", "start" -> Icons.Play
                    "stop", "cancel", "dismiss" -> Icons.Close
                    else -> null
                }
                val primary = icon == Icons.Pause || icon == Icons.Play || item.kind == IslandKind.Recording
                Box(Modifier.clip(CircleShape).background(when {
                    end -> Color(0xFFFF453A)
                    low == "answer" -> Color(0xFF30C85A)
                    primary -> kindColor(item.kind)
                    icon == Icons.Volume && low != "turn speaker off" -> Color.White.copy(alpha = .22f)
                    else -> Color.White
                })
                    .pressable(haptic = true) { Hidden.tryOr(Unit) { a.actionIntent?.send() }; Island.expanded = false }
                    .height(50.dp).widthIn(min = 50.dp, max = 90.dp), Alignment.Center) {
                    if (icon == null) T(title, Nexi.type.label, IslandBlack, Modifier.padding(horizontal = 8.dp), maxLines = 1)
                    else Icon(icon, if (primary || icon == Icons.Phone || icon == Icons.Volume && low != "turn speaker off") Color.White else IslandBlack, 20.dp,
                        Modifier.graphicsLayer { rotationZ = if (end) 135f else 0f }.semantics { contentDescription = title })
                }
            }
        }
        return
    }
    Column(Modifier.width(width).padding(start = 20.dp, end = 20.dp, top = 28.dp, bottom = 18.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(14.dp)) {
            val art = item.art
            if (art != null) {
                Image(art, null, Modifier.size(66.dp).clip(RoundedCornerShape(17.dp)), contentScale = ContentScale.Crop)
            } else {
                Box(Modifier.size(52.dp).clip(CircleShape).background(kindColor(item.kind).copy(alpha = 0.18f)), contentAlignment = Alignment.Center) {
                    IslandGlyph(item, 26.dp)
                }
            }
            Column(Modifier.weight(1f)) {
                T(item.title, Nexi.type.headline.copy(fontSize = 17.sp), Color.White, maxLines = 1)
                if (item.text.isNotEmpty()) T(item.text, Nexi.type.body.copy(fontSize = 14.sp), Color.White.copy(alpha = 0.62f), maxLines = 2)
            }
            val trailing = chronoText(item)
            if (item.kind == IslandKind.Media) Equalizer(Media.playing)
            if (trailing.isNotEmpty()) {
                T(trailing, Nexi.type.title.copy(fontFeatureSettings = "tnum"), kindColor(item.kind))
            }
        }
        if (item.kind == IslandKind.Media) {
            MediaProgress()
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceEvenly, verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.size(44.dp).pressable { Media.previous() }, contentAlignment = Alignment.Center) { Icon(Icons.Prev, Color.White, 26.dp) }
                Box(Modifier.size(52.dp).pressable(haptic = true) { Media.toggle() }, contentAlignment = Alignment.Center) {
                    Icon(if (Media.playing) Icons.Pause else Icons.Play, Color.White, 34.dp)
                }
                Box(Modifier.size(44.dp).pressable { Media.next() }, contentAlignment = Alignment.Center) { Icon(Icons.Next, Color.White, 26.dp) }
            }
        } else {
            item.progress?.let { p ->
                Box(Modifier.fillMaxWidth().height(5.dp).clip(CircleShape).background(Color.White.copy(alpha = 0.16f))) {
                    Box(Modifier.fillMaxWidth(p.coerceIn(0f, 1f)).height(5.dp).clip(CircleShape).background(kindColor(item.kind)))
                }
            }
            if (item.actions.isNotEmpty()) {
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    item.actions.forEach { a ->
                        Box(
                            Modifier
                                .weight(1f)
                                .height(40.dp)
                                .clip(CircleShape)
                                .background(if (a.extras.getBoolean("nexi.primary")) Nexi.colors.accent else Color.White.copy(alpha = 0.14f))
                                .pressable(haptic = true) {
                                    Hidden.tryOr(Unit) { a.actionIntent?.send() }
                                    Island.expanded = false
                                },
                            contentAlignment = Alignment.Center,
                        ) { T(a.title?.toString().orEmpty(), Nexi.type.label.copy(fontWeight = androidx.compose.ui.text.font.FontWeight(600)), if (a.extras.getBoolean("nexi.primary")) Nexi.colors.onAccent else Color.White, maxLines = 1) }
                    }
                }
            }
        }
    }
}

@Composable
private fun ShelfExpanded(width: Dp) {
    Column(Modifier.width(width).padding(start = 18.dp, end = 18.dp, top = 28.dp, bottom = 18.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                T("Copy & Go", Nexi.type.headline, Color.White)
                T("Tap to paste next. Hold, then drag into an app.", Nexi.type.body.copy(fontSize = 13.sp), Color.White.copy(alpha = 0.6f), maxLines = 1)
            }
            Box(
                Modifier.height(32.dp).clip(CircleShape).background(Color.White.copy(alpha = 0.14f)).pressable { Shelf.clear(); Island.expanded = false }.padding(horizontal = 14.dp),
                contentAlignment = Alignment.Center,
            ) { T("Clear", Nexi.type.label, Color.White) }
        }
        Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Shelf.items.forEach { h ->
                Box(
                    Modifier
                        .size(width = if (h.isImage) 84.dp else 132.dp, height = 84.dp)
                        .clip(RoundedCornerShape(16.dp))
                        .background(Color.White.copy(alpha = 0.1f))
                        .pressable(scaleTo = 0.96f, haptic = true, onLongClick = { Shelf.drag(h) }) { Shelf.paste(h) },
                ) {
                    val th = h.thumb
                    if (th != null) Image(th, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
                    else T(h.label, Nexi.type.body.copy(fontSize = 13.sp, lineHeight = 17.sp), Color.White.copy(alpha = 0.9f), Modifier.padding(10.dp), maxLines = 3)
                    Box(
                        Modifier.align(Alignment.TopEnd).padding(4.dp).size(22.dp).clip(CircleShape).background(Color.Black.copy(alpha = 0.55f)).pressable { Shelf.drop(h) },
                        contentAlignment = Alignment.Center,
                    ) { Icon(Icons.Close, Color.White, 12.dp) }
                }
            }
        }
    }
}

@Composable
private fun MediaProgress() {
    var pos by remember { mutableLongStateOf(Media.position()) }
    LaunchedEffect(Unit) {
        while (true) {
            pos = Media.position()
            delay(500)
        }
    }
    val dur = Media.duration
    val tint = glow(Media.art)?.first ?: Color.White
    Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Box(Modifier.fillMaxWidth().height(5.dp).clip(CircleShape).background(Color.White.copy(alpha = 0.16f))) {
            val f = if (dur > 0) (pos / dur.toFloat()).coerceIn(0f, 1f) else 0f
            Box(Modifier.fillMaxWidth(f).height(5.dp).clip(CircleShape).background(Brush.horizontalGradient(listOf(tint.copy(alpha = .7f), Color.White))))
        }
        if (dur > 0) {
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                T(clock(pos), Nexi.type.caption.copy(fontFeatureSettings = "tnum"), Color.White.copy(alpha = 0.5f))
                T(clock(dur), Nexi.type.caption.copy(fontFeatureSettings = "tnum"), Color.White.copy(alpha = 0.5f))
            }
        }
    }
}

private fun clock(ms: Long): String {
    val s = ms / 1000
    return "%d:%02d".format(s / 60, s % 60)
}

package com.nexiloop.nexios.sys

import androidx.compose.foundation.layout.widthIn
import androidx.compose.ui.unit.em
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import com.nexiloop.nexios.ui.liquid
import android.app.Notification
import android.content.Intent
import android.provider.Settings
import android.service.notification.StatusBarNotification
import android.text.format.DateFormat
import android.text.format.DateUtils
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.Animatable
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.Orientation
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.drag
import androidx.compose.foundation.gestures.draggable
import androidx.compose.foundation.gestures.rememberDraggableState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.pager.HorizontalPager
import androidx.compose.foundation.pager.rememberPagerState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.nestedscroll.NestedScrollConnection
import androidx.compose.ui.input.nestedscroll.NestedScrollSource
import androidx.compose.ui.input.nestedscroll.nestedScroll
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.Velocity
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Images
import com.nexiloop.nexios.ui.Motion
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiIcon
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.apps.settings.SettingsActivity
import com.nexiloop.nexios.apps.settings.LinkActivity
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.launch
import java.util.Date


@Composable
fun PanelContent() {
    val c = Nexi.colors
    val p = PanelState.progress.value
    val density = LocalDensity.current
    val barH = with(density) { BarEnv.heightPx.toDp() }
    val drag = rememberDraggableState { PanelState.dragBy(it) }
    val pager = rememberPagerState(initialPage = PanelState.page) { 2 }
    LaunchedEffect(PanelState.attached) { if (PanelState.attached) pager.scrollToPage(PanelState.page) }
    LaunchedEffect(pager) { snapshotFlow { pager.currentPage }.collect { PanelState.page = it } }

    // Scrolling past the top or bottom of a page drags the whole panel, so one gesture closes it.
    val nested = remember {
        object : NestedScrollConnection {
            override fun onPreScroll(available: Offset, source: NestedScrollSource): Offset {
                if (PanelState.progress.value < 1f && source == NestedScrollSource.UserInput) {
                    PanelState.dragBy(available.y)
                    return Offset(0f, available.y)
                }
                return Offset.Zero
            }

            override fun onPostScroll(consumed: Offset, available: Offset, source: NestedScrollSource): Offset {
                if (available.y < 0 && source == NestedScrollSource.UserInput) {
                    PanelState.dragBy(available.y)
                    return Offset(0f, available.y)
                }
                return Offset.Zero
            }

            override suspend fun onPreFling(available: Velocity): Velocity {
                if (PanelState.progress.value < 1f) {
                    PanelState.release(available.y)
                    return available
                }
                return Velocity.Zero
            }
        }
    }

    Box(
        Modifier
            .fillMaxSize()
            .onSizeChanged { PanelState.travelPx = it.height * 0.55f }
            .draggable(drag, Orientation.Vertical, onDragStopped = { v -> PanelState.release(v) })
            .pointerInput(Unit) { detectTapGestures { PanelState.close() } },
    ) {
        val ctx = LocalContext.current
        val locked = remember(PanelState.attached) { ctx.getSystemService(android.app.KeyguardManager::class.java).isKeyguardLocked }
        androidx.compose.runtime.CompositionLocalProvider(com.nexiloop.nexios.ui.LocalWall provides if (locked) com.nexiloop.nexios.lock.LockStyle.wall else null) {
        com.nexiloop.nexios.ui.Frost(p)
        Box(Modifier.fillMaxSize().background(Color(0xFF08090C).copy(alpha = .46f * p)))
        if (p > .8f) StatusStrip(barH, Modifier.fillMaxWidth().height(barH), (p - .8f) * 5f)
        // On tablets and in landscape the panel is a column at the side it was pulled from, not a full-width sheet.
        val width = androidx.compose.ui.platform.LocalConfiguration.current.screenWidthDp
        val both = width >= 800
        val wide = width >= 600 && !both
        Column(
            (if (wide) Modifier.align(if (PanelState.page == PanelState.NOTIFICATIONS) Alignment.TopStart else Alignment.TopEnd).width(440.dp).fillMaxHeight() else Modifier.fillMaxSize())
                .graphicsLayer {
                    alpha = (p * 1.25f).coerceIn(0f, 1f)
                    translationY = -(1f - p) * 56.dp.toPx()
                    val s = 0.94f + 0.06f * p
                    scaleX = s; scaleY = s
                }
                .padding(top = barH + 6.dp)
                .nestedScroll(nested),
        ) {
            if (both) Row(Modifier.fillMaxSize().padding(horizontal = 24.dp), horizontalArrangement = Arrangement.spacedBy(24.dp)) {
                Column(Modifier.weight(1f).widthIn(max = 720.dp)) { PanelHeader(false, bare = true); NotificationsPage() }
                Column(Modifier.width(392.dp)) { PanelHeader(true); ControlsPage() }
            } else {
            PanelHeader(PanelState.page == PanelState.CONTROLS)
            HorizontalPager(pager, Modifier.fillMaxSize(), beyondViewportPageCount = 1) { page ->
                if (page == PanelState.NOTIFICATIONS) NotificationsPage() else ControlsPage()
            }
            }
        }
        }
    }
}

/** Set while the round controls are being chosen. */
private var editing by mutableStateOf(false)

@Composable
private fun PanelHeader(controls: Boolean, bare: Boolean = false) {
    val ctx = LocalContext.current
    val now = Sys.now
    LaunchedEffect(PanelState.attached) { if (!PanelState.attached) editing = false }
    if (controls) Row(Modifier.fillMaxWidth().padding(horizontal = 22.dp, vertical = 10.dp), verticalAlignment = Alignment.CenterVertically) {
        RoundAction(if (editing) Icons.Check else Icons.Plus, if (editing) "Finish editing" else "Choose controls") { editing = !editing }
        T(if (editing) "Tap to add or remove" else DateFormat.format("EEE d MMM", now).toString(), Nexi.type.headline.copy(fontSize = 15.5.sp, fontWeight = FontWeight(620)), Color.White, Modifier.weight(1f), align = androidx.compose.ui.text.style.TextAlign.Center)
        RoundAction(Icons.Power, "Lock and sleep") {
            PanelState.close()
            Sys.injectKey(android.view.KeyEvent.KEYCODE_SLEEP)
        }
    } else Row(Modifier.fillMaxWidth().padding(start = 24.dp, end = 18.dp, top = 12.dp, bottom = 14.dp), verticalAlignment = Alignment.Bottom) {
        Column(Modifier.weight(1f)) {
            T(DateFormat.format(if (DateFormat.is24HourFormat(ctx)) "HH:mm" else "h:mm", now).toString(),
                Nexi.type.display.copy(fontSize = 56.sp, lineHeight = 58.sp, fontWeight = FontWeight(640), letterSpacing = (-0.045).em), Color.White)
            T(DateFormat.format("EEEE d MMMM", now).toString(), Nexi.type.body.copy(fontSize = 16.5.sp, fontWeight = FontWeight(540)), Color.White.copy(alpha = .85f))
        }
        val hidden = ctx.getSystemService(android.app.KeyguardManager::class.java).isDeviceLocked
        if (!hidden && visible(NotifStore.items).any { it.isClearable }) Box(Modifier.height(36.dp).liquid(18.dp).pressable(haptic = true) { NotifService.instance?.cancelAllNotifications() }.padding(horizontal = 18.dp), Alignment.Center) {
            T("Clear all", Nexi.type.label.copy(fontSize = 14.sp, fontWeight = FontWeight(620)), Color.White)
        }
    }
}

private fun launch(ctx: android.content.Context, intent: Intent) {
    Hidden.tryOr(Unit) { ctx.startActivity(intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }
}

@Composable
private fun RoundAction(icon: NexiIcon, label: String, onClick: () -> Unit) {
    Box(Modifier.size(40.dp).semantics { contentDescription = label }.liquid(40.dp).pressable(haptic = true, onClick = onClick), contentAlignment = Alignment.Center) {
        Icon(icon, Color.White, 19.dp)
    }
}

// ---------------------------------------------------------------------------------------------
// Controls

@Composable
private fun ControlsPage() {
    val ctx = LocalContext.current
    var ask by remember(PanelState.attached) { mutableStateOf(false) }
    BoxWithConstraints(Modifier.fillMaxSize().pointerInput(Unit) { detectTapGestures { PanelState.close() } }) {
        val gap = 15.dp
        val cell = (maxWidth - 44.dp - gap * 3) / 4
        val pill = Modifier.height(70.dp)
        fun settings(action: String) { PanelState.close(); launch(ctx, Intent(ctx, SettingsActivity::class.java).setAction(action)) }
        fun after(ms: Long, run: () -> Unit) { PanelState.close(); android.os.Handler(android.os.Looper.getMainLooper()).postDelayed(run, ms) }
        Column(
            Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 22.dp).padding(top = 6.dp, bottom = 48.dp),
            verticalArrangement = Arrangement.spacedBy(gap),
        ) {
            Row(horizontalArrangement = Arrangement.spacedBy(gap)) {
                WideTile(Icons.Wifi, "Wi-Fi", if (!Sys.wifiEnabled) "Off" else Sys.wifiName.ifEmpty { if (Sys.wifiConnected) "Connected" else "On" },
                    Sys.wifiEnabled, pill.weight(1f), onLong = { settings(Settings.ACTION_WIFI_SETTINGS) }) { Sys.changeWifi(!Sys.wifiEnabled) }
                WideTile(Icons.Bluetooth, "Bluetooth", if (!Sys.btEnabled) "Off" else Sys.btDevice.ifEmpty { "On" },
                    Sys.btEnabled, pill.weight(1f), onLong = { settings(Settings.ACTION_BLUETOOTH_SETTINGS) }) { Sys.changeBluetooth(!Sys.btEnabled) }
            }
            Row(Modifier.height((cell * 2 + gap).coerceIn(160.dp, 180.dp)), horizontalArrangement = Arrangement.spacedBy(gap)) {
                MediaCard(Modifier.weight(1f))
                Level(Sys.brightness, Icons.Sun, Modifier.width(cell), Sys::changeBrightness)
                Level(Sys.volume, if (Sys.volume <= .01f) Icons.Mute else Icons.Volume, Modifier.width(cell), Sys::changeVolume)
            }
            Row(horizontalArrangement = Arrangement.spacedBy(gap)) {
                val data = Sys.mobileData && Sys.simReady
                WideTile(Icons.Data, "Mobile data", if (!Sys.simReady) "No SIM" else if (data) Sys.cellType.ifEmpty { "On" } else "Off", data, pill.weight(1f)) { Sys.changeMobileData(!Sys.mobileData) }
                WideTile(Icons.Laptop, "Nexi Link", if (Link.connected) Link.peerName.ifBlank { "Connected" } else if (Link.paired) "Offline" else "Pair a device", Link.connected, pill.weight(1f)) {
                    PanelState.close()
                    launch(ctx, Intent(ctx, LinkActivity::class.java))
                }
            }
            val every = listOf(
                Control("flight", Icons.Airplane, "Flight mode", Sys.airplane) { Sys.changeAirplane(!Sys.airplane) },
                Control("torch", Icons.Torch, "Torch", Sys.torch) { Sys.changeTorch(!Sys.torch) },
                Control("focus", Icons.Moon, "Focus", Sys.dnd) { Sys.changeDnd(!Sys.dnd) },
                Control("rotate", Icons.Rotate, "Rotation", Sys.autoRotate) { Sys.changeAutoRotate(!Sys.autoRotate) },
                Control("hotspot", Icons.Hotspot, "Hotspot", Sys.hotspot) { Sys.changeHotspot(!Sys.hotspot) },
                Control("saver", Icons.Leaf, "Saver", Sys.powerSave) { Sys.changePowerSave(!Sys.powerSave) },
                Control("ring", listOf(Icons.Mute, Icons.Vibrate, Icons.Bell)[Sys.ringer.coerceIn(0, 2)], listOf("Silent", "Vibrate", "Ring")[Sys.ringer.coerceIn(0, 2)], Sys.ringer != 2) { Sys.selectRinger((Sys.ringer + 2) % 3) },
                Control("shot", Icons.Screenshot, "Screenshot", false) { after(450) { Sys.screenshot() } },
                Control("record", Icons.Record, if (Recorder.running) "Stop" else "Record", Recorder.running) { if (Recorder.running) { Recorder.stop(ctx); PanelState.close() } else ask = true },
                Control("timer", Icons.Timer, "Timer", false) { PanelState.close(); launch(ctx, Intent(ctx, com.nexiloop.nexios.apps.clock.ClockActivity::class.java)) },
                Control("calc", Icons.Calculator, "Calculator", false) { PanelState.close(); launch(ctx, Intent(ctx, com.nexiloop.nexios.apps.calc.CalcActivity::class.java)) },
                Control("dark", Icons.Contrast, "Dark mode", Sys.darkMode) { Sys.changeDarkMode(!Sys.darkMode) },
                Control("settings", Icons.Settings, "Settings", false) { PanelState.close(); launch(ctx, Intent(ctx, SettingsActivity::class.java)) },
                Control("location", Icons.Location, "Location", Sys.locationOn) { Sys.changeLocation(!Sys.locationOn) },
                Control("space", Icons.Layers, "Space", false) { after(450) { com.nexiloop.nexios.apps.space.Space.captureScreen(ctx) } },
                Control("ai", Icons.Sparkle, "Ask screen", false) { PanelState.close(); com.nexiloop.nexios.apps.ai.AiActivity.askScreen(ctx) },
                Control("cam", Icons.Camera, "Camera use", !Privacy.cameraBlocked) { Privacy.block(Privacy.Sensor.Camera, !Privacy.cameraBlocked) },
                Control("mic", Icons.Mic, "Mic use", !Privacy.micBlocked) { Privacy.block(Privacy.Sensor.Mic, !Privacy.micBlocked) },
                Control("pair", Icons.Qr, "Pair", false) { PanelState.close(); launch(ctx, Intent(ctx, LinkPairActivity::class.java)) },
            ).filter { it.id != "ai" || com.nexiloop.nexios.apps.ai.Ai.on }
            val off = com.nexiloop.nexios.ui.Prefs.string("controls_off", "space,cam,mic,pair,location").split(',').toSet()
            (if (editing) every else every.filter { it.id !in off }).chunked(4).forEach { row ->
                Row(horizontalArrangement = Arrangement.spacedBy(gap)) {
                    row.forEach { t ->
                        if (editing) Box(Modifier.graphicsLayer { alpha = if (t.id in off) .4f else 1f }) {
                            RoundTile(t.icon, t.label, false, cell) { com.nexiloop.nexios.ui.Prefs.set("controls_off", (if (t.id in off) off - t.id else off + t.id).filter { it.isNotEmpty() }.joinToString(",")) }
                            Box(Modifier.align(Alignment.TopEnd).padding(end = 6.dp).size(20.dp).clip(CircleShape).background(Color.White), Alignment.Center) { Icon(if (t.id in off) Icons.Plus else Icons.Minus, Color.Black, 13.dp) }
                        } else RoundTile(t.icon, t.label, t.on, cell, t.run)
                    }
                }
            }
        }
        if (ask) {
            var microphone by remember { mutableStateOf(false) }
            val c = Nexi.colors
            Box(Modifier.fillMaxSize().background(Color(0x58000000)).pointerInput(Unit) { detectTapGestures { ask = false } }, Alignment.BottomCenter) {
                Column(Modifier.fillMaxWidth().clip(RoundedCornerShape(topStart = 34.dp, topEnd = 34.dp)).background(c.surface)
                    .pointerInput(Unit) { detectTapGestures {} }.padding(24.dp).padding(bottom = 32.dp),
                    verticalArrangement = Arrangement.spacedBy(16.dp)) {
                    T("Record your screen?", Nexi.type.title)
                    T("Everything visible, including messages and notifications, will be saved to Movies/Recordings.", Nexi.type.body, c.textDim)
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Icon(Icons.Mic, c.accent, 22.dp)
                        T(if (Privacy.micBlocked) "Microphone blocked" else "Use microphone", Nexi.type.body, modifier = Modifier.weight(1f).padding(start = 10.dp))
                        if (!Privacy.micBlocked) com.nexiloop.nexios.ui.NexiSwitch(microphone, { microphone = it })
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        com.nexiloop.nexios.ui.PillButton("Cancel", c.glassHigh, c.text, Modifier.weight(1f)) { ask = false }
                        com.nexiloop.nexios.ui.PillButton("Start recording", c.accent, c.onAccent, Modifier.weight(1f)) {
                            ask = false
                            PanelState.close()
                            android.os.Handler(android.os.Looper.getMainLooper()).postDelayed({
                                if (!PanelState.attached && !ctx.getSystemService(android.app.KeyguardManager::class.java).isKeyguardLocked)
                                    Recorder.start(ctx, microphone)
                            }, 600)
                        }
                    }
                }
            }
        }
    }
}

private class Control(val id: String, val icon: NexiIcon, val label: String, val on: Boolean, val run: () -> Unit)

private val Lit = Color(0xFF0A7AFF)

@Composable
private fun WideTile(icon: NexiIcon, title: String, state: String, on: Boolean, modifier: Modifier, onLong: (() -> Unit)? = null, onClick: () -> Unit) {
    Row(
        modifier.liquid(35.dp).pressable(haptic = true, onLongClick = onLong, onClick = onClick).padding(horizontal = 11.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        Box(Modifier.size(48.dp).clip(CircleShape).background(if (on) Lit else Color(0x26FFFFFF)), contentAlignment = Alignment.Center) {
            Icon(icon, Color.White, 23.dp)
        }
        Column {
            T(title, Nexi.type.label.copy(fontSize = 15.sp, fontWeight = FontWeight(630)), Color.White, maxLines = 1)
            T(state, Nexi.type.caption.copy(fontSize = 13.sp), Color.White.copy(alpha = 0.72f), maxLines = 1)
        }
    }
}

@Composable
private fun RoundTile(icon: NexiIcon, label: String, on: Boolean, cell: Dp, onClick: () -> Unit) {
    val lit by animateColorAsState(if (on) Color.White else Color.Transparent, Motion.snappy(), label = "round")
    Column(Modifier.width(cell), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Box(Modifier.size((cell - 8.dp).coerceAtMost(66.dp)).liquid(40.dp).background(lit).pressable(haptic = true, onClick = onClick), contentAlignment = Alignment.Center) {
            Icon(icon, if (on) Lit else Color.White, 25.dp)
        }
        T(label, Nexi.type.caption.copy(fontSize = 12.sp, fontWeight = FontWeight(550)), Color.White.copy(alpha = .92f), maxLines = 1)
    }
}

@Composable
private fun Level(value: Float, icon: NexiIcon, modifier: Modifier, set: (Float) -> Unit) {
    Box(modifier.fillMaxHeight().liquid(34.dp)
        .pointerInput(Unit) {
            awaitEachGesture {
                val down = awaitFirstDown()
                down.consume()
                fun apply(y: Float) = set((1f - y / size.height).coerceIn(0f, 1f))
                apply(down.position.y)
                drag(down.id) { it.consume(); apply(it.position.y) }
            }
        }, Alignment.BottomCenter) {
        Box(Modifier.fillMaxWidth().fillMaxHeight(value.coerceIn(0f, 1f)).background(Color(0xF7FFFFFF)))
        Icon(icon, if (value > .17f) Color(0xFF5B5E66) else Color.White, 26.dp, Modifier.padding(bottom = 20.dp))
    }
}

@Composable
private fun MediaCard(modifier: Modifier) {
    val ctx = LocalContext.current
    fun open() {
        PanelState.close()
        if (Media.active) Media.open() else launch(ctx, Intent(ctx, com.nexiloop.nexios.apps.music.MusicActivity::class.java))
    }
    Column(
        modifier.fillMaxHeight().liquid(34.dp).pressable(scaleTo = .98f) { open() }
            .padding(horizontal = 16.dp, vertical = 14.dp),
        verticalArrangement = Arrangement.SpaceBetween,
    ) {
        val art = Media.art
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
            if (art != null) Image(art, null, Modifier.size(42.dp).clip(RoundedCornerShape(11.dp)), contentScale = ContentScale.Crop)
            else Box(Modifier.size(42.dp).clip(RoundedCornerShape(11.dp)).background(Color(0x32FFFFFF)), Alignment.Center) { Icon(Icons.Music, Color.White, 22.dp) }
            Icon(Icons.Headphones, Color.White, 18.dp)
        }
        Column {
            T(Media.title.ifEmpty { "Music" }, Nexi.type.headline.copy(fontSize = 15.sp), Color.White, maxLines = 1)
            T(Media.artist.ifEmpty { if (Media.active) "Playing" else "Open library" }, Nexi.type.caption, Color(0xCCFFFFFF), maxLines = 1)
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
            listOf(Icons.Prev, if (Media.playing) Icons.Pause else Icons.Play, Icons.Next).forEachIndexed { i, glyph ->
                Box(Modifier.weight(1f).height(36.dp).pressable(haptic = true) {
                    if (!Media.active) open() else when (i) { 0 -> Media.previous(); 1 -> Media.toggle(); else -> Media.next() }
                }, Alignment.Center) { Icon(glyph, if (Media.active || i == 1) Color.White else Color(0x75FFFFFF), 21.dp) }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Notifications

fun visible(list: List<StatusBarNotification>): List<StatusBarNotification> = list.filter { sbn ->
    val n = sbn.notification
    val summary = n.flags and Notification.FLAG_GROUP_SUMMARY != 0
    val hasChildren = summary && list.any { it !== sbn && it.groupKey == sbn.groupKey }
    !hasChildren && !n.extras.containsKey(Notification.EXTRA_MEDIA_SESSION) &&
        (n.extras.getCharSequence(Notification.EXTRA_TITLE) != null || n.extras.getCharSequence(Notification.EXTRA_TEXT) != null)
}

@Composable
private fun NotificationsPage() {
    val km = LocalContext.current.getSystemService(android.app.KeyguardManager::class.java)
    if (PanelState.attached && km.isDeviceLocked) {
        Box(Modifier.fillMaxSize(), Alignment.Center) { T("Unlock to see notifications", Nexi.type.body, Color.White) }
        return
    }
    val live = Island.items.firstOrNull { !it.transient && it.kind != IslandKind.Shelf }
    val list = visible(NotifStore.items).filterNot { it.key == live?.id }
    val (silent, regular) = list.partition { NotifStore.silent(it.key) }
    Column(Modifier.fillMaxSize()) {
        if (live != null) BoxWithConstraints(Modifier.padding(horizontal = 16.dp, vertical = 8.dp).fillMaxWidth()
            .liquid(24.dp)) {
            IslandExpanded(live, maxWidth)
        }
        if (list.isEmpty() && live == null) {
            Box(Modifier.fillMaxSize().pointerInput(Unit) { detectTapGestures { PanelState.close() } }, contentAlignment = Alignment.Center) {
                Column(horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    Icon(Icons.Bell, Color.White, 34.dp)
                    T("You're all caught up", Nexi.type.body, Color.White)
                }
            }
        } else {
            LazyColumn(
                Modifier.fillMaxSize(),
                contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 8.dp, bottom = 48.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                items(regular, key = { it.key }) { sbn -> NotificationCard(sbn, Modifier.animateItem()) }
                if (silent.isNotEmpty()) {
                    item { T("Silent", Nexi.type.headline, Color.White, Modifier.padding(start = 8.dp, top = 10.dp)) }
                    items(silent, key = { it.key }) { sbn -> NotificationCard(sbn, Modifier.animateItem()) }
                }
            }
        }
    }
}

private val labels = HashMap<String, String>()

private fun appLabel(ctx: android.content.Context, pkg: String): String = labels.getOrPut(pkg) {
    Hidden.tryOr(pkg) { ctx.packageManager.getApplicationLabel(ctx.packageManager.getApplicationInfo(pkg, 0)).toString() }
}

@Composable
fun NotificationCard(sbn: StatusBarNotification, modifier: Modifier = Modifier, onOpen: () -> Unit = { PanelState.close() }) = NexiTheme(dark = true) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val n = sbn.notification
    val x = n.extras
    val title = x.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
    val text = (x.getCharSequence(Notification.EXTRA_BIG_TEXT) ?: x.getCharSequence(Notification.EXTRA_TEXT))?.toString().orEmpty()
    val icon = remember(sbn.packageName, n.channelId) {
        if (sbn.packageName == ctx.packageName && n.channelId == "link_approvals") Images.app(ctx.packageName, LinkActivity::class.java.name)
        else if (sbn.packageName == ctx.packageName && n.channelId == "texts") Images.app(ctx.packageName, com.nexiloop.nexios.apps.connect.MessagesActivity::class.java.name)
        else Images.app(sbn.packageName)
    }
    val offset = remember { Animatable(0f) }
    val scope = rememberCoroutineScope()
    val widthPx = with(LocalDensity.current) { 360.dp.toPx() }

    Column(
        modifier
            .fillMaxWidth()
            .graphicsLayer {
                translationX = offset.value
                alpha = 1f - (kotlin.math.abs(offset.value) / widthPx).coerceIn(0f, 1f) * 0.8f
            }
            .liquid(26.dp)
            .pointerInput(sbn.key) {
                detectHorizontalDragGestures(
                    onDragEnd = {
                        scope.launch {
                            if (kotlin.math.abs(offset.value) > widthPx * 0.3f && sbn.isClearable) {
                                offset.animateTo(if (offset.value > 0) widthPx * 1.2f else -widthPx * 1.2f, Motion.snappy())
                                NotifService.instance?.cancelNotification(sbn.key)
                            } else offset.animateTo(0f, Motion.bouncy())
                        }
                    },
                ) { ch, dx ->
                    ch.consume()
                    scope.launch { offset.snapTo(offset.value + if (sbn.isClearable) dx else dx * 0.25f) }
                }
            }
            .pressable(scaleTo = 0.98f) {
                Hidden.tryOr(Unit) { n.contentIntent?.send() }
                if (n.flags and Notification.FLAG_AUTO_CANCEL != 0) NotifService.instance?.cancelNotification(sbn.key)
                onOpen()
            }
            .padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            if (icon != null) Image(icon, appLabel(ctx, sbn.packageName), Modifier.size(46.dp).clip(Squircle(13.dp)))
            Column(Modifier.weight(1f)) {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    T(title.ifBlank { appLabel(ctx, sbn.packageName) }, Nexi.type.headline.copy(fontSize = 16.sp), modifier = Modifier.weight(1f), maxLines = 1)
                    T(DateFormat.getTimeFormat(ctx).format(Date(sbn.postTime)), Nexi.type.caption, c.textFaint)
                }
                if (text.isNotEmpty()) T(text, Nexi.type.body.copy(fontSize = 14.sp), c.textDim, maxLines = 3)
            }
        }
        val max = x.getInt(Notification.EXTRA_PROGRESS_MAX, 0)
        if (max > 0) {
            val f = x.getInt(Notification.EXTRA_PROGRESS, 0) / max.toFloat()
            Box(Modifier.fillMaxWidth().height(4.dp).clip(CircleShape).background(c.glassHigh)) {
                Box(Modifier.fillMaxWidth(f.coerceIn(0f, 1f)).fillMaxHeight().background(c.accent))
            }
        }
        val actions = n.actions?.filter { it.remoteInputs.isNullOrEmpty() }.orEmpty().take(3)
        if (actions.isNotEmpty()) {
            Row(Modifier.padding(start = 58.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                actions.forEach { a ->
                    Box(
                        Modifier.clip(CircleShape).background(c.glassHigh).pressable(haptic = true) { Hidden.tryOr(Unit) { a.actionIntent?.send() } }.padding(horizontal = 14.dp, vertical = 8.dp),
                    ) { T(a.title?.toString().orEmpty(), Nexi.type.label.copy(fontWeight = FontWeight(620)), Color.White, maxLines = 1) }
                }
            }
        }
    }
}

package com.nexiloop.nexios.sys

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

private val Tile: Color @Composable get() = if (Nexi.colors.dark) Color(0x72120F1D) else Color(0x40120F1D)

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
        com.nexiloop.nexios.ui.Frost(p)
        Box(Modifier.fillMaxSize().background(Color(0xFF110C1A).copy(alpha = (if (c.dark) .58f else .28f) * p)))
        if (p > .8f) StatusStrip(barH, Modifier.fillMaxWidth().height(barH), (p - .8f) * 5f)
        // On tablets and in landscape the panel is a column at the side it was pulled from, not a full-width sheet.
        val wide = androidx.compose.ui.platform.LocalConfiguration.current.screenWidthDp >= 600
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
            PanelHeader()
            HorizontalPager(pager, Modifier.fillMaxSize(), beyondViewportPageCount = 1) { page ->
                if (page == PanelState.NOTIFICATIONS) NotificationsPage() else ControlsPage()
            }
        }
    }
}

@Composable
private fun PanelHeader() {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val now = Sys.now
    Row(Modifier.fillMaxWidth().padding(start = 24.dp, end = 18.dp, top = 12.dp, bottom = 20.dp), verticalAlignment = Alignment.CenterVertically) {
        if (PanelState.page == PanelState.NOTIFICATIONS) {
            T(DateFormat.format(if (DateFormat.is24HourFormat(ctx)) "HH:mm" else "h:mm", now).toString(),
                Nexi.type.display.copy(fontSize = 46.sp, lineHeight = 52.sp), Color.White)
            Spacer(Modifier.width(9.dp))
            T(DateFormat.format("MMM d\nEEE", now).toString(), Nexi.type.label, Color.White, Modifier.weight(1f))
        } else {
            T(DateFormat.format("EEE d MMM", now).toString(), Nexi.type.headline, Color.White, Modifier.weight(1f))
        }
        Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            if (PanelState.page == PanelState.CONTROLS) RoundAction(Icons.Sparkle) {
                PanelState.close()
                com.nexiloop.nexios.apps.ai.AiActivity.askScreen(ctx)
            }
            RoundAction(Icons.Settings) {
                PanelState.close()
                launch(ctx, Intent(ctx, SettingsActivity::class.java))
            }
            if (PanelState.page == PanelState.CONTROLS) RoundAction(Icons.Power) {
                PanelState.close()
                Sys.injectKey(android.view.KeyEvent.KEYCODE_SLEEP)
            }
        }
    }
}

private fun launch(ctx: android.content.Context, intent: Intent) {
    Hidden.tryOr(Unit) { ctx.startActivity(intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }
}

@Composable
private fun RoundAction(icon: NexiIcon, onClick: () -> Unit) {
    Box(Modifier.size(40.dp).clip(CircleShape).background(Tile).pressable(haptic = true, onClick = onClick), contentAlignment = Alignment.Center) {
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
        val gap = 11.dp
        val cell = (maxWidth - 44.dp - gap * 3) / 4
        Column(
            Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(horizontal = 22.dp).padding(bottom = 48.dp),
            verticalArrangement = Arrangement.spacedBy(gap),
        ) {
            Row(horizontalArrangement = Arrangement.spacedBy(gap)) {
                WideTile(
                    Icons.Wifi, "Wi-Fi", if (!Sys.wifiEnabled) "Off" else Sys.wifiName.ifEmpty { if (Sys.wifiConnected) "Connected" else "On" },
                    Sys.wifiEnabled, Modifier.weight(1f).height(72.dp), onLong = { PanelState.close(); launch(ctx, Intent(ctx, SettingsActivity::class.java).setAction(Settings.ACTION_WIFI_SETTINGS)) },
                ) { Sys.changeWifi(!Sys.wifiEnabled) }
                WideTile(
                    Icons.Bluetooth, "Bluetooth", if (!Sys.btEnabled) "Off" else Sys.btDevice.ifEmpty { "On" },
                    Sys.btEnabled, Modifier.weight(1f).height(72.dp), onLong = { PanelState.close(); launch(ctx, Intent(ctx, SettingsActivity::class.java).setAction(Settings.ACTION_BLUETOOTH_SETTINGS)) },
                ) { Sys.changeBluetooth(!Sys.btEnabled) }
            }
            Row(Modifier.height((cell * 2 + gap).coerceIn(153.dp, 174.dp)), horizontalArrangement = Arrangement.spacedBy(gap)) {
                MediaCard(Modifier.weight(1f))
                Level(Sys.brightness, Icons.Sun, Color(0xFFF7A723), Modifier.width(cell), Sys::changeBrightness)
                Level(Sys.volume, if (Sys.volume <= .01f) Icons.Mute else Icons.Volume, Nexi.colors.accent, Modifier.width(cell), Sys::changeVolume)
            }
            Row(horizontalArrangement = Arrangement.spacedBy(gap)) {
                Row(Modifier.weight(1f).height(66.dp).clip(RoundedCornerShape(24.dp)).background(Tile),
                    verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.SpaceEvenly) {
                    listOf(Icons.Bell, Icons.Vibrate, Icons.Mute).forEachIndexed { index, icon ->
                        val active = Sys.ringer == 2 - index
                        Box(Modifier.size((cell * .54f).coerceAtMost(48.dp)).clip(CircleShape)
                            .background(if (active) Color.White else Color.Transparent)
                            .pressable(haptic = true) { Sys.selectRinger(2 - index) }, Alignment.Center) {
                            Icon(icon, if (active) Color(0xFFF45163) else Color.White, 22.dp)
                        }
                    }
                }
                WideTile(Icons.Laptop, Link.peerName.ifBlank { "Nexi Link" },
                    if (Link.connected) "Connected" else if (Link.paired) "Offline" else "Pair device", Link.connected,
                    Modifier.weight(1f).height(66.dp)) {
                    PanelState.close()
                    launch(ctx, Intent(ctx, LinkActivity::class.java))
                }
            }
            Spacer(Modifier.height(2.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(gap)) {
                RoundTile(Icons.Torch, "Torch", Sys.torch, cell) { Sys.changeTorch(!Sys.torch) }
                RoundTile(Icons.Location, "Location", Sys.locationOn, cell) { Sys.changeLocation(!Sys.locationOn) }
                RoundTile(Icons.Airplane, "Flight mode", Sys.airplane, cell) { Sys.changeAirplane(!Sys.airplane) }
                RoundTile(Icons.Rotate, "Auto-rotate", Sys.autoRotate, cell) { Sys.changeAutoRotate(!Sys.autoRotate) }
            }
            Row(horizontalArrangement = Arrangement.spacedBy(gap)) {
                RoundTile(Icons.Moon, "Focus", Sys.dnd, cell) { Sys.changeDnd(!Sys.dnd) }
                RoundTile(Icons.Hotspot, "Hotspot", Sys.hotspot, cell) { Sys.changeHotspot(!Sys.hotspot) }
                RoundTile(Icons.Contrast, "Dark", Sys.darkMode, cell) { Sys.changeDarkMode(!Sys.darkMode) }
                RoundTile(Icons.Screenshot, "Capture", false, cell) {
                    PanelState.close()
                    android.os.Handler(android.os.Looper.getMainLooper()).postDelayed({ Sys.screenshot() }, 450)
                }
            }
            Row(horizontalArrangement = Arrangement.spacedBy(gap)) {
                val ctx = androidx.compose.ui.platform.LocalContext.current
                RoundTile(Icons.Record, if (Recorder.running) "Stop" else "Record", Recorder.running, cell) {
                    if (Recorder.running) {
                        Recorder.stop(ctx)
                        PanelState.close()
                    } else ask = true
                }
                RoundTile(Icons.Leaf, "Saver", Sys.powerSave, cell) { Sys.changePowerSave(!Sys.powerSave) }
                RoundTile(Icons.Layers, "Space", false, cell) {
                    PanelState.close()
                    android.os.Handler(android.os.Looper.getMainLooper()).postDelayed({ com.nexiloop.nexios.apps.space.Space.captureScreen(ctx) }, 450)
                }
                RoundTile(Icons.Calculator, "Calculator", false, cell) {
                    PanelState.close()
                    launch(ctx, Intent(ctx, com.nexiloop.nexios.apps.calc.CalcActivity::class.java))
                }
            }
            Row(horizontalArrangement = Arrangement.spacedBy(gap)) {
                RoundTile(Icons.Camera, "Camera", !Privacy.cameraBlocked, cell) { Privacy.block(Privacy.Sensor.Camera, !Privacy.cameraBlocked) }
                RoundTile(Icons.Mic, "Mic", !Privacy.micBlocked, cell) { Privacy.block(Privacy.Sensor.Mic, !Privacy.micBlocked) }
                RoundTile(Icons.Data, "Mobile data", Sys.mobileData && Sys.simReady, cell) { Sys.changeMobileData(!Sys.mobileData) }
                RoundTile(Icons.Qr, "Pair", false, cell) {
                    PanelState.close()
                    launch(ctx, Intent(ctx, LinkPairActivity::class.java))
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

@Composable
private fun WideTile(icon: NexiIcon, title: String, state: String, on: Boolean, modifier: Modifier, onLong: (() -> Unit)? = null, onClick: () -> Unit) {
    val c = Nexi.colors
    val bg = Tile
    val fg = Color.White
    Row(
        modifier.clip(RoundedCornerShape(24.dp)).background(bg).pressable(haptic = true, onLongClick = onLong, onClick = onClick).padding(horizontal = 11.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        Box(Modifier.size(40.dp).clip(CircleShape).background(if (on) Color.White else Color(0x30FFFFFF)), contentAlignment = Alignment.Center) {
            Icon(icon, if (on) c.accent else fg, 21.dp)
        }
        Column {
            T(title, Nexi.type.label.copy(fontSize = 14.sp, fontWeight = FontWeight(650)), fg, maxLines = 1)
            T(state, Nexi.type.caption.copy(fontSize = 12.sp), fg.copy(alpha = 0.7f), maxLines = 1)
        }
    }
}

@Composable
private fun RoundTile(icon: NexiIcon, label: String, on: Boolean, cell: Dp, onClick: () -> Unit) {
    val c = Nexi.colors
    val bg by animateColorAsState(if (on) Color.White else Tile, Motion.snappy(), label = "round")
    Column(Modifier.width(cell), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Box(Modifier.size((cell - 13.dp).coerceAtMost(66.dp)).clip(Squircle(22.dp)).background(bg).pressable(haptic = true, onClick = onClick), contentAlignment = Alignment.Center) {
            Icon(icon, if (on) c.accent else Color.White, 25.dp)
        }
        T(label, Nexi.type.caption, Color.White, maxLines = 1)
    }
}

@Composable
private fun Level(value: Float, icon: NexiIcon, tint: Color, modifier: Modifier, set: (Float) -> Unit) {
    Box(modifier.fillMaxHeight().clip(RoundedCornerShape(25.dp)).background(Tile)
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
        Icon(icon, if (value > .17f) tint else Color.White, 24.dp, Modifier.padding(bottom = 18.dp))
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
        modifier.fillMaxHeight().clip(RoundedCornerShape(25.dp)).background(Tile).pressable(scaleTo = .98f) { open() }
            .padding(horizontal = 15.dp, vertical = 11.dp),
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
            .clip(RoundedCornerShape(24.dp)).background(Color(0xBB080710))) {
            IslandExpanded(live, maxWidth)
        }
        Row(Modifier.fillMaxWidth().padding(horizontal = 24.dp, vertical = 4.dp), verticalAlignment = Alignment.CenterVertically) {
            T("Notifications", Nexi.type.title, Color.White, Modifier.weight(1f))
            if (list.any { it.isClearable }) {
                Box(Modifier.clip(CircleShape).background(Tile).pressable(haptic = true) { NotifService.instance?.cancelAllNotifications() }.padding(horizontal = 14.dp, vertical = 8.dp)) {
                    T("Clear all", Nexi.type.label, Color.White)
                }
            }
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
fun NotificationCard(sbn: StatusBarNotification, modifier: Modifier = Modifier, onOpen: () -> Unit = { PanelState.close() }) = NexiTheme {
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
            .clip(RoundedCornerShape(21.dp))
            .background(c.surface.copy(alpha = .86f))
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
            if (icon != null) Image(icon, appLabel(ctx, sbn.packageName), Modifier.size(40.dp).clip(Squircle(11.dp)))
            Column(Modifier.weight(1f)) {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    T(title.ifBlank { appLabel(ctx, sbn.packageName) }, Nexi.type.headline.copy(fontSize = 15.5.sp), modifier = Modifier.weight(1f), maxLines = 1)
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
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                actions.forEach { a ->
                    Box(
                        Modifier.clip(CircleShape).background(c.glassHigh).pressable(haptic = true) { Hidden.tryOr(Unit) { a.actionIntent?.send() } }.padding(horizontal = 14.dp, vertical = 8.dp),
                    ) { T(a.title?.toString().orEmpty(), Nexi.type.label, c.accent, maxLines = 1) }
                }
            }
        }
    }
}

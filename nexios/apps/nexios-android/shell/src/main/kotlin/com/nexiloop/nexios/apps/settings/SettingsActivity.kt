package com.nexiloop.nexios.apps.settings

import com.nexiloop.nexios.ui.liquid
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.media.AudioManager
import android.net.wifi.WifiManager
import android.os.Bundle
import android.provider.Settings
import android.text.format.Formatter
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.unit.sp
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.home.Apps
import com.nexiloop.nexios.sys.Hidden.tryOr
import com.nexiloop.nexios.sys.Privacy
import com.nexiloop.nexios.sys.Link
import com.nexiloop.nexios.sys.Sys
import com.nexiloop.nexios.ui.AccentPresets
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Images
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiIcon
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.Prefs
import com.nexiloop.nexios.ui.RoundButton
import com.nexiloop.nexios.ui.Sheet
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

sealed interface Page {
    data object Main : Page
    data object Wifi : Page
    data object Bluetooth : Page
    data object Network : Page
    data object Look : Page
    data object Display : Page
    data object Sound : Page
    data object Notifications : Page
    data object AppList : Page
    data class App(val pkg: String) : Page
    data object Privacy : Page
    data object NexiLink : Page
    data class LinkFiles(val path: String) : Page
    data class Permission(val index: Int) : Page
    data object Battery : Page
    data object Storage : Page
    data object Security : Page
    data object Time : Page
    data object About : Page
}

private class Entry(val page: Page, val title: String, val icon: NexiIcon, val tint: Long, val words: String, val summary: () -> String)

private val entries = listOf(
    listOf(
        Entry(Page.Wifi, "Wi-Fi", Icons.Wifi, 0xFF3D7BFF, "wifi wireless internet network") { if (!Sys.wifiEnabled) "Off" else Sys.wifiName.ifEmpty { "Not connected" } },
        Entry(Page.Bluetooth, "Bluetooth", Icons.Bluetooth, 0xFF3D7BFF, "bluetooth pair headphones") { if (Sys.btEnabled) Sys.btDevice.ifEmpty { "On" } else "Off" },
        Entry(Page.Network, "Mobile network", Icons.Cell, 0xFF34B36B, "mobile data sim airplane flight hotspot tethering carrier") { if (Sys.airplane) "Airplane mode" else Sys.carrier.ifEmpty { "No SIM" } },
        Entry(Page.NexiLink, "Nexi Link", Icons.Laptop, 0xFF7A5CFF, "nexi link computer desktop solyra pair clipboard files continuity") { if (Link.peerName.isEmpty()) "Pair with your computer" else if (Link.connected) "Connected to ${Link.peerName}" else Link.peerName },
    ),
    listOf(
        Entry(Page.Look, "Home, lock screen & style", Icons.Palette, 0xFFF29B38, "personalisation wallpaper icons columns accent colour color theme dark light style") { "Wallpaper, icons, theme" },
        Entry(Page.Display, "Display", Icons.Sun, 0xFFF29B38, "brightness dark font size text rotate sleep timeout screen") { "Brightness, text size, sleep" },
        Entry(Page.Sound, "Sound and vibration", Icons.Volume, 0xFFFF4F8B, "volume ringtone silent vibrate do not disturb haptic") { "Volume, Do Not Disturb" },
        Entry(Page.Notifications, "Notifications & island", Icons.Bell, 0xFFFF5D3E, "notifications alerts lock screen notch dynamic camera dot") { "Per-app alerts, lock screen" },
    ),
    listOf(
        Entry(Page.AppList, "Apps", Icons.Apps, 0xFF00B8A9, "apps applications uninstall force stop storage permissions") { "Installed apps, storage, permissions" },
        Entry(Page.Privacy, "Privacy", Icons.Shield, 0xFF3D7BFF, "privacy permission camera microphone location contacts") { "Permissions, location" },
        Entry(Page.Security, "Lock screen and security", Icons.Lock, 0xFF34B36B, "lock pin password pattern fingerprint security") { "Screen lock, lock screen content" },
    ),
    listOf(
        Entry(Page.Battery, "Battery", Icons.Battery, 0xFF34B36B, "battery power saver charging") { "${Sys.batteryLevel}%" + if (Sys.charging) ", charging" else "" },
        Entry(Page.Storage, "Storage", Icons.Storage, 0xFF8A8F9C, "storage space disk free") { "Space used by apps and media" },
        Entry(Page.Time, "Date and time", Icons.Clock, 0xFF8A8F9C, "date time clock 24 hour zone") { java.util.TimeZone.getDefault().id },
        Entry(Page.About, "About phone", Icons.Info, 0xFF8A8F9C, "about version model name build android nexios") { SettingsData.deviceName },
    ),
)

class LinkActivity : SettingsActivity()

open class SettingsActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        SettingsData.ctx = applicationContext
        Sys.start(applicationContext)
        val start = when {
            this is LinkActivity -> Page.NexiLink
            intent.action == android.provider.Settings.ACTION_WIFI_SETTINGS -> Page.Wifi
            intent.action == android.provider.Settings.ACTION_BLUETOOTH_SETTINGS -> Page.Bluetooth
            else -> Page.Main
        }
        setContent { NexiTheme { SettingsApp(start, ::finish) } }
    }
}

@Composable
private fun SettingsApp(start: Page, exit: () -> Unit) {
    val stack = remember { mutableStateListOf(start) }
    // Tablets and landscape show the section list beside the open section instead of replacing it.
    val wide = start == Page.Main && androidx.compose.ui.platform.LocalConfiguration.current.screenWidthDp >= 720
    val go: (Page) -> Unit = { stack += it }
    val open: (Page) -> Unit = { stack.removeRange(1, stack.size); stack += it }
    val back: () -> Unit = { if (stack.size > 1) stack.removeAt(stack.lastIndex) else exit() }
    val live = stack.map { it.toString() }
    BackHandler(stack.size > 1, back)
    var depth by remember { mutableIntStateOf(1) }
    val forward = stack.size >= depth
    val holder = androidx.compose.runtime.saveable.rememberSaveableStateHolder()
    val seen = remember { mutableSetOf<String>() }
    LaunchedEffect(live) { (seen - live.toSet()).forEach { holder.removeState(it); seen -= it }; seen += live }
    LaunchedEffect(stack.size) { depth = stack.size }
    if (wide) androidx.compose.foundation.layout.Row(Modifier.fillMaxSize().background(Nexi.colors.bg)) {
        Box(Modifier.width(380.dp)) { MainPage(open) }
        Box(Modifier.weight(1f)) { Pages(stack.last().let { if (it == Page.Main) Page.Wifi else it }, forward, holder, go, back) }
    } else Pages(stack.last(), forward, holder, go, back)
}

@Composable
private fun Pages(current: Page, forward: Boolean, holder: androidx.compose.runtime.saveable.SaveableStateHolder, go: (Page) -> Unit, back: () -> Unit) {
    AnimatedContent(
        current,
        transitionSpec = {
            val dir = if (forward) 1 else -1
            (slideInHorizontally { it / 4 * dir } + fadeIn()) togetherWith (slideOutHorizontally { -it / 4 * dir } + fadeOut())
        },
        modifier = Modifier.fillMaxSize().background(Nexi.colors.bg),
        label = "page",
    ) { page ->
        holder.SaveableStateProvider(page.toString()) {
        when (page) {
            Page.Main -> MainPage(go)
            Page.Wifi -> WifiPage(back)
            Page.Bluetooth -> BluetoothPage(back)
            Page.Network -> NetworkPage(back)
            Page.Look -> LookPage(back)
            Page.Display -> DisplayPage(back)
            Page.Sound -> SoundPage(back)
            Page.Notifications -> NotificationsPage(back)
            Page.AppList -> AppListPage(back, go)
            is Page.App -> AppPage(page.pkg, back, go)
            Page.Privacy -> PrivacyPage(back, go)
            Page.NexiLink -> LinkPage(back) { go(Page.LinkFiles(it)) }
            is Page.LinkFiles -> LinkFilesPage(page.path, back) { go(Page.LinkFiles(it)) }
            is Page.Permission -> PermissionPage(SettingsData.groups[page.index], back)
            Page.Battery -> BatteryPage(back)
            Page.Storage -> StoragePage(back)
            Page.Security -> SecurityPage(back)
            Page.Time -> TimePage(back)
            Page.About -> AboutPage(back)
        }
        }
    }
}

@Composable
private fun MainPage(go: (Page) -> Unit) {
    val c = Nexi.colors
    var query by remember { mutableStateOf("") }
    Screen("Settings", null) {
        item {
            Row(
                Modifier.fillMaxWidth().height(50.dp).clip(CircleShape).background(c.surface).padding(horizontal = 16.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Icon(Icons.Search, c.textDim, 18.dp)
                Box(Modifier.weight(1f).padding(start = 10.dp)) {
                    if (query.isEmpty()) T("Search settings", Nexi.type.body, c.textFaint)
                    androidx.compose.foundation.text.BasicTextField(
                        query, { query = it }, Modifier.fillMaxWidth(), singleLine = true,
                        textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = androidx.compose.ui.graphics.SolidColor(c.accent),
                    )
                }
                if (query.isNotEmpty()) Icon(Icons.Close, c.textDim, 18.dp, Modifier.pressable { query = "" })
            }
        }
        val q = query.trim().lowercase()
        if (q.isEmpty()) {
            group {
                Item(SettingsData.deviceName, "My phone and linked devices", Icons.Device, c.accent,
                    chevron = true, onClick = { go(Page.About) })
            }
            entries.forEachIndexed { i, section ->
                group {
                    if (i == 0) Toggle("Flight mode", Sys.airplane, icon = Icons.Airplane, tint = Color(0xFFFF9226)) { Sys.changeAirplane(it) }
                    section.forEach { e ->
                        val detail = if (e.page in listOf(Page.Wifi, Page.Bluetooth, Page.Network, Page.Battery)) e.summary() else null
                        Item(e.title, icon = e.icon, tint = Color(e.tint), value = detail?.take(15), chevron = true, onClick = { go(e.page) })
                    }
                }
            }
        } else {
            val hits = entries.flatten().filter { q in e(it) }
            if (hits.isEmpty()) item { T("Nothing matches \"$query\"", Nexi.type.body, c.textDim, Modifier.padding(20.dp)) }
            else group { hits.forEach { e -> Item(e.title, e.summary(), e.icon, Color(e.tint), chevron = true, onClick = { go(e.page) }) } }
        }
    }
}

private fun e(entry: Entry) = entry.title.lowercase() + " " + entry.words

// ---- Wi-Fi ---------------------------------------------------------------------------------

@Composable
private fun WifiPage(back: () -> Unit) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    var nets by remember { mutableStateOf(emptyList<SettingsData.Net>()) }
    var asking by remember { mutableStateOf<SettingsData.Net?>(null) }
    var details by remember { mutableStateOf(false) }
    var failed by remember { mutableStateOf<String?>(null) }
    DisposableEffect(Sys.wifiEnabled) {
        val r = object : BroadcastReceiver() {
            override fun onReceive(c: Context, i: Intent) { nets = SettingsData.networks() }
        }
        ctx.registerReceiver(r, IntentFilter(WifiManager.SCAN_RESULTS_AVAILABLE_ACTION).apply { addAction(WifiManager.NETWORK_STATE_CHANGED_ACTION) }, Context.RECEIVER_EXPORTED)
        nets = if (Sys.wifiEnabled) SettingsData.networks() else emptyList()
        onDispose { ctx.unregisterReceiver(r) }
    }
    LaunchedEffect(Sys.wifiEnabled) { while (Sys.wifiEnabled) { SettingsData.scan(); delay(12_000) } }
    fun join(n: SettingsData.Net, password: String) {
        failed = if (SettingsData.connect(n, password)) null else "Couldn't join ${n.ssid}"
    }
    Box {
        Screen("Wi-Fi", back) {
            group { Toggle("Wi-Fi", Sys.wifiEnabled, onChange = { Sys.changeWifi(it) }) }
            if (Sys.wifiEnabled) {
                if (Sys.wifiConnected && Sys.wifiName.isNotEmpty()) group("Connected") {
                    Item(Sys.wifiName, "Tap for details", Icons.Wifi, c.accent, chevron = true, onClick = { details = true })
                }
                failed?.let { msg -> item { T(msg, Nexi.type.label, c.danger, Modifier.padding(start = 10.dp, top = 12.dp)) } }
                val others = nets.filter { !(Sys.wifiConnected && it.ssid == Sys.wifiName) }
                if (others.isNotEmpty()) group("Available networks") {
                    others.forEach { n ->
                        Item(
                            n.ssid, if (n.saved) "Saved" else if (n.secure) "Secured" else "Open", Icons.Wifi,
                            c.surfaceHigh.takeIf { n.level < 2 } ?: c.accent,
                            onClick = { if (n.secure && !n.saved) asking = n else join(n, "") },
                            trailing = { if (n.secure) Icon(Icons.Lock, c.textFaint, 16.dp) },
                        )
                    }
                } else item { Hint(if (nets.isEmpty()) "Looking for networks…" else "No other networks in range.") }
            } else item { Hint("Turn on Wi-Fi to see networks nearby.") }
        }
        asking?.let { n ->
            var pw by remember(n) { mutableStateOf("") }
            Sheet({ asking = null }) {
                T(n.ssid, Nexi.type.title, modifier = Modifier.padding(start = 4.dp, bottom = 12.dp))
                Field(pw, { pw = it }, "Password", password = true)
                Row(Modifier.padding(top = 16.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    PillButton("Cancel", c.surface, c.text, Modifier.weight(1f)) { asking = null }
                    PillButton("Join", if (pw.length >= 8) c.accent else c.surface, if (pw.length >= 8) c.onAccent else c.textFaint, Modifier.weight(1f)) {
                        if (pw.length >= 8) { join(n, pw); asking = null }
                    }
                }
            }
        }
        if (details) Sheet({ details = false }) {
            T(Sys.wifiName, Nexi.type.title, modifier = Modifier.padding(start = 4.dp, bottom = 8.dp))
            SettingsData.wifiDetails().forEach { (k, v) -> Item(k, value = v) }
            PillButton("Forget network", c.surface, c.danger, Modifier.fillMaxWidth().padding(top = 10.dp)) { SettingsData.forget(Sys.wifiName); details = false }
        }
    }
}

// ---- Bluetooth -----------------------------------------------------------------------------

@Composable
private fun BluetoothPage(back: () -> Unit) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val adapter: BluetoothAdapter? = remember { ctx.getSystemService(BluetoothManager::class.java)?.adapter }
    val found = remember { mutableStateListOf<BluetoothDevice>() }
    var paired by remember { mutableStateOf(emptyList<BluetoothDevice>()) }
    var unpair by remember { mutableStateOf<BluetoothDevice?>(null) }
    val permissions = arrayOf(android.Manifest.permission.BLUETOOTH_CONNECT, android.Manifest.permission.BLUETOOTH_SCAN)
    var allowed by remember { mutableStateOf(permissions.all { ctx.checkSelfPermission(it) == android.content.pm.PackageManager.PERMISSION_GRANTED }) }
    val request = androidx.activity.compose.rememberLauncherForActivityResult(
        androidx.activity.result.contract.ActivityResultContracts.RequestMultiplePermissions()
    ) { grants -> allowed = permissions.all { grants[it] == true } }
    if (!allowed) {
        Screen("Bluetooth", back) {
            group {
                Item("Allow nearby devices", "Find and pair Bluetooth devices", Icons.Bluetooth, onClick = { request.launch(permissions) })
            }
        }
        return
    }
    fun refresh() { paired = try { adapter?.bondedDevices?.toList().orEmpty() } catch (_: SecurityException) { allowed = false; emptyList() } }
    fun name(d: BluetoothDevice) = try { d.name ?: d.address } catch (_: SecurityException) { d.address }
    fun bond(d: BluetoothDevice) = try { d.bondState } catch (_: SecurityException) { BluetoothDevice.BOND_NONE }
    DisposableEffect(Sys.btEnabled) {
        val r = object : BroadcastReceiver() {
            override fun onReceive(c: Context, i: Intent) {
                if (i.action == BluetoothDevice.ACTION_FOUND) {
                    val d = i.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE, BluetoothDevice::class.java) ?: return
                    if (found.none { it.address == d.address } && bond(d) != BluetoothDevice.BOND_BONDED) found += d
                } else { refresh(); found.removeAll { bond(it) == BluetoothDevice.BOND_BONDED } }
            }
        }
        ctx.registerReceiver(r, IntentFilter(BluetoothDevice.ACTION_FOUND).apply { addAction(BluetoothDevice.ACTION_BOND_STATE_CHANGED) }, Context.RECEIVER_EXPORTED)
        refresh()
        if (Sys.btEnabled) try { adapter?.startDiscovery() } catch (_: SecurityException) { allowed = false } else found.clear()
        onDispose {
            ctx.unregisterReceiver(r)
            try { adapter?.cancelDiscovery() } catch (_: SecurityException) { }
        }
    }
    Box {
        Screen("Bluetooth", back) {
            group {
                Toggle("Bluetooth", Sys.btEnabled, if (adapter == null) "This device has no Bluetooth radio" else null, onChange = { if (adapter != null) Sys.changeBluetooth(it) })
            }
            if (Sys.btEnabled) {
                item { Hint("Device name: ${SettingsData.deviceName}") }
                if (paired.isNotEmpty()) group("Paired devices") {
                    paired.forEach { d -> Item(name(d), if (name(d) == Sys.btDevice) "Connected" else "Paired", Icons.Headphones, c.accent, onClick = { unpair = d }) }
                }
                if (found.isNotEmpty()) group("Available devices") {
                    found.forEach { d -> Item(name(d), if (bond(d) == BluetoothDevice.BOND_BONDING) "Pairing…" else "Tap to pair",
                        Icons.Bluetooth, c.accent, onClick = { try { d.createBond() } catch (_: SecurityException) { allowed = false } }) }
                } else item { Hint("Searching for devices…") }
            }
        }
        unpair?.let { d ->
            Confirm("Forget ${name(d)}?", "You'll need to pair it again to use it with this phone.", "Forget", { unpair = null }) {
                tryOr(Unit) { d.javaClass.getMethod("removeBond").invoke(d) }
            }
        }
    }
}

// ---- Mobile network ------------------------------------------------------------------------

@Composable
private fun NetworkPage(back: () -> Unit) {
    Screen("Mobile network", back) {
        group {
            Item("Carrier", value = Sys.carrier.ifEmpty { "No SIM" }, icon = Icons.Cell, tint = Color(0xFF34B36B))
            if (Sys.simReady) Item("Network", value = Sys.cellType.ifEmpty { "No service" }, icon = Icons.Globe, tint = Color(0xFF3D7BFF))
        }
        group {
            Toggle("Mobile data", Sys.mobileData, "Use the mobile network when Wi-Fi isn't available", Icons.Data, Color(0xFF34B36B)) { Sys.changeMobileData(it) }
            Toggle("Airplane mode", Sys.airplane, "Turns off mobile, Wi-Fi and Bluetooth", Icons.Airplane, Color(0xFFF29B38)) { Sys.changeAirplane(it) }
        }
        group {
            Toggle("Personal hotspot", Sys.hotspot, "Share this phone's connection over Wi-Fi", Icons.Hotspot, Color(0xFF7A5CFF)) { Sys.changeHotspot(it) }
        }
    }
}

// ---- Personalisation -----------------------------------------------------------------------

@Composable
private fun WallpaperPreview(res: Int, name: String, modifier: Modifier) {
    val resources = LocalContext.current.resources
    val image by androidx.compose.runtime.produceState<androidx.compose.ui.graphics.ImageBitmap?>(null, res) {
        value = withContext(Dispatchers.IO) {
            android.graphics.BitmapFactory.decodeResource(resources, res,
                android.graphics.BitmapFactory.Options().apply { inSampleSize = 6 })?.asImageBitmap()
        }
    }
    image?.let { Image(it, name, modifier, contentScale = ContentScale.Crop) }
}

@Composable
private fun LookPage(back: () -> Unit) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val wall = Prefs.int("wallpaper", Apps.DEFAULT_WALLPAPER)
    val accent = Prefs.int("accent", 0)
    val scroll = androidx.compose.foundation.lazy.rememberLazyListState()
    val scope = androidx.compose.runtime.rememberCoroutineScope()
    Screen("Personalisation", back, state = scroll) {
        item {
            Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                listOf("Lock screen", "Home screen").forEachIndexed { index, name ->
                    Column(Modifier.weight(1f).clip(Squircle(24.dp)).background(c.surface).pressable {
                        if (index == 0) ctx.startActivity(Intent(ctx, com.nexiloop.nexios.lock.LockEditActivity::class.java))
                        else scope.launch { scroll.animateScrollToItem(4) }
                    }.padding(12.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                        Box(Modifier.size(100.dp, 186.dp).clip(Squircle(18.dp)).background(c.textDim)) {
                            Apps.wallpapers.getOrNull(if (index == 0) com.nexiloop.nexios.lock.LockStyle.wall else wall)?.let { WallpaperPreview(it.second, name, Modifier.fillMaxSize()) }
                            T(android.text.format.DateFormat.format(if (android.text.format.DateFormat.is24HourFormat(ctx)) "HH:mm" else "h:mm", Sys.now).toString(),
                                if (index == 0) Nexi.type.display.copy(fontFamily = com.nexiloop.nexios.ui.Arc, fontSize = 40.sp)
                                else Nexi.type.headline, Color.White, Modifier.align(Alignment.TopCenter).padding(top = 20.dp), maxLines = 1)
                            if (index == 1) Row(Modifier.align(Alignment.BottomCenter).padding(bottom = 10.dp),
                                horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                                Apps.dock.take(4).mapNotNull(Apps::byKey).forEach { app ->
                                    Images.app(app.pkg, app.component.className)?.let { Image(it, null, Modifier.size(16.dp)) }
                                }
                            }
                        }
                        T(name, Nexi.type.label, modifier = Modifier.padding(top = 10.dp))
                    }
                }
            }
            Label("Home screen wallpaper")
            Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                Apps.wallpapers.indices.sortedByDescending { it >= 5 }.forEach { i ->
                    val (name, res) = Apps.wallpapers[i]
                    Column(Modifier.width(82.dp).pressable { Apps.applyWallpaper(i) }, horizontalAlignment = Alignment.CenterHorizontally) {
                        Box(Modifier.fillMaxWidth().height(128.dp).clip(RoundedCornerShape(18.dp)).background(if (i == wall) c.accent else c.surface).padding(3.dp)) {
                            WallpaperPreview(res, name, Modifier.fillMaxSize().clip(RoundedCornerShape(15.dp)))
                        }
                        T(name, Nexi.type.caption, if (i == wall) c.text else c.textDim, Modifier.padding(top = 6.dp))
                    }
                }
            }
            Hint("Any photo can be a wallpaper: open it in Photos and choose Wallpaper. Lock screen photos are in the lock screen editor.")
        }
        group("Glass") {
            val glass = com.nexiloop.nexios.ui.GlassStyle.on
            Toggle("Use glass", glass, "Off gives solid panels and buttons everywhere") { Prefs.set("glass", it) }
            if (glass) {
                Row(Modifier.padding(horizontal = 16.dp, vertical = 8.dp).fillMaxWidth().height(116.dp).clip(Squircle(22.dp)), verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.fillMaxSize(), Alignment.Center) {
                        run { WallpaperPreview(Apps.wallpapers.getOrNull(wall)?.second ?: com.nexiloop.nexios.R.drawable.wall_drift, "", Modifier.fillMaxSize()) }
                        Row(Modifier.liquid(24.dp).padding(horizontal = 22.dp, vertical = 14.dp), Arrangement.spacedBy(12.dp), Alignment.CenterVertically) {
                            Icon(Icons.Sun, Color.White, 22.dp)
                            T("How panels look", Nexi.type.headline, Color.White)
                        }
                    }
                }
                Segments(com.nexiloop.nexios.ui.GlassStyle.names, com.nexiloop.nexios.ui.GlassStyle.style) { Prefs.set("glass_style", it) }
                Slide(Icons.Contrast, "Tint: clear to solid", com.nexiloop.nexios.ui.GlassStyle.tint / 100f) { Prefs.set("glass_tint", (it * 100).toInt()) }
            }
        }
        group("Home screen") {
            Segments(listOf("4 columns", "5 columns"), Prefs.int("columns", 4) - 4) { Prefs.set("columns", it + 4) }
            Segments(listOf("Soft", "Circle", "Square"), Prefs.int("icon_shape", 0)) { Prefs.set("icon_shape", it) }
            Slide(Icons.Apps, "Icon size", (Prefs.int("icon_size", 58) - 46) / 18f) {
                Prefs.set("icon_size", 46 + (it * 18 + .5f).toInt())
            }
        }
        group("Accent colour") {
            Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp), horizontalArrangement = Arrangement.SpaceBetween) {
                AccentPresets.forEachIndexed { i, col ->
                    Box(
                        Modifier.size(44.dp).clip(CircleShape).then(if (i == accent) Modifier.border(2.5.dp, c.text, CircleShape) else Modifier).padding(5.dp)
                            .clip(CircleShape).background(col).pressable(scaleTo = 0.85f, haptic = true) { Prefs.set("accent", i) },
                        contentAlignment = Alignment.Center,
                    ) { if (i == accent) Icon(Icons.Check, Color.White, 16.dp) }
                }
            }
        }
        group("Theme") {
            Segments(listOf("Light", "Dark"), if (Sys.darkMode) 1 else 0) { Sys.changeDarkMode(it == 1) }
        }
    }
}

// ---- Display -------------------------------------------------------------------------------

private val timeouts = listOf(15_000 to "15 seconds", 30_000 to "30 seconds", 60_000 to "1 minute", 120_000 to "2 minutes", 300_000 to "5 minutes", 600_000 to "10 minutes", 1_800_000 to "30 minutes", Int.MAX_VALUE to "Never")
private val fontScales = listOf(0.85f to "Small", 1f to "Default", 1.15f to "Large", 1.3f to "Largest")

@Composable
private fun DisplayPage(back: () -> Unit) {
    var timeout by remember { mutableIntStateOf(SettingsData.system(Settings.System.SCREEN_OFF_TIMEOUT, 60_000)) }
    var scale by remember { mutableFloatStateOf(SettingsData.fontScale) }
    var picking by remember { mutableStateOf(false) }
    Box {
        Screen("Display", back) {
            group("Brightness") {
                Slide(Icons.Sun, "Level", Sys.brightness) { Sys.changeBrightness(it) }
                Toggle("Adaptive brightness", Sys.autoBrightness, "Adjusts to the light around you") { Sys.changeAutoBrightness(it) }
            }
            group("Theme") { Segments(listOf("Light", "Dark"), if (Sys.darkMode) 1 else 0) { Sys.changeDarkMode(it == 1) } }
            group("Text weight") {
                Segments(listOf("Light", "Regular", "Bold"), Prefs.int("text_weight", 1)) { Prefs.set("text_weight", it) }
            }
            group("Text size") {
                Segments(fontScales.map { it.second }, fontScales.indexOfFirst { kotlin.math.abs(it.first - scale) < 0.05f }) {
                    scale = fontScales[it].first; SettingsData.fontScale = scale
                }
            }
            group {
                Item("Sleep", "Screen turns off after this long without use", value = timeouts.firstOrNull { it.first == timeout }?.second ?: "${timeout / 1000} s", onClick = { picking = true })
                Toggle("Auto-rotate", Sys.autoRotate, "Turn the screen with the phone") { Sys.changeAutoRotate(it) }
            }
        }
        if (picking) Choice("Sleep", timeouts.map { it.second }, timeouts.indexOfFirst { it.first == timeout }, { picking = false }) {
            timeout = timeouts[it].first; SettingsData.setSystem(Settings.System.SCREEN_OFF_TIMEOUT, timeout)
        }
    }
}

// ---- Sound ---------------------------------------------------------------------------------

@Composable
private fun SoundPage(back: () -> Unit) {
    val ctx = LocalContext.current
    val audio = remember { ctx.getSystemService(AudioManager::class.java) }
    val streams = listOf(
        Triple(AudioManager.STREAM_MUSIC, "Media", Icons.Music),
        Triple(AudioManager.STREAM_RING, "Ringtone", Icons.Phone),
        Triple(AudioManager.STREAM_NOTIFICATION, "Notifications", Icons.Bell),
        Triple(AudioManager.STREAM_ALARM, "Alarms", Icons.Alarm),
    )
    val levels = remember { mutableStateMapOf<Int, Float>() }
    fun read() = streams.forEach { (s, _, _) -> levels[s] = audio.getStreamVolume(s).toFloat() / audio.getStreamMaxVolume(s).coerceAtLeast(1) }
    DisposableEffect(Unit) {
        val r = object : BroadcastReceiver() { override fun onReceive(c: Context, i: Intent) = read() }
        ctx.registerReceiver(r, IntentFilter("android.media.VOLUME_CHANGED_ACTION").apply { addAction(AudioManager.RINGER_MODE_CHANGED_ACTION) }, Context.RECEIVER_EXPORTED)
        read()
        onDispose { ctx.unregisterReceiver(r) }
    }
    var touchSounds by remember { mutableStateOf(SettingsData.system(Settings.System.SOUND_EFFECTS_ENABLED, 1) == 1) }
    var haptics by remember { mutableStateOf(SettingsData.system(Settings.System.HAPTIC_FEEDBACK_ENABLED, 1) == 1) }
    val modes = listOf(AudioManager.RINGER_MODE_NORMAL, AudioManager.RINGER_MODE_VIBRATE, AudioManager.RINGER_MODE_SILENT)
    Screen("Sound and vibration", back) {
        group("Mode") {
            Segments(listOf("Ring", "Vibrate", "Silent"), modes.indexOf(Sys.ringer)) { i -> tryOr(Unit) { audio.ringerMode = modes[i] } }
        }
        group("Volume") {
            streams.forEach { (s, label, icon) ->
                Slide(icon, label, levels[s] ?: 0f) { v ->
                    levels[s] = v
                    tryOr(Unit) { audio.setStreamVolume(s, Math.round(v * audio.getStreamMaxVolume(s)), 0) }
                }
            }
        }
        group {
            Toggle("Do Not Disturb", Sys.dnd, "Silences calls and notifications", Icons.Moon, Color(0xFF7A5CFF)) { Sys.changeDnd(it) }
        }
        group("Feedback") {
            Toggle("Touch sounds", touchSounds) { touchSounds = it; SettingsData.setSystem(Settings.System.SOUND_EFFECTS_ENABLED, if (it) 1 else 0) }
            Toggle("Vibrate on touch", haptics) { haptics = it; SettingsData.setSystem(Settings.System.HAPTIC_FEEDBACK_ENABLED, if (it) 1 else 0) }
        }
    }
}

// ---- Notifications -------------------------------------------------------------------------

@Composable
private fun NotificationsPage(back: () -> Unit) {
    var apps by remember { mutableStateOf(emptyList<SettingsData.AppRow>()) }
    val states = remember { mutableStateMapOf<String, Boolean>() }
    var onLock by remember { mutableStateOf(SettingsData.secure("lock_screen_show_notifications", 1) == 1) }
    var private by remember { mutableStateOf(SettingsData.secure("lock_screen_allow_private_notifications", 1) == 1) }
    LaunchedEffect(Unit) {
        val list = withContext(Dispatchers.IO) { SettingsData.apps(false).map { it to SettingsData.notificationsOn(it.pkg, it.uid) } }
        list.forEach { states[it.first.pkg] = it.second }
        apps = list.map { it.first }
    }
    Screen("Notifications & island", back) {
        group("Nexi Dynamic") {
            Toggle("Camera dot", Prefs.bool("lens", true), "On phones without a cutout. Live activities still appear when off.") { Prefs.set("lens", it) }
        }
        group("Lock screen") {
            Toggle("Show on lock screen", onLock) { onLock = it; SettingsData.setSecure("lock_screen_show_notifications", if (it) 1 else 0) }
            if (onLock) Toggle("Show content", private, "Off hides message text until you unlock") { private = it; SettingsData.setSecure("lock_screen_allow_private_notifications", if (it) 1 else 0) }
        }
        item { Label("Apps") }
        items(apps, key = { it.pkg }) { a ->
            Box(Modifier.padding(bottom = 6.dp)) {
                Group {
                    Item(a.label, image = Images.app(a.pkg), trailing = {
                        com.nexiloop.nexios.ui.NexiSwitch(states[a.pkg] ?: true, { on -> if (SettingsData.setNotifications(a.pkg, a.uid, on)) states[a.pkg] = on })
                    })
                }
            }
        }
    }
}

// ---- Apps ----------------------------------------------------------------------------------

@Composable
private fun AppListPage(back: () -> Unit, go: (Page) -> Unit) {
    val c = Nexi.colors
    var system by remember { mutableStateOf(false) }
    var apps by remember { mutableStateOf(emptyList<SettingsData.AppRow>()) }
    LaunchedEffect(system) { apps = withContext(Dispatchers.IO) { SettingsData.apps(system) } }
    Screen("Apps", back) {
        item { Segments(listOf("Your apps", "All"), if (system) 1 else 0) { system = it == 1 } }
        item { T("${apps.size} apps", Nexi.type.label, c.textDim, Modifier.padding(start = 10.dp, top = 10.dp, bottom = 8.dp)) }
        items(apps, key = { it.pkg }) { a ->
            Box(Modifier.padding(bottom = 6.dp)) {
                Group { Item(a.label, a.pkg, image = Images.app(a.pkg), chevron = true, onClick = { go(Page.App(a.pkg)) }) }
            }
        }
    }
}

@Composable
private fun AppPage(pkg: String, back: () -> Unit, go: (Page) -> Unit) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val info = remember(pkg) { SettingsData.info(pkg) }
    val ai = info?.applicationInfo
    if (info == null || ai == null) { LaunchedEffect(Unit) { back() }; return }
    val label = remember(pkg) { ai.loadLabel(ctx.packageManager).toString() }
    val isSystem = ai.flags and android.content.pm.ApplicationInfo.FLAG_SYSTEM != 0
    val self = pkg == ctx.packageName
    var sizes by remember { mutableStateOf<SettingsData.Sizes?>(null) }
    var notif by remember { mutableStateOf(SettingsData.notificationsOn(pkg, ai.uid)) }
    var stop by remember { mutableStateOf(false) }
    var tick by remember { mutableIntStateOf(0) }
    LaunchedEffect(pkg, tick) { sizes = withContext(Dispatchers.IO) { SettingsData.sizes(pkg) } }
    fun fmt(b: Long) = Formatter.formatShortFileSize(ctx, b)
    Box {
        Screen("", back) {
            item {
                Column(Modifier.fillMaxWidth(), horizontalAlignment = Alignment.CenterHorizontally) {
                    Images.app(pkg)?.let { Image(it, null, Modifier.size(84.dp)) }
                    T(label, Nexi.type.title, modifier = Modifier.padding(top = 12.dp))
                    T("Version ${info.versionName ?: "unknown"}", Nexi.type.label, c.textDim, Modifier.padding(top = 4.dp))
                    Row(Modifier.padding(top = 18.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        if (ctx.packageManager.getLaunchIntentForPackage(pkg) != null) PillButton("Open", c.accent, c.onAccent, Modifier.weight(1f)) { SettingsData.launch(pkg) }
                        if (!self) PillButton("Force stop", c.surface, c.text, Modifier.weight(1f)) { stop = true }
                        if (!isSystem) PillButton("Uninstall", c.surface, c.danger, Modifier.weight(1f)) { SettingsData.uninstall(pkg); back() }
                    }
                }
            }
            group("Storage") {
                val s = sizes
                Item("App", value = s?.let { fmt(it.app) } ?: "…")
                Item("Data", value = s?.let { fmt(it.data) } ?: "…")
                Item("Cache", value = s?.let { fmt(it.cache) } ?: "…")
                if (s != null && s.cache > 0) Item("Clear cache", onClick = { SettingsData.clearCache(pkg); tick++ })
            }
            group("Notifications") {
                Toggle("Allow notifications", notif) { on -> if (SettingsData.setNotifications(pkg, ai.uid, on)) notif = on }
            }
            val asked = SettingsData.groups.mapIndexedNotNull { i, g -> SettingsData.requested(info, g).takeIf { it.isNotEmpty() }?.let { Triple(i, g, it) } }
                .filter { it.second.name != "Notifications" }
            if (asked.isNotEmpty()) item {
                Label("Permissions")
                Group {
                    asked.forEach { (_, g, perms) ->
                        var on by remember(g.name) { mutableStateOf(SettingsData.granted(pkg, perms)) }
                        if (self) Item(g.name, value = if (on) "Allowed" else "Not allowed")
                        else Toggle(g.name, on) { on = SettingsData.setGranted(pkg, perms, it) }
                    }
                }
                if (isSystem && !self) Hint("Some permissions of built-in apps are fixed by the system and can't be changed.")
            }
            item { Hint(pkg) }
        }
        if (stop) Confirm("Force stop $label?", "The app closes immediately and may lose unsaved work.", "Force stop", { stop = false }) { SettingsData.forceStop(pkg) }
    }
}

// ---- Privacy -------------------------------------------------------------------------------

private val groupIcons = listOf(Icons.Camera, Icons.Mic, Icons.Location, Icons.User, Icons.Image, Icons.Music, Icons.Phone, Icons.Message, Icons.Calendar, Icons.Bluetooth, Icons.Bell)

@Composable
private fun PrivacyPage(back: () -> Unit, go: (Page) -> Unit) {
    var counts by remember { mutableStateOf(emptyList<Pair<Int, Int>>()) }
    LaunchedEffect(Unit) {
        counts = withContext(Dispatchers.IO) { SettingsData.groups.map { g -> SettingsData.holders(g).let { h -> h.count { it.second } to h.size } } }
    }
    var history by remember { mutableStateOf<List<Privacy.Access>?>(null) }
    val using = Privacy.Sensor.entries.associateWith { Privacy.active[it].orEmpty() }
    LaunchedEffect(using) { history = withContext(Dispatchers.IO) { Privacy.history() } }
    var clip by remember { mutableStateOf(SettingsData.secure("clipboard_show_access_notifications", 1) == 1) }
    val ctx = LocalContext.current
    Screen("Privacy", back) {
        group("Nexi AI") {
            Toggle("Use Nexi AI", com.nexiloop.nexios.apps.ai.Ai.on, if (com.nexiloop.nexios.apps.ai.Ai.on) "Asks before it acts. Uses the provider you chose" else "Off everywhere. Nothing is sent to any provider", Icons.Sparkle, Color(0xFF6C63FF)) {
                com.nexiloop.nexios.apps.ai.Ai.enable(ctx, it)
            }
        }
        group("Access for all apps") {
            Toggle("Camera", !Privacy.cameraBlocked, if (Privacy.cameraBlocked) "Off: no app can open the camera" else "Apps with permission can use it", Icons.Camera, Color(0xFF34B36B)) { Privacy.block(Privacy.Sensor.Camera, !it) }
            Toggle("Microphone", !Privacy.micBlocked, if (Privacy.micBlocked) "Off: apps hear silence" else "Apps with permission can use it", Icons.Mic, Color(0xFFFF9F2E)) { Privacy.block(Privacy.Sensor.Mic, !it) }
            Toggle("Location", Sys.locationOn, "Lets apps with permission find this phone's position", Icons.Location, Color(0xFF3D7BFF)) { Sys.changeLocation(it) }
        }
        group("Used in the last 24 hours") {
            val h = history
            when {
                h == null -> Item("Loading…")
                h.isEmpty() -> Item("No app used the camera, microphone or location")
                else -> h.take(12).forEach { a ->
                    val label = remember(a.pkg) { SettingsData.label(a.pkg) }
                    Item(
                        label, a.sensor.label + "  ·  " + if (a.running) "using it now" else android.text.format.DateUtils.getRelativeTimeSpanString(a.time).toString(),
                        image = Images.app(a.pkg), trailing = { if (a.running) Dot(Color(0xFF34D17A)) },
                    )
                }
            }
        }
        group {
            Toggle("Show when an app reads the clipboard", clip, "A short message appears each time", Icons.Copy, Color(0xFF7A5CFF)) {
                clip = it; SettingsData.setSecure("clipboard_show_access_notifications", if (it) 1 else 0)
            }
        }
        group("Permissions") {
            SettingsData.groups.forEachIndexed { i, g ->
                val n = counts.getOrNull(i)
                Item(g.name, n?.let { "${it.first} of ${it.second} apps allowed" }, groupIcons[i], Color(0xFF3D7BFF), chevron = true, onClick = { go(Page.Permission(i)) })
            }
        }
    }
}

@Composable
private fun PermissionPage(g: SettingsData.PermGroup, back: () -> Unit) {
    var rows by remember { mutableStateOf<List<Pair<SettingsData.AppRow, Boolean>>?>(null) }
    val states = remember { mutableStateMapOf<String, Boolean>() }
    LaunchedEffect(g) {
        val h = withContext(Dispatchers.IO) { SettingsData.holders(g) }
        h.forEach { states[it.first.pkg] = it.second }
        rows = h
    }
    Screen(g.name, back) {
        val list = rows
        if (list == null) item { Hint("Loading…") }
        else if (list.isEmpty()) item { Hint("No app has asked for this.") }
        else listOf(false to "Your apps", true to "Built-in").forEach { (sys, label) ->
            val part = list.filter { it.first.system == sys }
            if (part.isNotEmpty()) {
                item { Label(label) }
                items(part, key = { it.first.pkg }) { (a, _) ->
                    Box(Modifier.padding(bottom = 6.dp)) {
                        Group {
                            Item(a.label, image = Images.app(a.pkg), trailing = {
                                com.nexiloop.nexios.ui.NexiSwitch(states[a.pkg] ?: false, { on ->
                                    val perms = SettingsData.info(a.pkg)?.let { SettingsData.requested(it, g) } ?: emptyList()
                                    states[a.pkg] = SettingsData.setGranted(a.pkg, perms, on)
                                })
                            })
                        }
                    }
                }
            }
        }
    }
}

// ---- Battery, storage ----------------------------------------------------------------------

@Composable
private fun BatteryPage(back: () -> Unit) {
    val c = Nexi.colors
    val rows = remember(Sys.batteryLevel, Sys.charging) { SettingsData.battery() }
    Screen("Battery", back) {
        item {
            Group {
                Column(Modifier.padding(horizontal = 18.dp, vertical = 14.dp)) {
                    Row(verticalAlignment = Alignment.Bottom) {
                        T("${Sys.batteryLevel}", Nexi.type.display.copy(fontSize = androidx.compose.ui.unit.TextUnit(52f, androidx.compose.ui.unit.TextUnitType.Sp), lineHeight = androidx.compose.ui.unit.TextUnit(56f, androidx.compose.ui.unit.TextUnitType.Sp)))
                        T("%", Nexi.type.title, c.textDim, Modifier.padding(start = 4.dp, bottom = 8.dp))
                        Spacer(Modifier.weight(1f))
                        T(if (Sys.charging) "Charging" else "On battery", Nexi.type.label, if (Sys.charging) c.good else c.textDim, Modifier.padding(bottom = 10.dp))
                    }
                    Box(Modifier.padding(top = 10.dp).fillMaxWidth().height(14.dp).clip(CircleShape).background(c.surfaceHigh)) {
                        Box(Modifier.fillMaxWidth(Sys.batteryLevel / 100f).height(14.dp).clip(CircleShape).background(if (Sys.batteryLevel <= 15 && !Sys.charging) c.danger else c.good))
                    }
                }
            }
        }
        group {
            Toggle("Power saving", Sys.powerSave, if (Sys.charging) "Available when the phone isn't charging" else "Limits background activity and effects", Icons.Leaf, Color(0xFF34B36B)) { if (!Sys.charging) Sys.changePowerSave(it) }
        }
        group("Details") { rows.forEach { (k, v) -> Item(k, value = v) } }
    }
}

@Composable
private fun StoragePage(back: () -> Unit) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    var s by remember { mutableStateOf<SettingsData.Storage?>(null) }
    LaunchedEffect(Unit) { s = withContext(Dispatchers.IO) { SettingsData.storage() } }
    fun fmt(b: Long) = Formatter.formatShortFileSize(ctx, b)
    Screen("Storage", back) {
        val st = s
        if (st == null) item { Hint("Measuring…") } else {
            val parts = listOf(
                Triple("Apps", st.apps, Color(0xFF3D7BFF)), Triple("Photos", st.images, Color(0xFF00B8A9)), Triple("Videos", st.video, Color(0xFF7A5CFF)),
                Triple("Audio", st.audio, Color(0xFFFF4F8B)), Triple("System and other", st.other, Color(0xFF8A8F9C)),
            )
            item {
                Group {
                    Column(Modifier.padding(horizontal = 18.dp, vertical = 14.dp)) {
                        T(fmt(st.used), Nexi.type.display)
                        T("used of ${fmt(st.total)}, ${fmt(st.free)} free", Nexi.type.label, c.textDim, Modifier.padding(top = 2.dp))
                        Row(Modifier.padding(top = 14.dp).fillMaxWidth().height(14.dp).clip(CircleShape).background(c.surfaceHigh)) {
                            parts.forEach { (_, bytes, col) ->
                                val w = bytes.toFloat() / st.total.coerceAtLeast(1)
                                if (w > 0.002f) Box(Modifier.weight(w).height(14.dp).background(col))
                            }
                            Spacer(Modifier.weight((st.free.toFloat() / st.total.coerceAtLeast(1)).coerceAtLeast(0.001f)))
                        }
                    }
                }
            }
            group {
                parts.forEach { (name, bytes, col) -> Item(name, value = fmt(bytes), trailing = { Dot(col) }) }
            }
            group {
                Item("Open Files", "Browse and clean up what's on this phone", Icons.Folder, Color(0xFF3D7BFF), chevron = true, onClick = {
                    tryOr(Unit) { ctx.startActivity(Intent().setClassName(ctx, "com.nexiloop.nexios.apps.files.FilesActivity")) }
                })
            }
        }
    }
}

// ---- Security, time, about -----------------------------------------------------------------

@Composable
private fun SecurityPage(back: () -> Unit) {
    val ctx = LocalContext.current
    val secure = remember { ctx.getSystemService(android.app.KeyguardManager::class.java).isDeviceSecure }
    var onLock by remember { mutableStateOf(SettingsData.secure("lock_screen_show_notifications", 1) == 1) }
    Screen("Lock screen and security", back) {
        group("Screen lock") {
            Item("Screen lock", if (secure) "PIN, pattern or password is set" else "Swipe only, no protection", Icons.Lock, Color(0xFF34B36B), chevron = true, onClick = { SettingsData.stock("android.app.action.SET_NEW_PASSWORD") })
            Item("Fingerprint and face", "Opens Android's enrolment", Icons.Shield, Color(0xFF3D7BFF), chevron = true, onClick = { SettingsData.stock(Settings.ACTION_SECURITY_SETTINGS) })
        }
        item { Hint("Choosing a PIN and enrolling biometrics use Android's own secure screens.") }
        group("Lock screen") {
            Item("Edit lock screen", "Clock, colour, shortcuts, notifications", Icons.Edit, Color(0xFF7A5CFF), chevron = true, onClick = {
                ctx.startActivity(android.content.Intent(ctx, com.nexiloop.nexios.lock.LockEditActivity::class.java))
            })
            Toggle("Notifications on lock screen", onLock) { onLock = it; SettingsData.setSecure("lock_screen_show_notifications", if (it) 1 else 0) }
        }
    }
}

@Composable
private fun TimePage(back: () -> Unit) {
    var auto by remember { mutableStateOf(SettingsData.global(Settings.Global.AUTO_TIME, 1) == 1) }
    var autoZone by remember { mutableStateOf(SettingsData.global(Settings.Global.AUTO_TIME_ZONE, 1) == 1) }
    var h24 by remember { mutableStateOf(SettingsData.use24h) }
    val zone = java.util.TimeZone.getDefault()
    Screen("Date and time", back) {
        group {
            Item("Now", value = android.text.format.DateFormat.format(if (h24) "EEE d MMM, HH:mm" else "EEE d MMM, h:mm a", Sys.now).toString())
            Item("Time zone", value = "${zone.id} (${zone.getDisplayName(zone.inDaylightTime(java.util.Date()), java.util.TimeZone.SHORT)})")
        }
        group {
            Toggle("Set time automatically", auto, "Uses the network's time") { auto = it; SettingsData.setGlobal(Settings.Global.AUTO_TIME, if (it) 1 else 0) }
            Toggle("Set time zone automatically", autoZone) { autoZone = it; SettingsData.setGlobal(Settings.Global.AUTO_TIME_ZONE, if (it) 1 else 0) }
            Toggle("24-hour clock", h24) { h24 = it; SettingsData.use24h = it }
        }
        if (!auto || !autoZone) group {
            Item("Set date, time and zone", "Opens Android's picker", chevron = true, onClick = { SettingsData.stock(Settings.ACTION_DATE_SETTINGS) })
        }
    }
}

@Composable
private fun AboutPage(back: () -> Unit) {
    val c = Nexi.colors
    var name by remember { mutableStateOf(SettingsData.deviceName) }
    var editing by remember { mutableStateOf(false) }
    val rows = remember { SettingsData.about() }
    Box {
        Screen("About phone", back) {
            group { Item("Device name", value = name, chevron = true, onClick = { editing = true }) }
            group { rows.forEach { (k, v) -> Item(k, value = v) } }
            group {
                Item("Advanced Android settings", "Languages, accounts, developer options", chevron = true, onClick = { SettingsData.stock(Settings.ACTION_SETTINGS) })
            }
        }
        if (editing) {
            var draft by remember { mutableStateOf(name) }
            Sheet({ editing = false }) {
                T("Device name", Nexi.type.title, modifier = Modifier.padding(start = 4.dp, bottom = 12.dp))
                Field(draft, { draft = it.take(32) }, "Name")
                Row(Modifier.padding(top = 16.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    PillButton("Cancel", c.surface, c.text, Modifier.weight(1f)) { editing = false }
                    PillButton("Save", c.accent, c.onAccent, Modifier.weight(1f)) {
                        if (draft.isNotBlank()) { name = draft.trim(); SettingsData.deviceName = name }
                        editing = false
                    }
                }
            }
        }
    }
}

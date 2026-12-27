package com.nexiloop.nexios.lock

import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.unit.sp
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.foundation.layout.offset
import com.nexiloop.nexios.ui.liquid
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.Prefs
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable

/** Lock-screen editor: a live preview over the wallpaper with the choices in a tray underneath. */
class LockEditActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        setContent { NexiTheme(dark = true) { androidx.compose.runtime.CompositionLocalProvider(com.nexiloop.nexios.ui.LocalWall provides LockStyle.shown()) { Editor(::finish) } } }
    }
}

private val tabs = listOf(Icons.Clock to "Clock", Icons.Image to "Photo", Icons.Layers to "Effects", Icons.Grid to "Widgets", Icons.Torch to "Buttons", Icons.Bell to "Alerts")

/** Every setting the editor can change, so Cancel can put them back. */
private val keys = listOf("lock_clock" to 0, "lock_color" to 1, "lock_info" to 3, "lock_motion" to 1, "lock_width" to 50, "lock_height" to 40, "lock_x" to 0, "lock_y" to 0,
    "lock_notifs" to 0, "lock_left" to 1, "lock_right" to 2, "lock_wallpaper" to com.nexiloop.nexios.home.Apps.LOCK_WALLPAPER)

@Composable
private fun Editor(onDone: () -> Unit) {
    val c = Nexi.colors
    var tab by remember { mutableIntStateOf(0) }
    val before = remember { keys.map { (k, d) -> Prefs.int(k, d) } to listOf("lock_glass", "depth").map { Prefs.bool(it, true) } }
    fun cancel() {
        keys.forEachIndexed { i, (k, _) -> Prefs.set(k, before.first[i]) }
        listOf("lock_glass", "depth").forEachIndexed { i, k -> Prefs.set(k, before.second[i]) }
        onDone()
    }
    LockWall()
    Column(Modifier.fillMaxSize().statusBarsPadding().navigationBarsPadding()) {
        Box(Modifier.fillMaxWidth().padding(horizontal = 18.dp, vertical = 8.dp), Alignment.Center) {
            T("Lock screen", Nexi.type.headline, LockStyle.ink)
            Box(Modifier.align(Alignment.CenterStart).height(38.dp).liquid(19.dp).pressable(onClick = ::cancel).padding(horizontal = 16.dp), Alignment.Center) { T("Cancel", Nexi.type.label.copy(fontSize = 15.sp), Color.White) }
            Box(Modifier.align(Alignment.CenterEnd).height(38.dp).clip(CircleShape).background(Color.White).pressable(onClick = onDone).padding(horizontal = 18.dp), Alignment.Center) { T("Done", Nexi.type.label.copy(fontSize = 15.sp, fontWeight = androidx.compose.ui.text.font.FontWeight(640)), Color.Black) }
        }
        Box(Modifier.weight(1f).fillMaxWidth(), Alignment.TopCenter) {
            val density = androidx.compose.ui.platform.LocalDensity.current.density
            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                LockClock(
                    Modifier.padding(top = 12.dp, start = 12.dp, end = 12.dp).border(1.5.dp, LockStyle.ink.copy(alpha = if (tab == 0) .8f else 0f), RoundedCornerShape(24.dp)).padding(vertical = 10.dp).pointerInput(Unit) {
                        var x = 0f
                        var y = 0f
                        detectDragGestures(onDragStart = { x = LockStyle.x.toFloat(); y = LockStyle.y.toFloat() }) { ch, d ->
                            ch.consume()
                            x += d.x / density
                            y += d.y / density
                            // Near the middle it snaps back to centre.
                            Prefs.set("lock_x", if (kotlin.math.abs(x) < 10) 0 else x.toInt().coerceIn(-120, 120))
                            Prefs.set("lock_y", y.toInt().coerceIn(-10, 300))
                        }
                    },
                    preview = true,
                )
                if (tab == 3 && LockStyle.info != 0) LockInfo(Modifier.padding(top = 14.dp).offset(y = LockStyle.y.coerceAtLeast(0).dp))
            }
            if (tab == 5 && LockStyle.notif != 2 && androidx.compose.ui.platform.LocalConfiguration.current.screenHeightDp > 740) {
                Row(
                    Modifier.align(Alignment.BottomCenter).padding(bottom = 96.dp, start = 20.dp, end = 20.dp).fillMaxWidth().then(
                        if (LockStyle.notif == 0) Modifier.liquid(24.dp).padding(16.dp) else Modifier,
                    ),
                    horizontalArrangement = if (LockStyle.notif == 0) Arrangement.Start else Arrangement.Center,
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    if (LockStyle.notif == 0) {
                        Box(Modifier.size(36.dp).clip(CircleShape).background(Color.White.copy(alpha = 0.22f)), Alignment.Center) { Icon(Icons.Bell, Color.White, 18.dp) }
                        Column(Modifier.padding(start = 12.dp)) {
                            T("Notifications show here", Nexi.type.label, Color.White)
                            T("As full cards", Nexi.type.caption, Color.White.copy(alpha = 0.7f))
                        }
                    } else repeat(3) {
                        Box(Modifier.padding(horizontal = 5.dp).size(30.dp).clip(CircleShape).background(Color.White.copy(alpha = 0.2f)), Alignment.Center) { Icon(Icons.Bell, Color.White, 15.dp) }
                    }
                }
            }
            if (tab == 4) LockShortcuts(Modifier.align(Alignment.BottomCenter).padding(bottom = 18.dp)) {}
        }
        Column(Modifier.align(Alignment.CenterHorizontally).widthIn(max = 620.dp).padding(horizontal = 12.dp).padding(bottom = 10.dp).fillMaxWidth().liquid(38.dp).background(Color.Black.copy(alpha = .42f)).padding(top = 18.dp, bottom = 8.dp)) {
            T(tabs[tab].second, Nexi.type.title.copy(fontSize = 19.sp), Color.White, Modifier.padding(start = 22.dp, bottom = 13.dp))
            when (tab) {
                0 -> {
                    Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp), horizontalArrangement = Arrangement.spacedBy(9.dp)) {
                        LockStyle.clocks.forEachIndexed { i, name ->
                            Column(Modifier.weight(1f).pressable { Prefs.set("lock_clock", i) }, horizontalAlignment = Alignment.CenterHorizontally) {
                                Box(Modifier.fillMaxWidth().height(66.dp).clip(RoundedCornerShape(19.dp)).background(Color(0x24FFFFFF)).border(2.dp, if (i == LockStyle.clock) Color.White else Color.Transparent, RoundedCornerShape(19.dp)), Alignment.Center) {
                                    val (w, h) = when (i) { 0 -> 44 to 42; 1 -> 30 to 42; 2 -> 40 to 17; else -> 44 to 22 }
                                    ClockFace("09:41", i, Color.White, false, 0, 0, false, Modifier.size(w.dp, h.dp))
                                }
                                T(name, Nexi.type.caption.copy(fontSize = 12.sp), Color.White, Modifier.padding(top = 6.dp))
                            }
                        }
                    }
                    Row(Modifier.fillMaxWidth().padding(horizontal = 20.dp, vertical = 13.dp), horizontalArrangement = Arrangement.SpaceBetween) {
                        LockStyle.colors.forEachIndexed { i, col ->
                            Box(Modifier.size(34.dp).clip(CircleShape).border(2.dp, if (i == LockStyle.color) Color.White else Color.Transparent, CircleShape).padding(4.dp).clip(CircleShape).background(col)
                                .border(1.dp, Color.White.copy(alpha = .3f), CircleShape).pressable(scaleTo = .9f) { Prefs.set("lock_color", i) })
                        }
                    }
                    Row(Modifier.padding(horizontal = 10.dp)) {
                        Box(Modifier.weight(1f)) { com.nexiloop.nexios.apps.settings.Slide(Icons.Text, "Width", LockStyle.width) { Prefs.set("lock_width", (it * 100).toInt()) } }
                        Box(Modifier.weight(1f)) { com.nexiloop.nexios.apps.settings.Slide(Icons.Text, "Height", LockStyle.height) { Prefs.set("lock_height", (it * 100).toInt()) } }
                    }
                }
                1 -> Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = 18.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    val walls = com.nexiloop.nexios.home.Apps.wallpapers
                    listOf(6, 8, 7).plus(walls.indices.filter { it < 6 }).forEach { i ->
                        Column(Modifier.width(74.dp).pressable { com.nexiloop.nexios.home.Apps.applyLockWallpaper(i) }, horizontalAlignment = Alignment.CenterHorizontally) {
                            Box(Modifier.fillMaxWidth().height(118.dp).clip(RoundedCornerShape(18.dp)).background(if (i == LockStyle.wall) Color.White else Color.Transparent).padding(2.5.dp)) {
                                androidx.compose.foundation.Image(androidx.compose.ui.res.painterResource(walls[i].second), walls[i].first, Modifier.fillMaxSize().clip(RoundedCornerShape(16.dp)), contentScale = androidx.compose.ui.layout.ContentScale.Crop)
                            }
                            T(walls[i].first, Nexi.type.caption, Color.White, Modifier.padding(top = 6.dp), maxLines = 1)
                        }
                    }
                }
                2 -> Column {
                    Options(LockStyle.motions, LockStyle.motion) { Prefs.set("lock_motion", it) }
                    Effect("Glass clock", "Bends the photo behind it", Prefs.bool("lock_glass", true)) { Prefs.set("lock_glass", it) }
                    if (LockStyle.depthReady) Effect("Depth", "The subject stands in front of the clock", LockStyle.depth) { Prefs.set("depth", it) }
                    else T("Depth works with the Summit and Pet Pals photos", Nexi.type.caption, c.textDim, Modifier.padding(start = 24.dp, top = 10.dp))
                }
                3 -> Options(LockStyle.infos, LockStyle.info) { Prefs.set("lock_info", it) }
                4 -> Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    T("Left corner", Nexi.type.caption, c.textDim, Modifier.padding(start = 20.dp))
                    Options(LockStyle.shortcuts.map { it.label }, LockStyle.left) { Prefs.set("lock_left", it) }
                    T("Right corner", Nexi.type.caption, c.textDim, Modifier.padding(start = 20.dp))
                    Options(LockStyle.shortcuts.map { it.label }, LockStyle.right) { Prefs.set("lock_right", it) }
                }
                else -> Options(LockStyle.notifs, LockStyle.notif) { Prefs.set("lock_notifs", it) }
            }
            Row(Modifier.fillMaxWidth().padding(start = 10.dp, end = 10.dp, top = 10.dp)) {
                tabs.forEachIndexed { i, (icon, name) ->
                    Column(Modifier.weight(1f).graphicsLayer { alpha = if (i == tab) 1f else .6f }.pressable { tab = i }.padding(vertical = 8.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                        Icon(icon, Color.White, 21.dp)
                        T(name, Nexi.type.caption.copy(fontSize = 11.sp), Color.White, Modifier.padding(top = 4.dp), maxLines = 1)
                    }
                }
            }
        }
    }
}

@Composable
private fun Effect(title: String, sub: String, on: Boolean, onChange: (Boolean) -> Unit) {
    Row(Modifier.padding(start = 24.dp, end = 20.dp, top = 12.dp), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f)) {
            T(title)
            T(sub, Nexi.type.caption, Nexi.colors.textDim)
        }
        com.nexiloop.nexios.ui.NexiSwitch(on, onChange)
    }
}

@Composable
private fun Options(labels: List<String>, selected: Int, onPick: (Int) -> Unit) {
    Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = 14.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        labels.forEachIndexed { i, l -> Chip(l, i == selected, tall = true) { onPick(i) } }
    }
}

@Composable
private fun Chip(text: String, on: Boolean, tall: Boolean = false, onClick: () -> Unit) {
    val c = Nexi.colors
    Box(
        Modifier.height(if (tall) 46.dp else 36.dp).clip(CircleShape).background(if (on) Color.White else Color(0x24FFFFFF)).pressable(onClick = onClick).padding(horizontal = if (tall) 20.dp else 16.dp),
        contentAlignment = Alignment.Center,
    ) { T(text, Nexi.type.label, if (on) Color.Black else Color.White) }
}

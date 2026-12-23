package com.nexiloop.nexios.lock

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
        setContent { NexiTheme() { Editor(::finish) } }
    }
}

private val tabs = listOf("Clock", "Size", "Colour", "Effects", "Widgets", "Buttons", "Alerts")

@Composable
private fun Editor(onDone: () -> Unit) {
    val c = Nexi.colors
    var tab by remember { mutableIntStateOf(0) }
    Column(Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.28f)).statusBarsPadding().navigationBarsPadding()) {
        Row(Modifier.fillMaxWidth().padding(horizontal = 18.dp, vertical = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            T("Edit lock screen", Nexi.type.title, Color.White, Modifier.weight(1f))
            PillButton("Done", c.accent, c.onAccent, Modifier.height(42.dp), onDone)
        }
        Box(Modifier.weight(1f).fillMaxWidth(), Alignment.TopCenter) {
            val density = androidx.compose.ui.platform.LocalDensity.current.density
            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                LockClock(
                    Modifier.padding(top = 12.dp).pointerInput(Unit) {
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
                if (LockStyle.info != 0) LockInfo(Modifier.offset(y = LockStyle.y.coerceAtLeast(0).dp))
            }
            if (LockStyle.notif != 2 && androidx.compose.ui.platform.LocalConfiguration.current.screenHeightDp > 740) {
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
            LockShortcuts(Modifier.align(Alignment.BottomCenter).padding(bottom = 18.dp)) {}
        }
        Column(Modifier.fillMaxWidth().clip(RoundedCornerShape(topStart = 30.dp, topEnd = 30.dp)).background(c.surface.copy(alpha = 0.94f)).padding(top = 14.dp, bottom = 18.dp)) {
            Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = 14.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                tabs.forEachIndexed { i, t -> Chip(t, tab == i) { tab = i } }
            }
            Spacer(Modifier.height(14.dp))
            when (tab) {
                0 -> {
                    Options(LockStyle.clocks, LockStyle.clock) { Prefs.set("lock_clock", it) }
                    T("Drag the clock to move it", Nexi.type.caption, c.textDim, Modifier.padding(start = 20.dp, top = 12.dp))
                }
                1 -> Column(Modifier.padding(horizontal = 6.dp)) {
                    com.nexiloop.nexios.apps.settings.Slide(Icons.Text, "Width", LockStyle.width) { Prefs.set("lock_width", (it * 100).toInt()) }
                    com.nexiloop.nexios.apps.settings.Slide(Icons.Text, "Height", LockStyle.height) { Prefs.set("lock_height", (it * 100).toInt()) }
                    Row(Modifier.padding(start = 10.dp, top = 6.dp)) { Chip("Reset size and place", false) { Prefs.set("lock_width", 50); Prefs.set("lock_height", 40); Prefs.set("lock_x", 0); Prefs.set("lock_y", 0) } }
                }
                2 -> Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = 18.dp), horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                    LockStyle.colors.forEachIndexed { i, col ->
                        Box(
                            Modifier.size(46.dp).clip(CircleShape).background(col)
                                .border(if (i == LockStyle.color) 3.dp else 1.dp, if (i == LockStyle.color) c.accent else Color.White.copy(alpha = 0.3f), CircleShape)
                                .pressable(scaleTo = 0.9f) { Prefs.set("lock_color", i) },
                        )
                    }
                }
                3 -> Column {
                    Options(LockStyle.motions, LockStyle.motion) { Prefs.set("lock_motion", it) }
                    Effect("Glass clock", "Lets the wallpaper show through", Prefs.bool("lock_glass", true)) { Prefs.set("lock_glass", it) }
                    if (LockStyle.depthReady) Effect("Depth", "Mountains stand in front of the clock", LockStyle.depth) { Prefs.set("depth", it) }
                    else T("Depth works with the Summit wallpaper", Nexi.type.caption, c.textDim, Modifier.padding(start = 24.dp, top = 6.dp))
                }
                4 -> Options(LockStyle.infos, LockStyle.info) { Prefs.set("lock_info", it) }
                5 -> Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    T("Left corner", Nexi.type.caption, c.textDim, Modifier.padding(start = 20.dp))
                    Options(LockStyle.shortcuts.map { it.label }, LockStyle.left) { Prefs.set("lock_left", it) }
                    T("Right corner", Nexi.type.caption, c.textDim, Modifier.padding(start = 20.dp))
                    Options(LockStyle.shortcuts.map { it.label }, LockStyle.right) { Prefs.set("lock_right", it) }
                }
                else -> Options(LockStyle.notifs, LockStyle.notif) { Prefs.set("lock_notifs", it) }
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
        Modifier.height(if (tall) 46.dp else 36.dp).clip(CircleShape).background(if (on) c.accent else c.glassHigh).pressable(onClick = onClick).padding(horizontal = if (tall) 20.dp else 16.dp),
        contentAlignment = Alignment.Center,
    ) { T(text, Nexi.type.label, if (on) c.onAccent else c.text) }
}

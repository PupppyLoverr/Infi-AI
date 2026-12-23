package com.nexiloop.nexios.apps.settings

import android.content.Intent
import android.text.format.Formatter
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.sys.LinkHero
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import com.nexiloop.link.RemoteEntry
import com.nexiloop.nexios.sys.Link
import com.nexiloop.nexios.sys.LinkPairActivity
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.Prefs
import java.io.File

@Composable
internal fun LinkPage(back: () -> Unit, browse: (String) -> Unit) {
    val ctx = LocalContext.current
    var forget by remember { mutableStateOf(false) }
    var clip by remember { mutableStateOf(Link.shareClipboard) }
    var notifs by remember { mutableStateOf(Link.shareNotifications) }
    var island by remember { mutableStateOf(Link.shareIsland) }
    val name = Link.peerName
    val c = Nexi.colors
    Screen("Nexi Link", back) {
        item {
            Column(Modifier.fillMaxWidth().clip(Squircle(26.dp))
                .background(androidx.compose.ui.graphics.Brush.verticalGradient(listOf(c.accent.copy(.08f), c.surface, c.surface)))
                .padding(vertical = 20.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                LinkHero(Modifier.fillMaxWidth().height(150.dp), live = Link.connected)
                T(name.ifEmpty { "Connect a computer" }, Nexi.type.title, c.text, Modifier.padding(top = 8.dp))
                Row(Modifier.padding(top = 8.dp).clip(CircleShape).background(c.surface).padding(horizontal = 12.dp, vertical = 6.dp), verticalAlignment = Alignment.CenterVertically) {
                    if (name.isEmpty()) Icon(Icons.Shield, c.textDim, 13.dp) else Dot(if (Link.connected) c.good else c.textFaint)
                    Spacer(Modifier.width(8.dp))
                    T(when {
                        name.isEmpty() -> "Private, on your own network"
                        Link.connected -> "Connected  ·  Encrypted"
                        else -> "Out of reach, reconnects on its own"
                    }, Nexi.type.label, c.textDim)
                }
                if (name.isEmpty()) {
                    PillButton("Scan QR code", c.accent, c.onAccent, Modifier.padding(top = 16.dp).widthIn(min = 220.dp)) {
                        ctx.startActivity(Intent(ctx, LinkPairActivity::class.java))
                    }
                } else {
                    Row(Modifier.fillMaxWidth().padding(top = 8.dp)) {
                        Action("Browse", Icons.Folder, Link.connected, Modifier.weight(1f)) { browse("") }
                        Action("Send copied", Icons.Send, Link.connected, Modifier.weight(1f)) { Link.sendClipboard() }
                        Action("Received", Icons.Download, true, Modifier.weight(1f)) {
                            ctx.startActivity(Intent(ctx, com.nexiloop.nexios.apps.files.FilesActivity::class.java).putExtra("path", Link.inbox.path).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
                        }
                    }
                }
            }
        }
        if (name.isEmpty()) {
            group("Across your devices") {
                Item("Shared island", "Follow desktop tasks on your phone", Icons.Layers, Color(0xFF34B36B))
                Item("Agent approvals", "Review requests before they run", Icons.Shield, Color(0xFF3D7BFF))
                Item("Clipboard and files", "Copy or send in either direction", Icons.Copy, Color(0xFF7A5CFF))
                Item("Notifications", "Read and reply from your computer", Icons.Bell, Color(0xFFFF5D3E))
            }
            item { Hint("Open Nexi Link on a computer connected to the same Wi-Fi network to display a pairing code.") }
        } else {
            if (Link.tick >= 0 && Link.transfers.isNotEmpty()) group("Moving now") {
                Link.transfers.forEach { t -> Item(t.name, if (t.incoming) "Receiving" else "Sending", if (t.incoming) Icons.Download else Icons.Upload, Color(0xFF3D7BFF), value = "${(t.progress * 100).toInt()}%") }
            }
            if (Link.recent.isNotEmpty()) group("Recent") {
                Link.recent.take(4).forEach { r ->
                    val (icon, tint) = when (r.kind) {
                        "in" -> Icons.Download to Color(0xFF3D7BFF)
                        "out" -> Icons.Upload to Color(0xFF3D7BFF)
                        "clip" -> Icons.Copy to Color(0xFF7A5CFF)
                        "ok" -> Icons.Check to Color(0xFF34B36B)
                        else -> Icons.Close to Color(0xFFE5484D)
                    }
                    Item(r.title.replace('\n', ' '), r.sub, icon, tint, trailing = {
                        T(if (System.currentTimeMillis() - r.time < 60_000L) "Just now" else android.text.format.DateUtils.getRelativeTimeSpanString(r.time, System.currentTimeMillis(), 60_000L, android.text.format.DateUtils.FORMAT_ABBREV_ALL).toString(), Nexi.type.caption, c.textFaint)
                    })
                }
            }
            group("Sharing") {
                Toggle("Clipboard", clip, "Copy on one, paste on the other", Icons.Copy, Color(0xFF7A5CFF)) { clip = it; Prefs.set("link_clip", it) }
                Toggle("Notifications", notifs, "See and answer this phone's alerts there", Icons.Bell, Color(0xFFFF5D3E)) { notifs = it; Prefs.set("link_notifs", it) }
                Toggle("Island", island, "Timers, calls and desktop tasks on both", Icons.Layers, Color(0xFF34B36B)) { island = it; Prefs.set("link_island", it) }
            }
            item { Hint("To send a file, use Share, then Send to computer, in any app.") }
            group { Item("Forget this computer", danger = true, onClick = { forget = true }) }
        }
    }
    if (forget) Confirm("Forget $name?", "The two will stop sharing until you pair them again.", "Forget", { forget = false }) { forget = false; Link.forget() }
}

@Composable
private fun Action(label: String, icon: com.nexiloop.nexios.ui.NexiIcon, enabled: Boolean, modifier: Modifier, onClick: () -> Unit) {
    val c = Nexi.colors
    Column(
        modifier.clip(Squircle(24.dp)).background(c.surface).alpha(if (enabled) 1f else 0.4f)
            .then(if (enabled) Modifier.pressable(scaleTo = 0.95f, onClick = onClick) else Modifier).padding(vertical = 6.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Icon(icon, c.text, 22.dp)
        T(label, Nexi.type.label.copy(fontWeight = androidx.compose.ui.text.font.FontWeight(550)), c.text, Modifier.padding(top = 10.dp), maxLines = 1)
    }
}

@Composable
internal fun LinkFilesPage(path: String, back: () -> Unit, browse: (String) -> Unit) {
    val ctx = LocalContext.current
    var entries by remember(path) { mutableStateOf<List<RemoteEntry>?>(null) }
    var error by remember(path) { mutableStateOf("") }
    androidx.compose.runtime.LaunchedEffect(path, Link.connected) {
        Link.list(path) { list, e -> entries = list?.sortedWith(compareBy({ !it.dir }, { it.name.lowercase() })); error = e }
    }
    Screen(path.substringAfterLast('/').ifEmpty { Link.peerName }, back) {
        val list = entries
        group {
            when {
                error.isNotEmpty() -> Item(error)
                list == null -> Item("Loading…")
                list.isEmpty() -> Item("This folder is empty")
                else -> list.forEach { e ->
                    val full = if (path.isEmpty()) e.name else "$path/${e.name}"
                    if (e.dir) Item(e.name, icon = Icons.Folder, tint = Color(0xFFF29B38), chevron = true, onClick = { browse(full) })
                    else Item(e.name, Formatter.formatShortFileSize(ctx, e.size), Icons.File, Color(0xFF3D7BFF), trailing = { Icon(Icons.Download, Nexi.colors.textDim, 20.dp) },
                        onClick = { Link.fetch(full) })
                }
            }
        }
        if (!list.isNullOrEmpty()) item { Hint("Tap a file to save it to Downloads, Nexi Link.") }
    }
}

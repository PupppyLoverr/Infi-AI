package com.nexiloop.nexios.apps.call

import androidx.compose.ui.graphics.asImageBitmap
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.os.PowerManager
import android.telecom.Call
import android.telecom.CallAudioState
import android.telecom.TelecomManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.apps.connect.PhoneActivity
import com.nexiloop.nexios.apps.settings.Item
import com.nexiloop.nexios.sys.LockLauncher
import com.nexiloop.nexios.ui.*
import kotlinx.coroutines.delay

private val Red = Color(0xFFFF453A)
private val Green = Color(0xFF30C552)

/** The full-screen call. Shows over the lock screen. */
class CallActivity : ComponentActivity() {
    private val near by lazy {
        getSystemService(PowerManager::class.java).run {
            if (isWakeLockLevelSupported(PowerManager.PROXIMITY_SCREEN_OFF_WAKE_LOCK)) newWakeLock(PowerManager.PROXIMITY_SCREEN_OFF_WAKE_LOCK, "nexi:call") else null
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        setContent { NexiTheme(dark = true) { Screen() } }
    }

    override fun onStart() { super.onStart(); Calls.onScreen = true }
    override fun onStop() {
        super.onStop()
        Calls.onScreen = false
        hush(false)
        // Leaving a call on a locked phone goes back to the NexiOS lock screen, not the platform one.
        LockLauncher.onBoot(this)
    }

    /** Turns the display off against the ear, but only when sound comes from the earpiece. */
    private fun hush(on: Boolean) {
        val lock = near ?: return
        if (on && !lock.isHeld) lock.acquire(4 * 60 * 60 * 1000L)
        else if (!on && lock.isHeld) lock.release(PowerManager.RELEASE_FLAG_WAIT_FOR_NO_PROXIMITY)
    }

    @Composable
    private fun Screen() {
        val live = Calls.current
        var shown by remember { mutableStateOf(live) }
        if (live != null) shown = live
        LaunchedEffect(live) { if (live == null) { delay(900); finishAndRemoveTask() } }
        val call = shown ?: return
        Calls.tick
        val ringing = live?.details?.state == Call.STATE_RINGING
        val ear = live != null && !ringing && Calls.audio?.route == CallAudioState.ROUTE_EARPIECE
        LaunchedEffect(ear) { hush(ear) }
        var now by remember { mutableLongStateOf(System.currentTimeMillis()) }
        LaunchedEffect(Unit) { while (true) { delay(1000 - System.currentTimeMillis() % 1000); now = System.currentTimeMillis() } }
        var keys by remember { mutableStateOf(false) }
        var typed by remember { mutableStateOf("") }
        var outputs by remember { mutableStateOf(false) }
        LaunchedEffect(call) { keys = false; typed = "" }
        BackHandler(keys) { keys = false }

        val name = Calls.name(call)
        val status = if (live == null) "Call ended" else status(call, now)
        BoxWithConstraints(Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(Color(0xFF7B5150), Color(0xFF46386B), Color(0xFF1E2A5C))))) {
            val poster by androidx.compose.runtime.produceState<android.graphics.Bitmap?>(null, Calls.number(call)) {
                val number = Calls.number(call)
                if (number.isNotBlank()) value = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.IO) { com.nexiloop.nexios.apps.connect.contactPhoto(this@CallActivity, number) }
            }
            poster?.let { p ->
                androidx.compose.foundation.Image(p.asImageBitmap(), null, Modifier.fillMaxSize(), contentScale = androidx.compose.ui.layout.ContentScale.Crop)
                Box(Modifier.fillMaxSize().background(Brush.verticalGradient(0f to Color.Black.copy(.35f), .3f to Color.Transparent, .55f to Color.Transparent, 1f to Color.Black.copy(.6f))))
            }
            val wide = maxWidth > maxHeight
            val tall = maxHeight > 560.dp
            val initial = @Composable { size: Float ->
                if (poster != null) Unit
                else if (name.first().isLetter()) T(name.take(1).uppercase(), Nexi.type.display.copy(fontSize = size.sp, lineHeight = size.sp, fontWeight = FontWeight(700)), Color.White.copy(.16f))
                else Icon(Icons.User, Color.White.copy(.16f), (size * .62f).dp)
            }
            val heading = @Composable {
                T(status, Nexi.type.body, Color.White.copy(.82f), align = TextAlign.Center)
                T(if (keys && typed.isNotEmpty()) typed.takeLast(18) else name, Nexi.type.display, Color.White, Modifier.padding(top = 2.dp, start = 24.dp, end = 24.dp), maxLines = 1, align = TextAlign.Center)
                if (name != Calls.number(call) && Calls.number(call).isNotBlank() && !keys) T(Calls.number(call), Nexi.type.label, Color.White.copy(.6f), Modifier.padding(top = 4.dp))
            }
            val controls = @Composable {
                when {
                    live == null -> Spacer(Modifier.height(210.dp))
                    ringing -> Ringing(call)
                    call.details.state == Call.STATE_SELECT_PHONE_ACCOUNT -> ChooseSim(call)
                    else -> {
                        if (keys) Keys { d -> typed += d; call.playDtmfTone(d); window.decorView.postDelayed({ call.stopDtmfTone() }, 160) }
                        Buttons(call, keys, { keys = !keys }) { outputs = true }
                    }
                }
            }
            if (wide) Row(Modifier.fillMaxSize().systemBarsPadding().padding(horizontal = 32.dp), verticalAlignment = Alignment.CenterVertically) {
                Column(Modifier.weight(1f), horizontalAlignment = Alignment.CenterHorizontally) { heading(); if (tall) initial(200f) }
                Column(Modifier.weight(1f), horizontalAlignment = Alignment.CenterHorizontally) { controls() }
            } else Column(Modifier.fillMaxSize().systemBarsPadding().padding(top = 28.dp, bottom = 40.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                heading()
                Calls.other?.takeIf { live != null && !ringing }?.let { Other(call, it) }
                Box(Modifier.weight(1f), Alignment.Center) { if (!keys) initial(300f) }
                controls()
            }
            if (outputs) Outputs { outputs = false }
        }
    }

    @Composable
    private fun Round(icon: NexiIcon, label: String, on: Boolean = false, tint: Color? = null, turn: Float = 0f, size: Dp = 76.dp, enabled: Boolean = true, click: () -> Unit) {
        val solid = !GlassStyle.on
        val fill = tint ?: if (on) Color.White else if (solid) GlassStyle.Solid else Color.White.copy(.13f)
        Column(Modifier.width(100.dp).pressable(enabled, .94f, true, onClick = click), horizontalAlignment = Alignment.CenterHorizontally) {
            Box(Modifier.size(size).clip(CircleShape).background(fill)
                .then(if (solid || on) Modifier else Modifier.border(.8.dp, Brush.linearGradient(listOf(Color.White.copy(.5f), Color.White.copy(.08f), Color.White.copy(.25f))), CircleShape)), Alignment.Center) {
                Icon(icon, (if (on) Color(0xFF14161C) else Color.White).copy(if (enabled) 1f else .35f), 28.dp, Modifier.rotate(turn))
            }
            T(label, Nexi.type.label, Color.White.copy(if (enabled) 1f else .45f), Modifier.padding(top = 8.dp), maxLines = 1)
        }
    }

    @Composable
    private fun Buttons(call: Call, keys: Boolean, toggleKeys: () -> Unit, pickOutput: () -> Unit) {
        Calls.tick
        val audio = Calls.audio
        val bluetooth = (audio?.supportedRouteMask ?: 0) and CallAudioState.ROUTE_BLUETOOTH != 0
        val held = call.details.state == Call.STATE_HOLDING
        val active = held || call.details.state == Call.STATE_ACTIVE
        Column(verticalArrangement = Arrangement.spacedBy(22.dp)) {
            if (!keys) Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                Round(if (audio?.route == CallAudioState.ROUTE_BLUETOOTH) Icons.Headphones else Icons.Volume, if (audio?.route == CallAudioState.ROUTE_BLUETOOTH) "Bluetooth" else "Speaker",
                    audio?.route == CallAudioState.ROUTE_BLUETOOTH || Calls.speaker) { if (bluetooth) pickOutput() else Calls.speaker(!Calls.speaker) }
                Round(if (held) Icons.Play else Icons.Pause, if (held) "Resume" else "Hold", held, enabled = active && call.details.can(Call.Details.CAPABILITY_HOLD)) { if (held) call.unhold() else call.hold() }
                Round(Icons.Mic, if (audio?.isMuted == true) "Muted" else "Mute", audio?.isMuted == true) { Calls.mute() }
            }
            Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                Round(Icons.Plus, "Add call", enabled = active) { startActivity(Intent(this@CallActivity, PhoneActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }
                Round(Icons.Phone, "End", tint = Red, turn = 135f) { Calls.end(call) }
                Round(Icons.Grid, if (keys) "Hide" else "Keypad", keys, enabled = active) { toggleKeys() }
            }
        }
    }

    @Composable
    private fun Ringing(call: Call) {
        Calls.tick
        Row(Modifier.widthIn(max = 420.dp).fillMaxWidth().padding(horizontal = 30.dp), Arrangement.SpaceBetween) {
            Round(Icons.Phone, "Decline", tint = Red, turn = 135f, size = 80.dp) { Calls.end(call) }
            if (Calls.number(call).isNotBlank()) Round(Icons.Message, "Message", size = 80.dp) {
                val to = Uri.fromParts("smsto", Calls.number(call), null)
                Calls.end(call)
                getSystemService(android.app.KeyguardManager::class.java).requestDismissKeyguard(this@CallActivity, null)
                runCatching { startActivity(Intent(Intent.ACTION_SENDTO, to).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }
            }
            Round(Icons.Phone, "Answer", tint = Green, size = 80.dp) { Calls.answer(call) }
        }
    }

    @Composable
    private fun Other(call: Call, other: Call) {
        Calls.tick
        val merge = call.conferenceableCalls.contains(other) || call.details.can(Call.Details.CAPABILITY_MERGE_CONFERENCE)
        Row(Modifier.padding(top = 18.dp).widthIn(max = 420.dp).fillMaxWidth().padding(horizontal = 20.dp).clip(Squircle(22.dp)).background(Color.White.copy(.13f)).padding(horizontal = 16.dp, vertical = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                T(Calls.name(other), Nexi.type.headline, Color.White, maxLines = 1)
                T("On hold", Nexi.type.label, Color.White.copy(.7f))
            }
            if (merge) T("Merge", Nexi.type.headline, Color.White, Modifier.pressable { if (call.conferenceableCalls.contains(other)) call.conference(other) else call.mergeConference() }.padding(10.dp))
            T("Swap", Nexi.type.headline, Color.White, Modifier.pressable { other.unhold() }.padding(10.dp))
        }
    }

    @Composable
    private fun Keys(press: (Char) -> Unit) {
        Column(Modifier.padding(bottom = 22.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            "123456789*0#".chunked(3).forEach { row ->
                Row(horizontalArrangement = Arrangement.spacedBy(26.dp)) {
                    row.forEach { d ->
                        Box(Modifier.size(70.dp).clip(CircleShape).background(if (GlassStyle.on) Color.White.copy(.13f) else GlassStyle.Solid).pressable(haptic = true) { press(d) }, Alignment.Center) {
                            T("$d", Nexi.type.title.copy(fontSize = 28.sp), Color.White)
                        }
                    }
                }
            }
        }
    }

    @Composable
    private fun ChooseSim(call: Call) {
        val telecom = remember { getSystemService(TelecomManager::class.java) }
        Column(Modifier.widthIn(max = 420.dp).fillMaxWidth().padding(20.dp).clip(Squircle(28.dp)).background(GlassStyle.Solid).padding(10.dp)) {
            T("Call with", Nexi.type.headline, Color.White, Modifier.padding(12.dp))
            Calls.accounts(call).forEach { h ->
                val label = runCatching { telecom.getPhoneAccount(h)?.label?.toString() }.getOrNull() ?: "SIM"
                Item(label, icon = Icons.Phone, onClick = { call.phoneAccountSelected(h, false) })
            }
            Item("Cancel", icon = Icons.Close, onClick = { call.disconnect() })
        }
    }

    @Composable
    private fun Outputs(close: () -> Unit) {
        val mask = Calls.audio?.supportedRouteMask ?: 0
        Sheet(close) {
            T("Play call on", Nexi.type.title)
            listOf(
                Triple(CallAudioState.ROUTE_EARPIECE, "Phone", Icons.Phone), Triple(CallAudioState.ROUTE_WIRED_HEADSET, "Headphones", Icons.Headphones),
                Triple(CallAudioState.ROUTE_SPEAKER, "Speaker", Icons.Volume), Triple(CallAudioState.ROUTE_BLUETOOTH, "Bluetooth", Icons.Bluetooth),
            ).filter { mask and it.first != 0 }.forEach { (route, label, icon) -> Item(label, icon = icon, onClick = { Calls.route(route); close() }) }
        }
    }

    companion object {
        fun intent(ctx: Context): Intent = Intent(ctx, CallActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_NO_USER_ACTION)

        fun status(c: Call, now: Long = System.currentTimeMillis()): String = when (c.details.state) {
            Call.STATE_RINGING -> "Incoming call"
            Call.STATE_DIALING, Call.STATE_CONNECTING, Call.STATE_NEW, Call.STATE_PULLING_CALL -> "Calling"
            Call.STATE_HOLDING -> "On hold"
            Call.STATE_SELECT_PHONE_ACCOUNT -> "Choose a SIM"
            Call.STATE_DISCONNECTED, Call.STATE_DISCONNECTING -> "Call ended"
            else -> {
                val s = ((now - c.details.connectTimeMillis) / 1000).coerceAtLeast(0)
                if (s >= 3600) "%d:%02d:%02d".format(s / 3600, s / 60 % 60, s % 60) else "%02d:%02d".format(s / 60, s % 60)
            }
        }
    }
}

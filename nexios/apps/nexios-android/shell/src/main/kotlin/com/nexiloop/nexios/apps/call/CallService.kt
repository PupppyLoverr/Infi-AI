package com.nexiloop.nexios.apps.call

import android.app.KeyguardManager
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.os.PowerManager
import android.telecom.Call
import android.telecom.CallAudioState
import android.telecom.InCallService
import android.telecom.PhoneAccountHandle
import android.telecom.TelecomManager
import android.telecom.VideoProfile
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.R
import com.nexiloop.nexios.apps.connect.contactName
import com.nexiloop.nexios.sys.Hidden
import kotlin.concurrent.thread

/** The calls Android has handed to NexiOS, and what the user can do with them. */
object Calls {
    val list = mutableStateListOf<Call>()
    /** Bumped on every change inside a call, which Compose cannot observe by itself. */
    var tick by mutableIntStateOf(0)
    var audio by mutableStateOf<CallAudioState?>(null)
    /** The call screen is in front, so the island does not repeat it. */
    var onScreen by mutableStateOf(false)
    internal var service: CallService? = null
    private val names = HashMap<String, String>()

    /** What to show first: a ringing call, then the one being talked on, then one on hold. */
    val current: Call? get() {
        tick
        return list.filter { it.details.state !in ended }.minByOrNull {
            when (it.details.state) { Call.STATE_RINGING -> 0; Call.STATE_HOLDING -> 2; else -> 1 }
        }
    }
    val other: Call? get() = current.let { now -> list.firstOrNull { it != now && it.details.state !in ended && it.parent == null } }
    private val ended = setOf(Call.STATE_DISCONNECTED, Call.STATE_DISCONNECTING)

    fun number(c: Call) = c.details.handle?.schemeSpecificPart.orEmpty()
    fun name(c: Call): String {
        if (c.details.hasProperty(Call.Details.PROPERTY_CONFERENCE)) return "Group call"
        if (c.details.handlePresentation == TelecomManager.PRESENTATION_RESTRICTED) return "Private number"
        val n = number(c)
        return names[n]?.takeIf { it != n } ?: c.details.callerDisplayName?.takeIf { it.isNotBlank() } ?: n.ifBlank { "Unknown" }
    }
    internal fun lookUp(ctx: Context, c: Call) {
        val n = number(c)
        if (n.isNotBlank() && n !in names) thread {
            val found = contactName(ctx, n)
            ctx.mainExecutor.execute { names[n] = found; service?.changed() }
        }
    }

    fun answer(c: Call) = c.answer(VideoProfile.STATE_AUDIO_ONLY)
    fun end(c: Call) = if (c.details.state == Call.STATE_RINGING) c.reject(false, null) else c.disconnect()
    fun mute() { service?.setMuted(audio?.isMuted != true) }
    fun route(r: Int) { service?.setAudioRoute(r) }
    val speaker get() = audio?.route == CallAudioState.ROUTE_SPEAKER
    fun speaker(on: Boolean) = route(if (on) CallAudioState.ROUTE_SPEAKER else CallAudioState.ROUTE_WIRED_OR_EARPIECE)

    @Suppress("DEPRECATION")
    fun accounts(c: Call): List<PhoneAccountHandle> = listOf(c.details.intentExtras, c.details.extras)
        .firstNotNullOfOrNull { it?.getParcelableArrayList<PhoneAccountHandle>(Call.AVAILABLE_PHONE_ACCOUNTS) }.orEmpty()

    /** Makes NexiOS the phone app once. The user can choose another in Settings, and that choice is kept. */
    fun claimRole(ctx: Context) {
        val p = ctx.getSharedPreferences("calls", Context.MODE_PRIVATE)
        if (p.getBoolean("claimed", false)) return
        Hidden.tryOr(Unit) {
            val roles = ctx.getSystemService(android.app.role.RoleManager::class.java)
            if (!roles.isRoleAvailable(android.app.role.RoleManager.ROLE_DIALER)) return
            roles.javaClass.getMethod("addRoleHolderAsUser", String::class.java, String::class.java, Int::class.javaPrimitiveType,
                android.os.UserHandle::class.java, java.util.concurrent.Executor::class.java, java.util.function.Consumer::class.java)
                .invoke(roles, android.app.role.RoleManager.ROLE_DIALER, ctx.packageName, 0, android.os.Process.myUserHandle(), ctx.mainExecutor,
                    java.util.function.Consumer<Boolean> { ok -> if (ok) p.edit().putBoolean("claimed", true).apply() else android.util.Log.w("NexiCall", "phone role refused") })
        }
    }
}

class CallService : InCallService() {
    private val callback = object : Call.Callback() {
        override fun onStateChanged(call: Call, state: Int) = changed()
        override fun onDetailsChanged(call: Call, details: Call.Details) { Calls.lookUp(this@CallService, call); changed() }
        override fun onConferenceableCallsChanged(call: Call, calls: MutableList<Call>) = changed()
        override fun onChildrenChanged(call: Call, children: MutableList<Call>) = changed()
        override fun onParentChanged(call: Call, parent: Call?) = changed()
    }

    override fun onCallAdded(call: Call) {
        Calls.service = this
        Calls.list += call
        call.registerCallback(callback)
        Calls.lookUp(this, call)
        val awake = getSystemService(PowerManager::class.java).isInteractive && !getSystemService(KeyguardManager::class.java).isKeyguardLocked
        // On an unlocked phone the island announces an incoming call without covering what the user is doing.
        if (call.details.state != Call.STATE_RINGING || !awake) startActivity(CallActivity.intent(this))
        changed()
    }

    override fun onCallRemoved(call: Call) {
        call.unregisterCallback(callback)
        Calls.list -= call
        changed()
    }

    @Deprecated("Deprecated in Java")
    override fun onCallAudioStateChanged(state: CallAudioState) { Calls.audio = state; changed() }

    override fun onBringToForeground(showDialpad: Boolean) = startActivity(CallActivity.intent(this))

    override fun onUnbind(intent: Intent?): Boolean {
        Calls.list.clear()
        Calls.service = null
        changed()
        return super.onUnbind(intent)
    }

    internal fun changed() {
        Calls.tick++
        val nm = getSystemService(NotificationManager::class.java)
        val c = Calls.current ?: return nm.cancel(ID)
        nm.createNotificationChannel(NotificationChannel(CHANNEL, "Calls", NotificationManager.IMPORTANCE_HIGH).apply { setSound(null, null) })
        val ringing = c.details.state == Call.STATE_RINGING
        val open = PendingIntent.getActivity(this, 0, CallActivity.intent(this), PendingIntent.FLAG_IMMUTABLE)
        val b = Notification.Builder(this, CHANNEL).setSmallIcon(R.drawable.ic_stat_call).setCategory(Notification.CATEGORY_CALL)
            .setContentTitle(Calls.name(c)).setOngoing(true).setOnlyAlertOnce(true).setContentIntent(open)
        if (ringing) b.setContentText("Incoming call").setFullScreenIntent(open, true)
            .addAction(action("Decline", CallAction.END)).addAction(action("Answer", CallAction.ANSWER))
        else {
            val since = c.details.connectTimeMillis
            if (since > 0) b.setUsesChronometer(true).setWhen(since)
            b.setContentText(CallActivity.status(c))
                .addAction(action("Hang up", CallAction.END))
                .addAction(action(if (Calls.speaker) "Turn speaker off" else "Turn speaker on", CallAction.SPEAKER))
        }
        nm.notify(ID, b.build())
    }

    private fun action(title: String, what: String) = Notification.Action.Builder(null, title,
        PendingIntent.getBroadcast(this, what.hashCode(), Intent(this, CallAction::class.java).setAction(what), PendingIntent.FLAG_IMMUTABLE)).build()

    companion object {
        const val CHANNEL = "nexi_calls"
        const val ID = 911
    }
}

/** The call buttons in the island and in notifications. */
class CallAction : BroadcastReceiver() {
    override fun onReceive(ctx: Context, intent: Intent) {
        val c = Calls.current ?: return
        when (intent.action) {
            ANSWER -> Calls.answer(c)
            END -> Calls.end(c)
            SPEAKER -> Calls.speaker(!Calls.speaker)
        }
    }
    companion object { const val ANSWER = "answer"; const val END = "end"; const val SPEAKER = "speaker" }
}

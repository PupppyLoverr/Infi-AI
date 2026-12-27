package com.nexiloop.nexios.apps.connect

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.provider.ContactsContract.PhoneLookup
import android.provider.Telephony.Sms
import android.provider.Telephony.Threads
import com.nexiloop.nexios.R
import kotlin.concurrent.thread

/** Alerts for incoming texts. The default SMS app stores them but AOSP's does not notify. */
class TextReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        if (intent.action != Sms.Intents.SMS_RECEIVED_ACTION) return
        val parts = Sms.Intents.getMessagesFromIntent(intent)?.filterNotNull().orEmpty()
        val from = parts.firstOrNull()?.displayOriginatingAddress ?: return
        val body = parts.joinToString("") { it.displayMessageBody.orEmpty() }
        val pending = goAsync()
        thread {
            try { alert(context, from, body) } finally { pending.finish() }
        }
    }

    private fun alert(ctx: Context, from: String, body: String) {
        val thread = runCatching { Threads.getOrCreateThreadId(ctx, from) }.getOrDefault(-1L)
        val nm = ctx.getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(NotificationChannel(CHANNEL, "Messages", NotificationManager.IMPORTANCE_HIGH))
        val open = PendingIntent.getActivity(ctx, thread.toInt(),
            Intent(ctx, MessagesActivity::class.java).putExtra(THREAD, thread)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_SINGLE_TOP),
            PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
        nm.notify(CHANNEL, thread.toInt(), Notification.Builder(ctx, CHANNEL)
            .setSmallIcon(R.drawable.ic_stat_message)
            .setContentTitle(contactName(ctx, from))
            .setContentText(body)
            .setStyle(Notification.BigTextStyle().bigText(body))
            .setCategory(Notification.CATEGORY_MESSAGE)
            .setContentIntent(open)
            .setAutoCancel(true)
            .build())
    }

    companion object {
        const val CHANNEL = "texts"
        const val THREAD = "thread"

        fun clear(ctx: Context, thread: Long) =
            ctx.getSystemService(NotificationManager::class.java).cancel(CHANNEL, thread.toInt())
    }
}

/** The photo saved for [number], full size, if there is one. */
internal fun contactPhoto(ctx: Context, number: String): android.graphics.Bitmap? = runCatching {
    ctx.contentResolver.query(Uri.withAppendedPath(PhoneLookup.CONTENT_FILTER_URI, Uri.encode(number)), arrayOf(PhoneLookup.PHOTO_URI), null, null, null)
        ?.use { if (it.moveToFirst()) it.getString(0) else null }
        ?.let { uri -> ctx.contentResolver.openInputStream(Uri.parse(uri))?.use { android.graphics.BitmapFactory.decodeStream(it) } }
}.getOrNull()

internal fun contactName(ctx: Context, number: String): String = runCatching {
    ctx.contentResolver.query(Uri.withAppendedPath(PhoneLookup.CONTENT_FILTER_URI, Uri.encode(number)),
        arrayOf(PhoneLookup.DISPLAY_NAME), null, null, null)
        ?.use { if (it.moveToFirst()) it.getString(0) else null }
}.getOrNull() ?: number

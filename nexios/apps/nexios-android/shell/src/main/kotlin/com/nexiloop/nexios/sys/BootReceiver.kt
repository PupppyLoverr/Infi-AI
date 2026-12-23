package com.nexiloop.nexios.sys

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent

/** The application class starts the shell; this only makes sure the process exists after boot. */
class BootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        context.startService(Intent(context, ShellService::class.java))
    }
}

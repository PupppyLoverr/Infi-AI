package com.nexiloop.nexios

import android.app.Application
import android.content.Intent
import com.nexiloop.nexios.apps.ai.Ai
import com.nexiloop.nexios.sys.Hidden
import com.nexiloop.nexios.sys.ShellService

class NexiApp : Application() {
    override fun onCreate() {
        super.onCreate()
        instance = this
        Hidden.tryOr(Unit) { Ai.sync(this) }
        try {
            startService(Intent(this, ShellService::class.java))
        } catch (e: IllegalStateException) {
            // Only when sideloaded as a normal app; the system image runs the shell as a persistent process.
            android.util.Log.w("NexiShell", "shell start deferred", e)
        }
    }

    companion object {
        lateinit var instance: NexiApp
            private set
    }
}

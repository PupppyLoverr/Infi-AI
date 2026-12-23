package com.nexiloop.nexios.sys

import android.app.KeyguardManager
import android.content.Context
import android.content.Intent
import com.nexiloop.nexios.lock.LockActivity

/** Puts the NexiOS lock screen in front of the platform keyguard whenever the device locks. */
object LockLauncher {
    fun onScreenOff(context: Context) = launch(context)

    fun onBoot(context: Context) {
        if (context.getSystemService(KeyguardManager::class.java).isKeyguardLocked) launch(context)
    }

    /**
     * The keyguard only learns that a lock screen covers it once it is running. One opened earlier in the
     * boot is drawn under the platform lock screen, so it is opened afresh when the boot finishes.
     */
    fun onBootCompleted(context: Context) {
        if (!context.getSystemService(KeyguardManager::class.java).isKeyguardLocked) return
        LockActivity.current?.get()?.finish()
        android.os.Handler(android.os.Looper.getMainLooper()).postDelayed({ onBoot(context) }, 400)
    }

    private fun launch(context: Context) {
        Hidden.tryOr(Unit) {
            context.startActivity(
                Intent(context, LockActivity::class.java)
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_NO_ANIMATION or Intent.FLAG_ACTIVITY_SINGLE_TOP),
            )
        }
    }
}

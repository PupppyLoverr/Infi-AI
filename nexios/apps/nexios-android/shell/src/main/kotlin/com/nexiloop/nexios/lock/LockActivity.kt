package com.nexiloop.nexios.lock

import android.app.KeyguardManager
import android.os.Bundle
import android.text.format.DateFormat
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.animation.core.Animatable
import androidx.compose.foundation.gestures.Orientation
import androidx.compose.foundation.gestures.draggable
import androidx.compose.ui.input.nestedscroll.nestedScroll
import androidx.compose.foundation.gestures.rememberDraggableState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Box
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.graphics.drawscope.clipPath
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.painterResource
import androidx.compose.foundation.Image
import com.nexiloop.nexios.R
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp
import androidx.compose.foundation.background
import com.nexiloop.nexios.sys.Media
import com.nexiloop.nexios.sys.NotifStore
import com.nexiloop.nexios.sys.NotificationCard
import com.nexiloop.nexios.sys.Sys
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Motion
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.T
import kotlinx.coroutines.launch
import java.util.Date

/**
 * The NexiOS lock screen. It is shown over the platform keyguard, which stays responsible for
 * authentication: swiping up asks the keyguard to dismiss, and it prompts for the PIN if one is set.
 */
class LockActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setShowWhenLocked(true)
        current = java.lang.ref.WeakReference(this)
        setContent {
            androidx.activity.compose.BackHandler { }
            NexiTheme(dark = true) {
                LockScreen({ unlock() }, { unlock(it) }, { unlock { startActivity(android.content.Intent(this, LockEditActivity::class.java)) } })
            }
        }
    }

    override fun onResume() {
        super.onResume()
        if (!getSystemService(KeyguardManager::class.java).isKeyguardLocked) finish()
    }

    companion object {
        var current: java.lang.ref.WeakReference<LockActivity>? = null
    }

    private fun unlock(then: (() -> Unit)? = null) {
        val km = getSystemService(KeyguardManager::class.java)
        if (!km.isKeyguardLocked) {
            finish()
            then?.invoke()
            return
        }
        km.requestDismissKeyguard(this, object : KeyguardManager.KeyguardDismissCallback() {
            override fun onDismissSucceeded() {
                then?.invoke()
                finish()
                overridePendingTransition(0, android.R.anim.fade_out)
            }
        })
    }

}

@Composable
private fun LockScreen(onUnlock: () -> Unit, onUnlockThen: (() -> Unit) -> Unit, onEdit: () -> Unit) {
    val ctx = LocalContext.current
    val offset = remember { Animatable(0f) }
    val scope = rememberCoroutineScope()
    val drag = rememberDraggableState { d -> scope.launch { offset.snapTo((offset.value + d).coerceAtMost(0f)) } }
    suspend fun release(v: Float) {
        if (offset.value < -260f || v < -900f) {
            onUnlock()
            offset.animateTo(0f, Motion.smooth())
        } else offset.animateTo(0f, Motion.bouncy())
    }
    // The notification list sits inside the swipe area: whatever scroll it does not use moves the lock screen.
    val nested = remember {
        object : androidx.compose.ui.input.nestedscroll.NestedScrollConnection {
            override fun onPreScroll(available: androidx.compose.ui.geometry.Offset, source: androidx.compose.ui.input.nestedscroll.NestedScrollSource): androidx.compose.ui.geometry.Offset {
                if (offset.value < 0f && available.y > 0f) { drag.dispatchRawDelta(available.y); return available }
                return androidx.compose.ui.geometry.Offset.Zero
            }
            override fun onPostScroll(consumed: androidx.compose.ui.geometry.Offset, available: androidx.compose.ui.geometry.Offset, source: androidx.compose.ui.input.nestedscroll.NestedScrollSource): androidx.compose.ui.geometry.Offset {
                if (available.y < 0f && source == androidx.compose.ui.input.nestedscroll.NestedScrollSource.UserInput) { drag.dispatchRawDelta(available.y); return available }
                return androidx.compose.ui.geometry.Offset.Zero
            }
            override suspend fun onPreFling(available: androidx.compose.ui.unit.Velocity): androidx.compose.ui.unit.Velocity {
                if (offset.value < 0f) { release(available.y); return available }
                return androidx.compose.ui.unit.Velocity.Zero
            }
        }
    }
    val config = LocalConfiguration.current
    val short = config.screenHeightDp < 520
    val depth = LockStyle.depth && !short && config.screenHeightDp > config.screenWidthDp * 1.75f
    Box(
        Modifier
            .fillMaxSize()
            .nestedScroll(nested)
            .draggable(drag, Orientation.Vertical, onDragStopped = { v -> release(v) }),
    ) {
        val summit = if (depth) painterResource(R.drawable.wall_peak) else null
        if (summit != null) Image(summit, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
        Column(
            Modifier
                .fillMaxSize()
                .graphicsLayer {
                    translationY = offset.value * 0.6f
                    alpha = 1f - (-offset.value / 900f).coerceIn(0f, 0.85f)
                }
                .statusBarsPadding()
                .navigationBarsPadding(),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Box(Modifier.height(when {
                short -> 6.dp
                depth -> (config.screenHeightDp * .37f - config.screenWidthDp.coerceAtMost(640) * .46f - 87).coerceAtLeast(18f).dp
                else -> 22.dp
            }))
            if (!short) Icon(Icons.Lock, Color.White, 17.dp, Modifier.padding(bottom = 10.dp))
            LockClock(Modifier.pointerInput(Unit) { detectTapGestures(onLongPress = { onEdit() }) })
            val show = android.provider.Settings.Secure.getInt(ctx.contentResolver, "lock_screen_show_notifications", 1) != 0
            val secure = ctx.getSystemService(KeyguardManager::class.java).isDeviceSecure ||
                android.provider.Settings.Secure.getInt(ctx.contentResolver, "lock_screen_allow_private_notifications", 1) == 0
            val list = com.nexiloop.nexios.sys.visible(NotifStore.items).filter {
                show && it.isClearable && it.notification.visibility != android.app.Notification.VISIBILITY_SECRET &&
                    it.notification.extras.getCharSequence(android.app.Notification.EXTRA_TITLE) != null
            }
            if (LockStyle.notif == 0 && !secure) LazyColumn(
                Modifier.weight(1f).widthIn(max = 480.dp).fillMaxWidth(),
                contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 18.dp, bottom = if (short) 8.dp else 78.dp),
                verticalArrangement = Arrangement.spacedBy(7.dp, Alignment.Bottom),
            ) {
                items(list.take(6), key = { it.key }) { sbn -> NotificationCard(sbn, onOpen = onUnlock) }
            } else Box(Modifier.weight(1f).fillMaxWidth(), Alignment.BottomCenter) {
                // Icons only: which apps have something waiting, without showing what it says.
                if (LockStyle.notif != 2) androidx.compose.foundation.layout.Row(Modifier.padding(bottom = 16.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    list.distinctBy { it.packageName }.take(7).forEach { sbn ->
                        Box(Modifier.size(34.dp).clip(CircleShape).background(Color.White.copy(alpha = 0.2f)), Alignment.Center) {
                            val bmp = com.nexiloop.nexios.ui.Images.app(sbn.packageName)
                            if (bmp != null) androidx.compose.foundation.Image(bmp, null, Modifier.size(22.dp).clip(CircleShape)) else Icon(Icons.Bell, Color.White, 16.dp)
                        }
                    }
                }
            }
            Box(Modifier.padding(bottom = 16.dp), Alignment.Center) {
                LockShortcuts { s -> if (s.needsUnlock) onUnlockThen { s.run?.invoke(ctx) } else s.run?.invoke(ctx) }
                T("Swipe up to unlock", Nexi.type.label, Color.White.copy(alpha = 0.92f))
            }
        }
        if (summit != null) {
            Image(summit, null, Modifier.fillMaxSize().drawWithContent {
                // Summit's ridgeline in the source wallpaper, transformed with the same centre crop.
                val k = maxOf(size.width / 410, size.height / 820)
                val x = (size.width - 410 * k) / 2
                val y = (size.height - 820 * k) / 2
                val ridge = Path().apply {
                    moveTo(x + 156*k, y + 340*k)
                    lineTo(x + 175*k, y + 324*k)
                    lineTo(x + 193*k, y + 305*k)
                    lineTo(x + 207*k, y + 287*k)
                    lineTo(x + 214*k, y + 285*k)
                    lineTo(x + 236*k, y + 303*k)
                    lineTo(x + 254*k, y + 340*k)
                    close()
                }
                clipPath(ridge) { this@drawWithContent.drawContent() }
            }, contentScale = ContentScale.Crop)
        }
    }
}

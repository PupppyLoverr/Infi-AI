package com.nexiloop.nexios.sys

import android.content.ComponentName
import android.content.Context
import android.graphics.Bitmap
import android.media.MediaMetadata
import android.media.session.MediaController
import android.media.session.MediaSessionManager
import android.media.session.PlaybackState
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import com.nexiloop.nexios.sys.Hidden.tryOr

/** The current media session on the device: what is playing, and transport controls for it. */
object Media {
    var active by mutableStateOf(false); private set
    var playing by mutableStateOf(false); private set
    var title by mutableStateOf(""); private set
    var artist by mutableStateOf(""); private set
    var art by mutableStateOf<ImageBitmap?>(null); private set
    var pkg by mutableStateOf(""); private set
    var duration by mutableLongStateOf(0L); private set
    private var posBase = 0L
    private var posTime = 0L
    private var speed = 0f

    private var controller: MediaController? = null
    private val main = Handler(Looper.getMainLooper())
    private lateinit var ctx: Context

    private val callback = object : MediaController.Callback() {
        override fun onPlaybackStateChanged(state: PlaybackState?) = read()
        override fun onMetadataChanged(metadata: MediaMetadata?) = read()
        override fun onSessionDestroyed() = pick(sessions())
    }

    fun start(context: Context) {
        ctx = context.applicationContext
        val msm = ctx.getSystemService(MediaSessionManager::class.java)
        tryOr(Unit) {
            msm.addOnActiveSessionsChangedListener({ list -> pick(list.orEmpty()) }, ComponentName(ctx, NotifService::class.java), main)
            pick(sessions())
        }
    }

    private fun sessions(): List<MediaController> = tryOr(emptyList()) {
        ctx.getSystemService(MediaSessionManager::class.java)
            .getActiveSessions(ComponentName(ctx, NotifService::class.java))
    }

    private fun pick(list: List<MediaController>) {
        val next = list.firstOrNull { it.playbackState?.state == PlaybackState.STATE_PLAYING } ?: list.firstOrNull()
        if (next?.sessionToken != controller?.sessionToken) {
            controller?.unregisterCallback(callback)
            controller = next
            next?.registerCallback(callback, main)
        }
        read()
    }

    private fun read() {
        val c = controller
        val meta = c?.metadata
        val state = c?.playbackState
        active = c != null && meta != null && state != null && state.state != PlaybackState.STATE_NONE && state.state != PlaybackState.STATE_STOPPED
        playing = state?.state == PlaybackState.STATE_PLAYING || state?.state == PlaybackState.STATE_BUFFERING
        title = meta?.getString(MediaMetadata.METADATA_KEY_DISPLAY_TITLE) ?: meta?.getString(MediaMetadata.METADATA_KEY_TITLE).orEmpty()
        artist = meta?.getString(MediaMetadata.METADATA_KEY_ARTIST) ?: meta?.getString(MediaMetadata.METADATA_KEY_ALBUM_ARTIST).orEmpty()
        val bmp: Bitmap? = meta?.getBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART)
            ?: meta?.getBitmap(MediaMetadata.METADATA_KEY_ART)
            ?: meta?.getBitmap(MediaMetadata.METADATA_KEY_DISPLAY_ICON)
        art = bmp?.let { scaled(it).asImageBitmap() }
        pkg = c?.packageName.orEmpty()
        duration = meta?.getLong(MediaMetadata.METADATA_KEY_DURATION) ?: 0L
        posBase = state?.position ?: 0L
        posTime = state?.lastPositionUpdateTime ?: SystemClock.elapsedRealtime()
        speed = if (playing) state?.playbackSpeed ?: 1f else 0f
    }

    private fun scaled(b: Bitmap): Bitmap {
        val max = 320
        if (b.width <= max && b.height <= max) return b
        val f = max.toFloat() / maxOf(b.width, b.height)
        return Bitmap.createScaledBitmap(b, (b.width * f).toInt(), (b.height * f).toInt(), true)
    }

    fun position(): Long {
        val p = posBase + ((SystemClock.elapsedRealtime() - posTime) * speed).toLong()
        return if (duration > 0) p.coerceIn(0, duration) else p.coerceAtLeast(0)
    }

    fun toggle() { controller?.transportControls?.let { if (playing) it.pause() else it.play() } }
    fun next() { controller?.transportControls?.skipToNext() }
    fun previous() { controller?.transportControls?.skipToPrevious() }
    fun seekTo(ms: Long) { controller?.transportControls?.seekTo(ms) }
    fun open() { tryOr(Unit) { controller?.sessionActivity?.send() } }
}

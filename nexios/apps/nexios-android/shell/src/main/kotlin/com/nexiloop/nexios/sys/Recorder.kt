package com.nexiloop.nexios.sys

import android.app.Notification
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.ContentValues
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.graphics.drawable.Icon
import android.hardware.display.DisplayManager
import android.hardware.display.VirtualDisplay
import android.media.MediaRecorder
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.provider.MediaStore
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.sys.Hidden.tryOr
import com.nexiloop.nexios.ui.Icons
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/** Screen recording: mirrors the display into a video encoder and saves the result to Movies/Recordings. */
object Recorder {
    var since by mutableStateOf(0L); private set
    val running get() = since != 0L

    private const val STOP = "com.nexiloop.nexios.STOP_RECORDING"
    private const val ID = "nexi.recording"
    private var recorder: MediaRecorder? = null
    private var display: VirtualDisplay? = null
    private var target: Uri? = null
    private var fd: ParcelFileDescriptor? = null
    private var registered = false

    fun toggle(ctx: Context) = if (running) stop(ctx) else start(ctx)

    fun start(context: Context, microphone: Boolean = false) {
        val ctx = context.applicationContext
        if (running) return
        if (!registered) {
            registered = true
            ctx.registerReceiver(object : BroadcastReceiver() {
                override fun onReceive(c: Context, i: Intent) = stop(c)
            }, IntentFilter(STOP), Context.RECEIVER_NOT_EXPORTED)
        }
        val dm = ctx.getSystemService(DisplayManager::class.java)
        val m = android.util.DisplayMetrics().also { @Suppress("DEPRECATION") dm.getDisplay(0).getRealMetrics(it) }
        // Encoders want even sizes; cap the long side at 1920 to keep files and encoder load reasonable.
        val scale = minOf(1f, 1920f / maxOf(m.widthPixels, m.heightPixels))
        val w = (m.widthPixels * scale).toInt() / 2 * 2
        val h = (m.heightPixels * scale).toInt() / 2 * 2
        val mic = microphone && ctx.checkSelfPermission(android.Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED && !Privacy.micBlocked
        val name = "Screen_" + SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US).format(Date()) + ".mp4"
        val ok = tryOr(false) {
            val uri = ctx.contentResolver.insert(
                MediaStore.Video.Media.EXTERNAL_CONTENT_URI,
                ContentValues().apply {
                    put(MediaStore.Video.Media.DISPLAY_NAME, name)
                    put(MediaStore.Video.Media.MIME_TYPE, "video/mp4")
                    put(MediaStore.Video.Media.RELATIVE_PATH, "Movies/Recordings")
                    put(MediaStore.Video.Media.IS_PENDING, 1)
                },
            )!!
            target = uri
            fd = ctx.contentResolver.openFileDescriptor(uri, "rw")!!
            val r = MediaRecorder(ctx).apply {
                if (mic) setAudioSource(MediaRecorder.AudioSource.MIC)
                setVideoSource(MediaRecorder.VideoSource.SURFACE)
                setOutputFormat(MediaRecorder.OutputFormat.MPEG_4)
                setVideoEncoder(MediaRecorder.VideoEncoder.H264)
                if (mic) { setAudioEncoder(MediaRecorder.AudioEncoder.AAC); setAudioEncodingBitRate(128_000); setAudioSamplingRate(44_100) }
                setVideoSize(w, h)
                setVideoFrameRate(30)
                setVideoEncodingBitRate(8_000_000)
                setOutputFile(fd!!.fileDescriptor)
                prepare()
            }
            recorder = r
            // PUBLIC | AUTO_MIRROR: allowed without a projection prompt because the shell holds CAPTURE_VIDEO_OUTPUT.
            display = dm.createVirtualDisplay("NexiRecorder", w, h, (m.densityDpi * scale).toInt(), r.surface,
                DisplayManager.VIRTUAL_DISPLAY_FLAG_PUBLIC or DisplayManager.VIRTUAL_DISPLAY_FLAG_AUTO_MIRROR)
            r.start()
            true
        }
        if (!ok) {
            cleanup(ctx, keep = false)
            Island.flash(IslandItem("rec", IslandKind.Event, Icons.Record, "Couldn't start recording"))
            return
        }
        since = System.currentTimeMillis()
        val stop = PendingIntent.getBroadcast(ctx, 0, Intent(STOP).setPackage(ctx.packageName), PendingIntent.FLAG_IMMUTABLE)
        Island.put(
            IslandItem(
                ID, IslandKind.Recording, Icons.Record, "Recording screen", if (mic) "With microphone" else "No sound",
                chronoBase = since,
                actions = listOf(Notification.Action.Builder(Icon.createWithResource(ctx, android.R.drawable.ic_media_pause), "Stop", stop).build()),
            ),
        )
    }

    fun stop(context: Context) {
        val ctx = context.applicationContext
        if (!running) return
        since = 0
        Island.remove(ID)
        val good = tryOr(false) { recorder?.stop(); true }
        cleanup(ctx, keep = good)
        Island.flash(IslandItem("rec", IslandKind.Event, Icons.Record, if (good) "Recording saved" else "Recording failed", if (good) "Movies/Recordings" else ""), 3000)
    }

    private fun cleanup(ctx: Context, keep: Boolean) {
        tryOr(Unit) { display?.release() }
        tryOr(Unit) { recorder?.release() }
        tryOr(Unit) { fd?.close() }
        display = null; recorder = null; fd = null
        target?.let { uri ->
            tryOr(Unit) {
                if (keep) ctx.contentResolver.update(uri, ContentValues().apply { put(MediaStore.Video.Media.IS_PENDING, 0) }, null, null)
                else ctx.contentResolver.delete(uri, null, null)
            }
        }
        target = null
    }
}

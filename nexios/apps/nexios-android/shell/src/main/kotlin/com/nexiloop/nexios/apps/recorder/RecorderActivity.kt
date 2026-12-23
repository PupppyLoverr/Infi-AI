package com.nexiloop.nexios.apps.recorder

import android.Manifest
import android.content.ContentUris
import android.content.ContentValues
import android.content.Intent
import android.content.pm.PackageManager
import android.media.MediaPlayer
import android.media.MediaRecorder
import android.net.Uri
import android.os.Bundle
import android.os.Environment
import android.os.SystemClock
import android.provider.MediaStore
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.apps.settings.Confirm
import com.nexiloop.nexios.sys.Privacy
import com.nexiloop.nexios.ui.*
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter
import kotlin.math.sqrt

private data class Clip(val uri: Uri, val name: String, val duration: Long)
private val audio = MediaStore.Audio.Media.EXTERNAL_CONTENT_URI
private val folder = "${Environment.DIRECTORY_RECORDINGS}/Nexi/"
private fun elapsed(ms: Long) = "%02d:%02d".format(ms / 60000, ms / 1000 % 60)

class RecorderActivity : ComponentActivity() {
    private var recorder by mutableStateOf<MediaRecorder?>(null)
    private var pending: Uri? = null
    private var started = 0L
    private var accumulated = 0L
    private var paused by mutableStateOf(false)
    private var time by mutableLongStateOf(0L)
    private val samples = mutableStateListOf<Float>()
    private var player: MediaPlayer? = null
    private var playing by mutableStateOf<Uri?>(null)
    private var message by mutableStateOf("")
    private var revision by mutableIntStateOf(0)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { NexiTheme { Recordings() } }
    }

    private fun stopPlaying() {
        player?.release()
        player = null
        playing = null
    }

    private fun play(clip: Clip) {
        val stop = playing == clip.uri
        stopPlaying()
        if (stop) return
        try {
            val media = MediaPlayer()
            player = media
            playing = clip.uri
            media.setDataSource(this, clip.uri)
            media.setOnPreparedListener { if (it === player) it.start() }
            media.setOnCompletionListener { if (it === player) stopPlaying() }
            media.setOnErrorListener { p, _, _ ->
                if (p === player) { stopPlaying(); message = "Couldn’t play recording" }
                true
            }
            media.prepareAsync()
        } catch (_: Exception) { stopPlaying(); message = "Couldn’t open recording" }
    }

    private fun start() {
        if (recorder != null) return
        if (Privacy.micBlocked) { message = "Turn on microphone access in Privacy"; return }
        stopPlaying()
        val name = LocalDateTime.now().format(DateTimeFormatter.ofPattern("'Voice' yyyy-MM-dd HH.mm.ss"))
        val r = MediaRecorder(this)
        try {
            val uri = checkNotNull(contentResolver.insert(audio, ContentValues().apply {
                put(MediaStore.Audio.Media.DISPLAY_NAME, "$name.m4a")
                put(MediaStore.Audio.Media.MIME_TYPE, "audio/mp4")
                put(MediaStore.Audio.Media.RELATIVE_PATH, folder)
                put(MediaStore.Audio.Media.IS_PENDING, 1)
            }))
            pending = uri
            checkNotNull(contentResolver.openFileDescriptor(uri, "w")).use {
                r.setAudioSource(MediaRecorder.AudioSource.MIC)
                r.setOutputFormat(MediaRecorder.OutputFormat.MPEG_4)
                r.setAudioEncoder(MediaRecorder.AudioEncoder.AAC)
                r.setAudioSamplingRate(44100)
                r.setAudioEncodingBitRate(128000)
                r.setOutputFile(it.fileDescriptor)
                r.prepare()
            }
            r.start()
            started = SystemClock.elapsedRealtime()
            accumulated = 0L
            time = 0L
            paused = false
            samples.clear()
            message = ""
            recorder = r
        } catch (_: Exception) {
            r.release()
            pending?.let { runCatching { contentResolver.delete(it, null, null) } }
            pending = null
            message = "Couldn’t start recording. Check microphone and storage."
        }
    }

    private fun toggle() {
        val r = recorder ?: return
        try {
            if (paused) { r.resume(); started = SystemClock.elapsedRealtime() }
            else { r.pause(); accumulated += SystemClock.elapsedRealtime() - started }
            paused = !paused
        } catch (_: Exception) { finishRecording() }
    }

    private fun finishRecording() {
        val r = recorder ?: return
        recorder = null
        val uri = pending
        pending = null
        try {
            r.stop()
            checkNotNull(uri)
            check(contentResolver.update(uri, ContentValues().apply {
                put(MediaStore.Audio.Media.IS_PENDING, 0)
            }, null, null) == 1)
            revision++
            message = "Saved to Recordings/Nexi"
        } catch (_: Exception) {
            uri?.let { runCatching { contentResolver.delete(it, null, null) } }
            message = "Couldn’t save. Try a longer recording."
        } finally { r.release() }
    }

    override fun onStop() {
        finishRecording()
        stopPlaying()
        super.onStop()
    }

    private fun listRecordings() = buildList {
        contentResolver.query(audio, arrayOf("_id", "_display_name", "duration"),
            "relative_path=? AND owner_package_name=?", arrayOf(folder, packageName), "date_added DESC")?.use { c ->
            while (c.moveToNext()) add(Clip(ContentUris.withAppendedId(audio, c.getLong(0)), c.getString(1).removeSuffix(".m4a"), c.getLong(2)))
        }
    }

    @Composable
    private fun Recordings() {
        val c = Nexi.colors
        val red = Color(0xFFFF464B)
        val permission = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) {
            if (it) start() else message = "Microphone permission required"
        }
        val clips by produceState(emptyList<Clip>(), revision) {
            value = withContext(Dispatchers.IO) { listRecordings() }
        }
        var deleting by remember { mutableStateOf<Clip?>(null) }
        val active = recorder != null
        LaunchedEffect(recorder, paused) {
            val r = recorder ?: return@LaunchedEffect
            while (!paused && recorder === r) {
                time = accumulated + SystemClock.elapsedRealtime() - started
                if (samples.size >= 68) samples.removeAt(0)
                samples.add(sqrt(runCatching { r.maxAmplitude }.getOrDefault(0) / 32768f))
                delay(70)
            }
        }
        BoxWithConstraints(Modifier.fillMaxSize().background(c.bg).systemBarsPadding().padding(18.dp), Alignment.TopCenter) {
            val compact = maxHeight < 495.dp
            Column(Modifier.widthIn(max = 600.dp).fillMaxSize(), horizontalAlignment = Alignment.CenterHorizontally) {
                T("Recorder", Nexi.type.display, modifier = Modifier.fillMaxWidth().padding(top = if (compact) 0.dp else 44.dp, bottom = 16.dp))
                Box(Modifier.fillMaxWidth().weight(1f)) { LazyColumn(Modifier.fillMaxWidth().clip(Squircle(24.dp)).background(c.surface)) {
                    if (clips.isEmpty()) item { T("Recordings will appear here", Nexi.type.body, c.textDim, Modifier.padding(22.dp)) }
                    items(clips, key = { it.uri.toString() }) { clip ->
                        Row(Modifier.fillMaxWidth().padding(12.dp), verticalAlignment = Alignment.CenterVertically) {
                            RoundButton(if (playing == clip.uri) Icons.Pause else Icons.Play, c.surface, if (playing == clip.uri) red else c.text, 42.dp) {
                                if (!active) play(clip)
                            }
                            Column(Modifier.weight(1f).padding(start = 12.dp)) {
                                T(clip.name, Nexi.type.body, maxLines = 1)
                                T(elapsed(clip.duration), Nexi.type.caption, c.textDim)
                            }
                            RoundButton(Icons.Share, c.surface, c.text, 44.dp) {
                                startActivity(Intent.createChooser(Intent(Intent.ACTION_SEND).setType("audio/mp4")
                                    .putExtra(Intent.EXTRA_STREAM, clip.uri).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION), null))
                            }
                            RoundButton(Icons.Trash, c.surface, c.textDim, 44.dp) { deleting = clip }
                        }
                    }
                }
                }
                T(elapsed(time), Nexi.type.display.copy(fontSize = if (compact) 32.sp else 62.sp, lineHeight = if (compact) 38.sp else 70.sp),
                    modifier = Modifier.padding(top = if (compact) 4.dp else 36.dp))
                if (!compact) Canvas(Modifier.fillMaxWidth().height(118.dp)) {
                    val step = size.width / 68f
                    for (i in 0..67) {
                        val x = (i + .5f) * step
                        val amp = 3.dp.toPx() + (samples.getOrNull(i - 68 + samples.size) ?: 0f) * size.height * .43f
                        drawLine(c.accent, Offset(x, center.y - amp), Offset(x, center.y + amp), step * .52f, StrokeCap.Round)
                    }
                }
                T(if (active) if (paused) "Paused" else "Recording · saves when you leave" else message.ifEmpty { "Tap to record" },
                    Nexi.type.label, c.textDim)
                Row(Modifier.padding(vertical = if (compact) 4.dp else 30.dp), horizontalArrangement = Arrangement.spacedBy(22.dp),
                    verticalAlignment = Alignment.CenterVertically) {
                    if (active) Spacer(Modifier.width(50.dp))
                    RoundButton(if (active) Icons.Record else Icons.Mic, red, Color.White, if (compact) 54.dp else 76.dp) {
                        when {
                            active -> finishRecording()
                            checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED -> start()
                            else -> permission.launch(Manifest.permission.RECORD_AUDIO)
                        }
                    }
                    if (active) RoundButton(if (paused) Icons.Play else Icons.Pause, c.surface, c.text, 50.dp, ::toggle)
                }
            }
            deleting?.let { clip ->
                Confirm("Delete recording?", clip.name, "Delete", { deleting = null }) {
                    if (playing == clip.uri) stopPlaying()
                    if (runCatching { contentResolver.delete(clip.uri, null, null) }.getOrDefault(0) == 0) message = "Couldn’t delete recording"
                    revision++
                    deleting = null
                }
            }
        }
    }
}

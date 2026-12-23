package com.nexiloop.nexios.apps.space

import android.Manifest
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.content.pm.PackageManager
import android.graphics.BitmapFactory
import android.media.MediaPlayer
import android.media.MediaRecorder
import android.net.Uri
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.staggeredgrid.LazyVerticalStaggeredGrid
import androidx.compose.foundation.lazy.staggeredgrid.StaggeredGridCells
import androidx.compose.foundation.lazy.staggeredgrid.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.ui.Empty
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiIcon
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.RoundButton
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

class SpaceActivity : ComponentActivity() {
    private var open by mutableStateOf<Long?>(null)
    private var recorder: MediaRecorder? = null
    private var recordingId = 0L
    private var recordingSince by mutableStateOf(0L)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        Space.load()
        if (savedInstanceState == null) handle(intent)
        setContent {
            NexiTheme {
                SpaceApp(open, { open = it }, recordingSince, ::toggleRecording)
            }
        }
    }

    override fun onNewIntent(intent: Intent) { super.onNewIntent(intent); handle(intent) }

    /** Text, links and pictures shared from other apps are saved here. */
    private fun handle(intent: Intent) {
        if (intent.action != Intent.ACTION_SEND) return
        val id = Space.newId()
        val stream = intent.getParcelableExtra(Intent.EXTRA_STREAM, Uri::class.java)
        val text = intent.getStringExtra(Intent.EXTRA_TEXT).orEmpty()
        val subject = intent.getStringExtra(Intent.EXTRA_SUBJECT).orEmpty()
        if (stream != null) {
            val ok = runCatching {
                contentResolver.openInputStream(stream)!!.use { input -> File(Space.dir, "$id.jpg").outputStream().use { input.copyTo(it) } }
            }.isSuccess
            if (ok) Space.add(SpaceItem(id, SpaceKind.Screen, subject.ifBlank { "Picture" }, text, image = "$id.jpg"))
        } else if (text.isNotBlank()) {
            val url = Space.firstLink(text)
            val title = subject.ifBlank { if (url.isNotEmpty()) Uri.parse(url).host.orEmpty().removePrefix("www.") else text.lineSequence().first().take(60) }
            Space.add(SpaceItem(id, if (url.isNotEmpty()) SpaceKind.Link else SpaceKind.Note, title, text, url))
        }
    }

    private fun toggleRecording() {
        val r = recorder
        if (r != null) {
            val seconds = ((System.currentTimeMillis() - recordingSince) / 1000).toInt()
            val ok = runCatching { r.stop() }.isSuccess
            r.release()
            recorder = null
            recordingSince = 0
            val name = "$recordingId.m4a"
            if (ok && seconds >= 1) {
                Space.add(SpaceItem(recordingId, SpaceKind.Voice, "Voice note, " + SimpleDateFormat("d MMM HH:mm", Locale.getDefault()).format(Date()), audio = name, seconds = seconds))
            } else File(Space.dir, name).delete()
            return
        }
        if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(arrayOf(Manifest.permission.RECORD_AUDIO), 1)
            return
        }
        recordingId = Space.newId()
        runCatching {
            recorder = MediaRecorder(this).apply {
                setAudioSource(MediaRecorder.AudioSource.MIC)
                setOutputFormat(MediaRecorder.OutputFormat.MPEG_4)
                setAudioEncoder(MediaRecorder.AudioEncoder.AAC)
                setAudioEncodingBitRate(96_000)
                setAudioSamplingRate(44_100)
                setOutputFile(File(Space.dir, "$recordingId.m4a").absolutePath)
                prepare()
                start()
            }
            recordingSince = System.currentTimeMillis()
        }.onFailure { recorder?.release(); recorder = null }
    }

    override fun onStop() {
        super.onStop()
        if (recorder != null) toggleRecording()
    }
}

private fun stamp(ms: Long): String {
    val d = System.currentTimeMillis() - ms
    return when {
        d < 60_000 -> "Just now"
        d < 3_600_000 -> "${d / 60_000} min ago"
        d < 86_400_000 -> "${d / 3_600_000} h ago"
        else -> SimpleDateFormat("d MMM", Locale.getDefault()).format(Date(ms))
    }
}

private fun clock(s: Int) = "%d:%02d".format(s / 60, s % 60)

private fun glyph(k: SpaceKind): NexiIcon = when (k) {
    SpaceKind.Screen -> Icons.Image
    SpaceKind.Link -> Icons.Link
    SpaceKind.Note -> Icons.Note
    SpaceKind.Voice -> Icons.Mic
}

@Composable
private fun rememberImage(name: String, sample: Int): ImageBitmap? {
    var bmp by remember(name) { mutableStateOf<ImageBitmap?>(null) }
    LaunchedEffect(name) {
        if (name.isNotEmpty()) bmp = withContext(Dispatchers.IO) {
            runCatching {
                BitmapFactory.decodeFile(File(Space.dir, name).absolutePath, BitmapFactory.Options().apply { inSampleSize = sample })?.asImageBitmap()
            }.getOrNull()
        }
    }
    return bmp
}

@Composable
private fun SpaceApp(open: Long?, onOpen: (Long?) -> Unit, recordingSince: Long, onRecord: () -> Unit) {
    val c = Nexi.colors
    var filter by remember { mutableStateOf<Any?>(null) }
    var query by remember { mutableStateOf("") }
    var writing by remember { mutableStateOf(false) }
    val item = open?.let { id -> Space.all.firstOrNull { it.id == id } }
    BackHandler(item != null || writing) { if (writing) writing = false else onOpen(null) }
    Box(Modifier.fillMaxSize().background(c.bg)) {
        when {
            item != null -> Detail(item) { onOpen(null) }
            writing -> Writer { writing = false }
            else -> {
                val q = query.trim()
                val shown = Space.all.filter {
                    (filter == null || it.kind == filter || filter in it.topics) &&
                        (q.isEmpty() || it.title.contains(q, true) || it.text.contains(q, true) || it.app.contains(q, true))
                }
                Column(Modifier.fillMaxSize().statusBarsPadding()) {
                    T("Nexi Space", Nexi.type.display, modifier = Modifier.padding(start = 20.dp, top = com.nexiloop.nexios.ui.appTitleInset, bottom = 10.dp))
                    Row(
                        Modifier.padding(horizontal = 16.dp).fillMaxWidth().height(48.dp).clip(CircleShape).background(c.surface).padding(horizontal = 16.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Icon(Icons.Search, c.textDim, 20.dp)
                        Box(Modifier.weight(1f).padding(start = 10.dp)) {
                            if (query.isEmpty()) T("Search everything you saved", Nexi.type.body, c.textFaint)
                            BasicTextField(query, { query = it }, Modifier.fillMaxWidth(), singleLine = true, textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = SolidColor(c.accent))
                        }
                    }
                    Row(Modifier.padding(top = 12.dp, bottom = 6.dp).horizontalScroll(rememberScrollState()).padding(horizontal = 16.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        Chip("All", filter == null) { filter = null }
                        SpaceKind.entries.forEach { k -> if (Space.all.any { it.kind == k }) Chip(k.label, filter == k) { filter = k } }
                        SpaceTopic.entries.forEach { t -> if (Space.all.any { t in it.topics }) Chip(t.label, filter == t) { filter = t } }
                    }
                    when {
                        Space.all.isEmpty() -> Empty(Icons.Layers, "Nothing saved yet", "Press and hold the bar at the bottom of any app to save its screen")
                        shown.isEmpty() -> Empty(Icons.Search, "Nothing found", "Try another word or filter")
                        else -> LazyVerticalStaggeredGrid(
                            StaggeredGridCells.Adaptive(330.dp), Modifier.fillMaxSize(),
                            contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 6.dp, bottom = 130.dp),
                            horizontalArrangement = Arrangement.spacedBy(10.dp), verticalItemSpacing = 10.dp,
                        ) { items(shown, key = { it.id }) { Card(it) { onOpen(it.id) } } }
                    }
                }
                Row(
                    Modifier.align(Alignment.BottomCenter).navigationBarsPadding().padding(bottom = 12.dp)
                        .clip(CircleShape).background(c.surface).padding(8.dp),
                    horizontalArrangement = Arrangement.spacedBy(14.dp), verticalAlignment = Alignment.CenterVertically,
                ) {
                    if (recordingSince == 0L) {
                        RoundButton(Icons.Edit, c.surfaceHigh, c.text, 52.dp) { writing = true }
                        RoundButton(Icons.Mic, c.accent, c.onAccent, 52.dp, onRecord)
                    } else {
                        var now by remember { mutableIntStateOf(0) }
                        LaunchedEffect(recordingSince) { while (true) { now = ((System.currentTimeMillis() - recordingSince) / 1000).toInt(); delay(250) } }
                        PillButton("Stop  ·  ${clock(now)}", c.danger, Color.White, onClick = onRecord)
                    }
                }
            }
        }
    }
}

@Composable
private fun Chip(text: String, on: Boolean, onClick: () -> Unit) {
    val c = Nexi.colors
    Box(
        Modifier.height(36.dp).clip(CircleShape).background(if (on) c.accent else c.surfaceHigh).pressable(onClick = onClick).padding(horizontal = 16.dp),
        contentAlignment = Alignment.Center,
    ) { T(text, Nexi.type.label, if (on) c.onAccent else c.text) }
}

@Composable
private fun Card(item: SpaceItem, onClick: () -> Unit) {
    val c = Nexi.colors
    Column(Modifier.fillMaxWidth().clip(RoundedCornerShape(22.dp)).background(c.surface).pressable(scaleTo = 0.97f, onClick = onClick)) {
        if (item.image.isNotEmpty()) {
            val bmp = rememberImage(item.image, 4)
            Box(Modifier.fillMaxWidth().aspectRatio(0.82f).background(c.surfaceHigh)) {
                bmp?.let { Image(it, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop, alignment = Alignment.TopCenter) }
            }
        }
        Column(Modifier.padding(14.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Icon(glyph(item.kind), c.accent, 15.dp)
                Spacer(Modifier.width(6.dp))
                T(
                    when {
                        item.kind == SpaceKind.Voice -> clock(item.seconds)
                        item.url.isNotEmpty() -> Uri.parse(item.url).host.orEmpty().removePrefix("www.")
                        item.app.isNotEmpty() -> item.app
                        else -> item.kind.label.dropLast(1)
                    },
                    Nexi.type.caption, c.textDim, maxLines = 1,
                )
            }
            T(item.title, Nexi.type.label, modifier = Modifier.padding(top = 6.dp), maxLines = 2)
            if (item.image.isEmpty() && item.text.isNotBlank() && item.text != item.title) {
                T(item.text, Nexi.type.caption, c.textDim, Modifier.padding(top = 4.dp), maxLines = 5)
            }
            T(stamp(item.time), Nexi.type.caption, c.textFaint, Modifier.padding(top = 8.dp))
        }
    }
}

@Composable
private fun Writer(onDone: () -> Unit) {
    val c = Nexi.colors
    var text by remember { mutableStateOf("") }
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { delay(120); focus.requestFocus() }
    fun save() {
        val t = text.trim()
        if (t.isNotEmpty()) {
            val url = Space.firstLink(t)
            Space.add(SpaceItem(Space.newId(), if (url.isNotEmpty()) SpaceKind.Link else SpaceKind.Note, t.lineSequence().first().take(60), t, url))
        }
        onDone()
    }
    Column(Modifier.fillMaxSize().statusBarsPadding().imePadding()) {
        Row(Modifier.fillMaxWidth().padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
            RoundButton(Icons.Close, c.surfaceHigh, c.text, 44.dp, onDone)
            Spacer(Modifier.weight(1f))
            PillButton("Save", c.accent, c.onAccent, Modifier.height(44.dp), ::save)
        }
        Box(Modifier.weight(1f).fillMaxWidth().padding(horizontal = 22.dp)) {
            if (text.isEmpty()) T("Type or paste anything: a thought, a link, an address", Nexi.type.body, c.textFaint)
            BasicTextField(text, { text = it }, Modifier.fillMaxSize().focusRequester(focus), textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = SolidColor(c.accent))
        }
    }
}

@Composable
private fun Detail(item: SpaceItem, onClose: () -> Unit) {
    val c = Nexi.colors
    val ctx = androidx.compose.ui.platform.LocalContext.current
    val actions = remember(item.id) { Space.actions(listOf(item.url, item.text).joinToString("\n")) }
    var playing by remember { mutableStateOf(false) }
    val player = remember { MediaPlayer() }
    DisposableEffect(Unit) { onDispose { runCatching { player.release() } } }
    fun go(uri: String) = runCatching {
        ctx.startActivity(Intent(if (uri.startsWith("tel:")) Intent.ACTION_DIAL else if (uri.startsWith("mailto:")) Intent.ACTION_SENDTO else Intent.ACTION_VIEW, Uri.parse(uri)).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    }
    Column(Modifier.fillMaxSize().statusBarsPadding()) {
        Row(Modifier.fillMaxWidth().padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
            RoundButton(Icons.ChevronLeft, c.surfaceHigh, c.text, 44.dp, onClose)
            Spacer(Modifier.weight(1f))
            RoundButton(Icons.Copy, c.surfaceHigh, c.text, 44.dp) {
                ctx.getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText(item.title, item.text.ifBlank { item.url.ifBlank { item.title } }))
            }
            Spacer(Modifier.width(10.dp))
            RoundButton(Icons.Share, c.surfaceHigh, c.text, 44.dp) {
                runCatching {
                    ctx.startActivity(
                        Intent.createChooser(
                            Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_SUBJECT, item.title)
                                .putExtra(Intent.EXTRA_TEXT, listOf(item.url, item.text).filter { it.isNotBlank() }.joinToString("\n").ifBlank { item.title }),
                            null,
                        ),
                    )
                }
            }
            Spacer(Modifier.width(10.dp))
            RoundButton(Icons.Trash, c.surfaceHigh, c.danger, 44.dp) { onClose(); Space.delete(item) }
        }
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(horizontal = 20.dp).navigationBarsPadding()) {
            T(item.title, Nexi.type.title)
            T(listOf(item.app, stamp(item.time)).filter { it.isNotEmpty() }.joinToString("  ·  "), Nexi.type.caption, c.textDim, Modifier.padding(top = 4.dp, bottom = 14.dp))
            if (item.kind == SpaceKind.Voice) {
                Row(
                    Modifier.fillMaxWidth().clip(RoundedCornerShape(22.dp)).background(c.surface).padding(16.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    RoundButton(if (playing) Icons.Pause else Icons.Play, c.accent, c.onAccent, 52.dp) {
                        runCatching {
                            if (playing) { player.pause(); playing = false } else {
                                if (player.duration <= 0 || !player.isPlaying && player.currentPosition == 0) {
                                    player.reset(); player.setDataSource(File(Space.dir, item.audio).absolutePath); player.prepare()
                                    player.setOnCompletionListener { playing = false; it.seekTo(0) }
                                }
                                player.start(); playing = true
                            }
                        }
                    }
                    Spacer(Modifier.width(14.dp))
                    T("Voice note  ·  ${clock(item.seconds)}", Nexi.type.body)
                }
            }
            if (actions.isNotEmpty()) {
                Column(Modifier.padding(bottom = 14.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    actions.forEach { (label, value, uri) ->
                        Row(
                            Modifier.fillMaxWidth().clip(RoundedCornerShape(18.dp)).background(c.surface).pressable(scaleTo = 0.98f) { go(uri) }.padding(14.dp),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            Column(Modifier.weight(1f)) {
                                T(label, Nexi.type.label, c.accent)
                                T(value, Nexi.type.caption, c.textDim, maxLines = 1)
                            }
                            Icon(Icons.ChevronRight, c.textFaint, 18.dp)
                        }
                    }
                }
            }
            if (item.image.isNotEmpty()) {
                val bmp = rememberImage(item.image, 1)
                bmp?.let {
                    Image(it, item.title, Modifier.fillMaxWidth().clip(RoundedCornerShape(22.dp)), contentScale = ContentScale.FillWidth)
                }
                Spacer(Modifier.height(14.dp))
            }
            if (item.text.isNotBlank()) {
                if (item.image.isNotEmpty()) T("Text on this screen", Nexi.type.caption, c.textDim, Modifier.padding(bottom = 6.dp))
                T(item.text, Nexi.type.body, c.text)
            }
            Spacer(Modifier.height(40.dp))
        }
    }
}

package com.nexiloop.nexios.apps.gallery

import android.app.WallpaperManager
import android.content.ContentUris
import android.content.Context
import android.content.Intent
import android.database.ContentObserver
import android.graphics.Bitmap
import android.graphics.ImageDecoder
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.MediaStore
import android.provider.MediaStore.Files.FileColumns
import android.provider.OpenableColumns
import android.text.format.DateUtils
import android.text.format.Formatter
import android.util.Log
import android.util.LruCache
import android.util.Size
import android.widget.VideoView
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.slideOutVertically
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.calculatePan
import androidx.compose.foundation.gestures.calculateZoom
import androidx.compose.foundation.gestures.detectTapGestures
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
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.pager.HorizontalPager
import androidx.compose.foundation.pager.rememberPagerState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.input.pointer.positionChanged
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import com.nexiloop.nexios.NexiApp
import com.nexiloop.nexios.ui.Empty
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Motion
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiIcon
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.RoundButton
import com.nexiloop.nexios.ui.Sheet
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.text.SimpleDateFormat
import java.util.Calendar
import java.util.Date
import java.util.Locale
import java.util.concurrent.Executors

data class Shot(
    val id: Long, val uri: Uri, val video: Boolean, val date: Long, val album: String, val albumId: Long,
    val width: Int, val height: Int, val duration: Long, val bytes: Long, val name: String, val path: String,
)

/** The device's photos and videos, kept current through a MediaStore observer. */
object Library {
    var shots by mutableStateOf<List<Shot>>(emptyList()); private set
    var loaded by mutableStateOf(false); private set
    private val io = Executors.newSingleThreadExecutor()
    private val main = Handler(Looper.getMainLooper())
    private var watching = false
    private val ctx: Context get() = NexiApp.instance
    private val files: Uri = MediaStore.Files.getContentUri(MediaStore.VOLUME_EXTERNAL)

    val thumbs = object : LruCache<Long, Bitmap>(48 * 1024 * 1024) {
        override fun sizeOf(key: Long, value: Bitmap) = value.byteCount
    }

    fun start() {
        if (!watching) {
            watching = true
            ctx.contentResolver.registerContentObserver(files, true, object : ContentObserver(main) {
                override fun onChange(selfChange: Boolean) { main.removeCallbacks(rescan); main.postDelayed(rescan, 400) }
            })
        }
        scan()
    }

    private val rescan = Runnable { scan() }

    fun scan() = io.execute {
        val out = ArrayList<Shot>()
        try {
            ctx.contentResolver.query(
                files,
                arrayOf(FileColumns._ID, FileColumns.MEDIA_TYPE, FileColumns.DATE_TAKEN, FileColumns.DATE_MODIFIED, FileColumns.BUCKET_DISPLAY_NAME, FileColumns.BUCKET_ID, FileColumns.WIDTH, FileColumns.HEIGHT, FileColumns.DURATION, FileColumns.SIZE, FileColumns.DISPLAY_NAME, FileColumns.DATA),
                "${FileColumns.MEDIA_TYPE} IN (${FileColumns.MEDIA_TYPE_IMAGE}, ${FileColumns.MEDIA_TYPE_VIDEO})", null, null,
            )?.use { q ->
                while (q.moveToNext()) {
                    val id = q.getLong(0)
                    val video = q.getInt(1) == FileColumns.MEDIA_TYPE_VIDEO
                    val base = if (video) MediaStore.Video.Media.EXTERNAL_CONTENT_URI else MediaStore.Images.Media.EXTERNAL_CONTENT_URI
                    out += Shot(
                        id, ContentUris.withAppendedId(base, id), video,
                        q.getLong(2).takeIf { it > 0 } ?: (q.getLong(3) * 1000), q.getString(4) ?: "Storage", q.getLong(5),
                        q.getInt(6), q.getInt(7), q.getLong(8), q.getLong(9), q.getString(10) ?: "", q.getString(11) ?: "",
                    )
                }
            }
        } catch (e: SecurityException) {
            Log.w("NexiGallery", "no media access: $e")
        }
        out.sortByDescending { it.date }
        main.post { shots = out; loaded = true }
    }

    fun delete(items: List<Shot>) = io.execute {
        items.forEach {
            try {
                if (ctx.contentResolver.delete(it.uri, null, null) == 0) java.io.File(it.path).delete()
            } catch (e: Exception) {
                Log.w("NexiGallery", "delete ${it.path}: $e")
            }
            thumbs.remove(it.id)
        }
        scan()
    }

    fun share(context: Context, items: List<Shot>) {
        val intent = if (items.size == 1) {
            Intent(Intent.ACTION_SEND).setType(if (items[0].video) "video/*" else "image/*").putExtra(Intent.EXTRA_STREAM, items[0].uri)
        } else {
            Intent(Intent.ACTION_SEND_MULTIPLE).setType("*/*").putParcelableArrayListExtra(Intent.EXTRA_STREAM, ArrayList(items.map { it.uri }))
        }.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        context.startActivity(Intent.createChooser(intent, null).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    }

    /** Decodes [uri] no larger than [max] on its long side. */
    fun decode(uri: Uri, max: Int): Bitmap? = try {
        ImageDecoder.decodeBitmap(ImageDecoder.createSource(ctx.contentResolver, uri)) { d, info, _ ->
            val long = maxOf(info.size.width, info.size.height)
            if (long > max) d.setTargetSampleSize(Integer.highestOneBit((long / max).coerceAtLeast(1)))
            d.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
        }
    } catch (e: Exception) {
        Log.w("NexiGallery", "decode $uri: $e")
        null
    }

    /** Describes a file handed over by another app, which may not be in the library. */
    fun external(uri: Uri, type: String?): Shot {
        var name = uri.lastPathSegment?.substringAfterLast('/') ?: ""
        var bytes = 0L
        try {
            ctx.contentResolver.query(uri, null, null, null, null)?.use { q ->
                if (q.moveToFirst()) {
                    q.getColumnIndex(OpenableColumns.DISPLAY_NAME).takeIf { it >= 0 }?.let { name = q.getString(it) ?: name }
                    q.getColumnIndex(OpenableColumns.SIZE).takeIf { it >= 0 }?.let { bytes = q.getLong(it) }
                }
            }
        } catch (e: Exception) {
            Log.w("NexiGallery", "describe $uri: $e")
        }
        val mime = type ?: ctx.contentResolver.getType(uri).orEmpty()
        return Shot(-1, uri, mime.startsWith("video"), System.currentTimeMillis(), "", 0, 0, 0, 0, bytes, name, "")
    }
}

class GalleryActivity : ComponentActivity() {
    private var external by mutableStateOf<Shot?>(null)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        if (checkSelfPermission(android.Manifest.permission.READ_MEDIA_IMAGES) != android.content.pm.PackageManager.PERMISSION_GRANTED) {
            requestPermissions(arrayOf(android.Manifest.permission.READ_MEDIA_IMAGES, android.Manifest.permission.READ_MEDIA_VIDEO), 1)
        }
        Library.start()
        handle(intent)
        setContent {
            NexiTheme {
                val ext = external
                if (ext != null) androidx.compose.runtime.key(ext.uri) { Viewer(listOf(ext), 0, canDelete = false) { external = null } }
                else GalleryApp()
            }
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        handle(intent)
    }

    private fun handle(intent: Intent) {
        val uri = intent.data
        external = if (intent.action == Intent.ACTION_VIEW && uri != null) Library.external(uri, intent.type) else null
    }

    override fun onRequestPermissionsResult(requestCode: Int, permissions: Array<String>, grantResults: IntArray) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        Library.scan()
    }
}

private fun dayLabel(ms: Long): String {
    val now = Calendar.getInstance()
    val then = Calendar.getInstance().apply { timeInMillis = ms }
    return when {
        DateUtils.isToday(ms) -> "Today"
        DateUtils.isToday(ms + DateUtils.DAY_IN_MILLIS) -> "Yesterday"
        now.get(Calendar.YEAR) == then.get(Calendar.YEAR) -> SimpleDateFormat("EEEE, d MMMM", Locale.getDefault()).format(Date(ms))
        else -> SimpleDateFormat("d MMMM yyyy", Locale.getDefault()).format(Date(ms))
    }
}

private fun clock(ms: Long): String = (ms / 1000).let { "%d:%02d".format(it / 60, it % 60) }

@Composable
private fun GalleryApp() {
    val c = Nexi.colors
    val ctx = LocalContext.current
    var tab by remember { mutableIntStateOf(0) }
    var album by remember { mutableStateOf<Long?>(null) }
    var viewing by remember { mutableStateOf<Pair<List<Shot>, Int>?>(null) }
    val selected = remember { mutableStateListOf<Shot>() }
    var confirm by remember { mutableStateOf(false) }
    val shots = Library.shots

    BackHandler(selected.isNotEmpty() || album != null) { if (selected.isNotEmpty()) selected.clear() else album = null }

    Box(Modifier.fillMaxSize().background(c.bg)) {
        val inAlbum = album?.let { id -> shots.filter { it.albumId == id } }
        Column(Modifier.fillMaxSize().statusBarsPadding()) {
            Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 16.dp,
                top = if (inAlbum == null && selected.isEmpty()) com.nexiloop.nexios.ui.appTitleInset else 10.dp, bottom = 12.dp), verticalAlignment = Alignment.CenterVertically) {
                if (inAlbum != null) {
                    RoundButton(Icons.ChevronLeft, c.surfaceHigh, c.text, 44.dp) { selected.clear(); album = null }
                    Spacer(Modifier.width(12.dp))
                }
                Column(Modifier.weight(1f)) {
                    T(
                        when {
                            selected.isNotEmpty() -> "${selected.size} selected"
                            inAlbum != null -> inAlbum.firstOrNull()?.album ?: "Album"
                            tab == 0 -> "Photos"
                            else -> "Albums"
                        },
                        if (inAlbum != null || selected.isNotEmpty()) Nexi.type.title else Nexi.type.display, maxLines = 1,
                    )
                    if (selected.isEmpty() && (inAlbum != null || tab == 0)) {
                        val list = inAlbum ?: shots
                        val v = list.count { it.video }
                        val p = list.size - v
                        if (list.isNotEmpty()) T(
                            listOfNotNull(
                                "$p ${if (p == 1) "photo" else "photos"}".takeIf { p > 0 }, "$v ${if (v == 1) "video" else "videos"}".takeIf { v > 0 },
                            ).joinToString(", "),
                            Nexi.type.caption, c.textDim,
                        )
                    }
                }
                if (selected.isNotEmpty()) RoundButton(Icons.Close, c.surfaceHigh, c.text, 44.dp) { selected.clear() }
            }
            when {
                !Library.loaded -> Unit
                inAlbum != null || tab == 0 -> {
                    val list = inAlbum ?: shots
                    if (list.isEmpty()) Empty(Icons.Image, "No photos yet", "Photos and videos on this device appear here")
                    else ShotGrid(list, selected, onOpen = { i -> viewing = list to i })
                }
                else -> Albums(shots) { album = it }
            }
        }

        // Floating tab switcher.
        AnimatedVisibility(
            album == null && selected.isEmpty(), Modifier.align(Alignment.BottomCenter),
            enter = slideInVertically { it } + fadeIn(), exit = slideOutVertically { it } + fadeOut(),
        ) {
            Row(Modifier.navigationBarsPadding().padding(bottom = 14.dp).clip(CircleShape).background(c.surfaceHigh).padding(5.dp)) {
                listOf("Photos", "Albums").forEachIndexed { i, name ->
                    Box(
                        Modifier.clip(CircleShape).background(if (tab == i) c.accent else Color.Transparent).pressable(haptic = true) { tab = i }
                            .padding(horizontal = 26.dp, vertical = 12.dp),
                    ) { T(name, Nexi.type.label, if (tab == i) c.onAccent else c.textDim) }
                }
            }
        }
        AnimatedVisibility(
            selected.isNotEmpty(), Modifier.align(Alignment.BottomCenter),
            enter = slideInVertically { it } + fadeIn(), exit = slideOutVertically { it } + fadeOut(),
        ) {
            Row(
                Modifier.navigationBarsPadding().padding(12.dp).fillMaxWidth().clip(Squircle(30.dp)).background(c.surfaceHigh).padding(8.dp),
                horizontalArrangement = Arrangement.SpaceEvenly,
            ) {
                BarAction(Icons.Share, "Share", c.text) { Library.share(ctx, selected.toList()) }
                BarAction(Icons.Trash, "Delete", c.danger) { confirm = true }
            }
        }

        viewing?.let { (list, at) -> Viewer(list, at, canDelete = true) { viewing = null } }

        if (confirm) Sheet({ confirm = false }) {
            val n = selected.size
            T(if (n == 1) "Delete this item?" else "Delete $n items?", Nexi.type.title)
            T("They'll be removed from this device.", Nexi.type.body, c.textDim, Modifier.padding(top = 6.dp, bottom = 20.dp))
            Row {
                PillButton("Cancel", c.glassHigh, c.text, Modifier.weight(1f)) { confirm = false }
                Spacer(Modifier.width(10.dp))
                PillButton("Delete", c.danger, Color.White, Modifier.weight(1f)) { Library.delete(selected.toList()); selected.clear(); confirm = false }
            }
        }
    }
}

@Composable
private fun BarAction(icon: NexiIcon, label: String, tint: Color, onClick: () -> Unit) {
    Column(Modifier.clip(Squircle(20.dp)).pressable(haptic = true, onClick = onClick).padding(vertical = 8.dp, horizontal = 18.dp), horizontalAlignment = Alignment.CenterHorizontally) {
        Icon(icon, tint, 22.dp)
        T(label, Nexi.type.caption, tint, Modifier.padding(top = 4.dp))
    }
}

@Composable
private fun Thumb(s: Shot, modifier: Modifier = Modifier) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val bmp by produceState<ImageBitmap?>(Library.thumbs.get(s.id)?.asImageBitmap(), s.id) {
        if (value != null) return@produceState
        value = withContext(Dispatchers.IO) {
            try {
                ctx.contentResolver.loadThumbnail(s.uri, Size(360, 360), null).also { Library.thumbs.put(s.id, it) }.asImageBitmap()
            } catch (e: Exception) {
                null  // unreadable file: leave the placeholder tile
            }
        }
    }
    Box(modifier.background(c.surfaceHigh)) {
        bmp?.let { Image(it, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop) }
        if (s.video) {
            Row(
                Modifier.align(Alignment.BottomStart).fillMaxWidth().background(Brush.verticalGradient(listOf(Color.Transparent, Color.Black.copy(alpha = 0.55f))))
                    .padding(6.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Icon(Icons.Play, Color.White, 12.dp)
                T(clock(s.duration), Nexi.type.caption, Color.White, Modifier.padding(start = 4.dp))
            }
        }
    }
}

@Composable
private fun ShotGrid(list: List<Shot>, selected: MutableList<Shot>, onOpen: (Int) -> Unit) {
    val c = Nexi.colors
    // Rows are either a day heading or a shot with its index in [list].
    val rows = remember(list) {
        val out = ArrayList<Any>()
        var last = ""
        list.forEachIndexed { i, s ->
            val d = dayLabel(s.date)
            if (d != last) { out += d; last = d }
            out += i
        }
        out
    }
    LazyVerticalGrid(
        GridCells.Adaptive(112.dp), Modifier.fillMaxSize(), contentPadding = PaddingValues(start = 12.dp, end = 12.dp, bottom = 120.dp),
        horizontalArrangement = Arrangement.spacedBy(3.dp), verticalArrangement = Arrangement.spacedBy(3.dp),
    ) {
        items(rows, key = { if (it is Int) list[it].id else it }, span = { if (it is String) GridItemSpan(maxLineSpan) else GridItemSpan(1) }) { row ->
            if (row is String) {
                T(row, Nexi.type.headline, modifier = Modifier.padding(start = 6.dp, top = 16.dp, bottom = 8.dp))
            } else {
                val i = row as Int
                val s = list[i]
                val picked = s in selected
                val inset by animateFloatAsState(if (picked) 0.86f else 1f, Motion.snappy(), label = "pick")
                Box(
                    Modifier.aspectRatio(1f).pressable(scaleTo = 0.96f, onLongClick = { if (!selected.remove(s)) selected += s }) {
                        if (selected.isNotEmpty()) { if (!selected.remove(s)) selected += s } else onOpen(i)
                    },
                ) {
                    Thumb(s, Modifier.fillMaxSize().graphicsLayer { scaleX = inset; scaleY = inset }.clip(Squircle(if (picked) 16.dp else 8.dp)))
                    if (selected.isNotEmpty()) {
                        Box(
                            Modifier.align(Alignment.TopEnd).padding(8.dp).size(22.dp).clip(CircleShape).background(if (picked) c.accent else Color.Black.copy(alpha = 0.3f)),
                            contentAlignment = Alignment.Center,
                        ) { if (picked) Icon(Icons.Check, c.onAccent, 13.dp, weight = 2.6f) }
                    }
                }
            }
        }
    }
}

@Composable
private fun Albums(shots: List<Shot>, onOpen: (Long) -> Unit) {
    val c = Nexi.colors
    val albums = remember(shots) { shots.groupBy { it.albumId }.values.sortedByDescending { it.first().date } }
    if (albums.isEmpty()) { Empty(Icons.Image, "No albums yet", "Folders with photos appear here"); return }
    LazyVerticalGrid(
        GridCells.Adaptive(160.dp), Modifier.fillMaxSize(), contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 6.dp, bottom = 120.dp),
        horizontalArrangement = Arrangement.spacedBy(14.dp), verticalArrangement = Arrangement.spacedBy(18.dp),
    ) {
        items(albums, key = { it.first().albumId }) { a ->
            Column(Modifier.pressable(scaleTo = 0.96f) { onOpen(a.first().albumId) }) {
                Thumb(a.first(), Modifier.fillMaxWidth().aspectRatio(1f).clip(Squircle(26.dp)))
                T(a.first().album, Nexi.type.label, modifier = Modifier.padding(start = 4.dp, top = 8.dp), maxLines = 1)
                T("${a.size}", Nexi.type.caption, c.textDim, Modifier.padding(start = 4.dp))
            }
        }
    }
}

@Composable
private fun Viewer(list: List<Shot>, start: Int, canDelete: Boolean, onClose: () -> Unit) {
    val ctx = LocalContext.current
    val scope = rememberCoroutineScope()
    // Deleting shrinks the live library; track by id so the pager stays on the neighbour.
    var items by remember { mutableStateOf(list) }
    val pager = rememberPagerState(start.coerceIn(0, (list.size - 1).coerceAtLeast(0))) { items.size }
    var chrome by remember { mutableStateOf(true) }
    var zoomed by remember { mutableStateOf(false) }
    var info by remember { mutableStateOf(false) }
    var confirm by remember { mutableStateOf(false) }
    var note by remember { mutableStateOf("") }
    val shown by animateFloatAsState(1f, Motion.smooth(), label = "open")
    BackHandler(onBack = onClose)
    if (items.isEmpty()) { LaunchedEffect(Unit) { onClose() }; return }
    val current = items[pager.currentPage.coerceIn(0, items.lastIndex)]
    LaunchedEffect(note) { if (note.isNotEmpty()) { delay(2400); note = "" } }

    Box(Modifier.fillMaxSize().graphicsLayer { alpha = shown }.background(Color.Black)) {
        HorizontalPager(pager, Modifier.fillMaxSize(), userScrollEnabled = !zoomed, key = { items[it].id.takeIf { id -> id >= 0 } ?: it }, pageSpacing = 16.dp) { page ->
            val s = items[page]
            if (s.video) VideoPage(s, active = pager.currentPage == page, chrome = chrome) { chrome = !chrome }
            else PhotoPage(s, onZoom = { zoomed = it }) { chrome = !chrome }
        }
        AnimatedVisibility(chrome, enter = fadeIn(), exit = fadeOut()) {
            Box(Modifier.fillMaxSize()) {
                Row(
                    Modifier.fillMaxWidth().background(Brush.verticalGradient(listOf(Color.Black.copy(alpha = 0.6f), Color.Transparent))).statusBarsPadding()
                        .padding(horizontal = 16.dp, vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    RoundButton(Icons.ChevronLeft, Color.White.copy(alpha = 0.16f), Color.White, 44.dp, onClose)
                    Column(Modifier.weight(1f).padding(horizontal = 14.dp)) {
                        T(if (current.id >= 0) dayLabel(current.date) else current.name, Nexi.type.headline, Color.White, maxLines = 1)
                        if (current.id >= 0) T(
                            DateUtils.formatDateTime(ctx, current.date, DateUtils.FORMAT_SHOW_TIME), Nexi.type.caption, Color.White.copy(alpha = 0.7f),
                        )
                    }
                    if (items.size > 1) T("${pager.currentPage + 1} / ${items.size}", Nexi.type.caption, Color.White.copy(alpha = 0.7f))
                }
                Row(
                    Modifier.align(Alignment.BottomCenter).fillMaxWidth().background(Brush.verticalGradient(listOf(Color.Transparent, Color.Black.copy(alpha = 0.6f))))
                        .navigationBarsPadding().padding(top = 24.dp, bottom = 10.dp),
                    horizontalArrangement = Arrangement.SpaceEvenly,
                ) {
                    BarAction(Icons.Share, "Share", Color.White) { Library.share(ctx, listOf(current)) }
                    if (!current.video) BarAction(Icons.Palette, "Wallpaper", Color.White) {
                        note = "Setting wallpaper…"
                        scope.launch {
                            val ok = withContext(Dispatchers.IO) {
                                try {
                                    ctx.contentResolver.openInputStream(current.uri)?.use { WallpaperManager.getInstance(ctx).setStream(it) }
                                    true
                                } catch (e: Exception) {
                                    Log.w("NexiGallery", "wallpaper: $e"); false
                                }
                            }
                            if (ok) com.nexiloop.nexios.ui.Prefs.set("wallpaper", -2)
                            note = if (ok) "Wallpaper set" else "Couldn't set wallpaper"
                        }
                    }
                    BarAction(Icons.Info, "Info", Color.White) { info = true }
                    if (canDelete) BarAction(Icons.Trash, "Delete", Color(0xFFFF6B63)) { confirm = true }
                }
            }
        }
        AnimatedVisibility(note.isNotEmpty(), Modifier.align(Alignment.Center), enter = fadeIn(), exit = fadeOut()) {
            Box(Modifier.clip(CircleShape).background(Color.Black.copy(alpha = 0.7f)).padding(horizontal = 20.dp, vertical = 12.dp)) {
                T(note, Nexi.type.label, Color.White)
            }
        }
        if (info) Sheet({ info = false }) {
            val c = Nexi.colors
            T(current.name.ifEmpty { "Details" }, Nexi.type.headline, maxLines = 2)
            Spacer(Modifier.height(10.dp))
            listOfNotNull(
                ("Taken" to DateUtils.formatDateTime(ctx, current.date, DateUtils.FORMAT_SHOW_DATE or DateUtils.FORMAT_SHOW_TIME or DateUtils.FORMAT_SHOW_YEAR)).takeIf { current.id >= 0 },
                ("Size" to Formatter.formatFileSize(ctx, current.bytes)).takeIf { current.bytes > 0 },
                ("Dimensions" to "${current.width} × ${current.height}").takeIf { current.width > 0 },
                ("Length" to clock(current.duration)).takeIf { current.video && current.duration > 0 },
                ("Album" to current.album).takeIf { current.album.isNotEmpty() },
                ("Location" to current.path.substringBeforeLast('/').replace("/storage/emulated/0", "Storage")).takeIf { current.path.isNotEmpty() },
            ).forEach { (k, v) ->
                Row(Modifier.fillMaxWidth().padding(vertical = 9.dp)) {
                    T(k, Nexi.type.body, c.textDim, Modifier.width(110.dp))
                    T(v, Nexi.type.body, modifier = Modifier.weight(1f))
                }
            }
        }
        if (confirm) Sheet({ confirm = false }) {
            val c = Nexi.colors
            T(if (current.video) "Delete this video?" else "Delete this photo?", Nexi.type.title)
            T("It'll be removed from this device.", Nexi.type.body, c.textDim, Modifier.padding(top = 6.dp, bottom = 20.dp))
            Row {
                PillButton("Cancel", c.glassHigh, c.text, Modifier.weight(1f)) { confirm = false }
                Spacer(Modifier.width(10.dp))
                PillButton("Delete", c.danger, Color.White, Modifier.weight(1f)) {
                    Library.delete(listOf(current)); items = items - current; confirm = false
                }
            }
        }
    }
}

@Composable
private fun PhotoPage(s: Shot, onZoom: (Boolean) -> Unit, onTap: () -> Unit) {
    val ctx = LocalContext.current
    val scope = rememberCoroutineScope()
    val long = ctx.resources.displayMetrics.let { maxOf(it.widthPixels, it.heightPixels) }
    // Show the grid thumbnail at once, then swap in the full decode.
    val bmp by produceState(Library.thumbs.get(s.id)?.asImageBitmap(), s.uri) {
        withContext(Dispatchers.IO) { Library.decode(s.uri, long * 2) }?.let { value = it.asImageBitmap() }
    }
    val scale = remember { Animatable(1f) }
    var offset by remember { mutableStateOf(Offset.Zero) }
    var box by remember { mutableStateOf(IntSize.Zero) }
    fun clamp(o: Offset, z: Float): Offset {
        val mx = box.width * (z - 1f) / 2f
        val my = box.height * (z - 1f) / 2f
        return Offset(o.x.coerceIn(-mx, mx), o.y.coerceIn(-my, my))
    }
    Box(
        Modifier.fillMaxSize()
            .pointerInput(Unit) {
                box = size
                detectTapGestures(
                    onTap = { onTap() },
                    onDoubleTap = { at ->
                        scope.launch {
                            if (scale.value > 1.05f) { offset = Offset.Zero; onZoom(false); scale.animateTo(1f, Motion.smooth()) }
                            else {
                                val z = 2.5f
                                offset = clamp(Offset((size.width / 2f - at.x) * (z - 1f), (size.height / 2f - at.y) * (z - 1f)), z)
                                onZoom(true); scale.animateTo(z, Motion.smooth())
                            }
                        }
                    },
                )
            }
            .pointerInput(Unit) {
                awaitEachGesture {
                    awaitFirstDown(requireUnconsumed = false)
                    do {
                        val ev = awaitPointerEvent()
                        if (ev.changes.size > 1 || scale.value > 1.01f) {
                            val z = (scale.value * ev.calculateZoom()).coerceIn(1f, 6f)
                            scope.launch { scale.snapTo(z) }
                            offset = clamp(offset + ev.calculatePan(), z)
                            onZoom(z > 1.01f)
                            ev.changes.forEach { if (it.positionChanged()) it.consume() }
                        }
                    } while (ev.changes.any { it.pressed })
                    if (scale.value < 1.05f) { offset = Offset.Zero; onZoom(false); scope.launch { scale.animateTo(1f, Motion.snappy()) } }
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        bmp?.let {
            Image(
                it, s.name, Modifier.fillMaxSize().graphicsLayer {
                    scaleX = scale.value; scaleY = scale.value; translationX = offset.x; translationY = offset.y
                },
                contentScale = ContentScale.Fit,
            )
        }
    }
}

@Composable
private fun VideoPage(s: Shot, active: Boolean, chrome: Boolean, onTap: () -> Unit) {
    var view by remember { mutableStateOf<VideoView?>(null) }
    var playing by remember { mutableStateOf(false) }
    var ready by remember { mutableStateOf(false) }
    var pos by remember { mutableFloatStateOf(0f) }
    var length by remember { mutableIntStateOf(s.duration.toInt()) }
    LaunchedEffect(active) { if (!active) { view?.pause(); playing = false } }
    LaunchedEffect(playing) {
        while (playing) {
            view?.let { if (length > 0) pos = it.currentPosition / length.toFloat() }
            delay(100)
        }
    }
    DisposableEffect(Unit) { onDispose { view?.stopPlayback() } }
    Box(Modifier.fillMaxSize().pointerInput(Unit) { detectTapGestures { onTap() } }, contentAlignment = Alignment.Center) {
        AndroidView(
            factory = { context ->
                VideoView(context).apply {
                    setVideoURI(s.uri)
                    setOnPreparedListener { ready = true; if (it.duration > 0) length = it.duration; seekTo(1) }
                    setOnCompletionListener { playing = false; pos = 0f; seekTo(1) }
                    setOnErrorListener { _, what, extra -> Log.w("NexiGallery", "video error $what/$extra"); playing = false; true }
                    view = this
                }
            },
            modifier = Modifier.fillMaxWidth(),
        )
        AnimatedVisibility(chrome || !playing, enter = fadeIn(), exit = fadeOut()) {
            RoundButton(if (playing) Icons.Pause else Icons.Play, Color.Black.copy(alpha = 0.45f), Color.White, 76.dp) {
                val v = view ?: return@RoundButton
                if (!ready) return@RoundButton
                if (playing) v.pause() else v.start()
                playing = !playing
            }
        }
        AnimatedVisibility(chrome, Modifier.align(Alignment.BottomCenter), enter = fadeIn(), exit = fadeOut()) {
            Row(Modifier.navigationBarsPadding().padding(start = 24.dp, end = 24.dp, bottom = 92.dp), verticalAlignment = Alignment.CenterVertically) {
                T(clock((pos * length).toLong()), Nexi.type.caption, Color.White)
                Box(
                    Modifier.weight(1f).padding(horizontal = 12.dp).height(28.dp).pointerInput(length) {
                        detectTapGestures { at ->
                            val f = (at.x / size.width).coerceIn(0f, 1f)
                            pos = f
                            view?.seekTo((f * length).toInt())
                        }
                    },
                    contentAlignment = Alignment.CenterStart,
                ) {
                    Box(Modifier.fillMaxWidth().height(4.dp).clip(CircleShape).background(Color.White.copy(alpha = 0.3f)))
                    Box(Modifier.fillMaxWidth(pos.coerceIn(0f, 1f)).height(4.dp).clip(CircleShape).background(Color.White))
                }
                T(clock(length.toLong()), Nexi.type.caption, Color.White)
            }
        }
    }
}

package com.nexiloop.nexios.apps.music

import android.Manifest
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.Orientation
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.draggable
import androidx.compose.foundation.gestures.rememberDraggableState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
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
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.blur
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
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
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

class MusicActivity : ComponentActivity() {
    private var nowOpen by mutableStateOf(false)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        Music.start()
        if (checkSelfPermission(Manifest.permission.READ_MEDIA_AUDIO) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(arrayOf(Manifest.permission.READ_MEDIA_AUDIO), 1)
        }
        nowOpen = intent.getBooleanExtra("now", false) && Music.current != null
        if (savedInstanceState == null) handleView(intent)
        setContent { NexiTheme { MusicApp(nowOpen) { nowOpen = it } } }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        if (intent.getBooleanExtra("now", false) && Music.current != null) nowOpen = true
        handleView(intent)
    }

    private fun handleView(intent: Intent) {
        val uri = intent.data ?: return
        if (intent.action != Intent.ACTION_VIEW) return
        Music.playUri(uri)
        nowOpen = true
    }

    override fun onRequestPermissionsResult(requestCode: Int, permissions: Array<String>, grantResults: IntArray) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (grantResults.firstOrNull() == PackageManager.PERMISSION_GRANTED) Music.scan()
    }
}

private fun time(ms: Long): String {
    val s = (ms / 1000).coerceAtLeast(0)
    return if (s >= 3600) "%d:%02d:%02d".format(s / 3600, s / 60 % 60, s % 60) else "%d:%02d".format(s / 60, s % 60)
}

/** Stable pair of colours for albums without artwork. */
private fun tint(seed: Long): Pair<Color, Color> {
    val h = ((seed * 47) % 360 + 360) % 360
    return Color.hsv(h.toFloat(), 0.55f, 0.78f) to Color.hsv(((h + 40) % 360).toFloat(), 0.7f, 0.38f)
}

@Composable
private fun Cover(t: Track?, size: Dp, corner: Dp, modifier: Modifier = Modifier) {
    LaunchedEffect(t?.albumId) { if (t != null) Music.loadArt(t) }
    val bmp = t?.let { Music.art[it.albumId] }
    val img = remember(bmp) { bmp?.asImageBitmap() }
    Box(modifier.size(size).clip(Squircle(corner)), contentAlignment = Alignment.Center) {
        if (img != null) {
            Image(img, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
        } else {
            val (a, b) = remember(t?.albumId) { tint(t?.albumId ?: 0) }
            Box(Modifier.fillMaxSize().background(Brush.linearGradient(listOf(a, b))))
            Icon(Icons.Music, Color.White.copy(alpha = 0.85f), size * 0.42f)
        }
    }
}

@Composable
private fun Bars(playing: Boolean, color: Color) {
    val tr = rememberInfiniteTransition(label = "bars")
    Row(Modifier.size(18.dp), horizontalArrangement = Arrangement.SpaceEvenly, verticalAlignment = Alignment.Bottom) {
        listOf(520, 380, 640).forEach { d ->
            val h by tr.animateFloat(0.25f, 1f, infiniteRepeatable(tween(d), RepeatMode.Reverse), label = "bar")
            Box(Modifier.width(3.5.dp).height(18.dp * (if (playing) h else 0.3f)).clip(CircleShape).background(color))
        }
    }
}

private sealed interface Page {
    data object Library : Page
    data class Album(val id: Long, val name: String) : Page
    data class Artist(val name: String) : Page
}

@Composable
private fun MusicApp(nowOpen: Boolean, setNow: (Boolean) -> Unit) {
    val c = Nexi.colors
    var tab by remember { mutableIntStateOf(0) }
    var page by remember { mutableStateOf<Page>(Page.Library) }
    var searching by remember { mutableStateOf(false) }
    var query by remember { mutableStateOf("") }
    var menu by remember { mutableStateOf<Track?>(null) }
    BackHandler(nowOpen || searching || page != Page.Library) {
        when {
            nowOpen -> setNow(false)
            searching -> { searching = false; query = "" }
            else -> page = Page.Library
        }
    }
    val miniPad = if (Music.current != null) 96.dp else 24.dp
    Box(Modifier.fillMaxSize().background(c.bg)) {
        Column(Modifier.fillMaxSize().statusBarsPadding()) {
            AnimatedContent(page, transitionSpec = { fadeIn(tween(160)) togetherWith fadeOut(tween(110)) }, label = "page") { p ->
                when (p) {
                    Page.Library -> Column(Modifier.fillMaxSize()) {
                        if (searching) {
                            SearchBar(query, { query = it }) { searching = false; query = "" }
                            TrackList(
                                remember(query, Music.tracks) {
                                    if (query.isBlank()) emptyList() else Music.tracks.filter {
                                        it.title.contains(query, true) || it.artist.contains(query, true) || it.album.contains(query, true)
                                    }
                                },
                                miniPad, showHeader = false, onMenu = { menu = it },
                            )
                        } else {
                            Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 16.dp, top = com.nexiloop.nexios.ui.appTitleInset, bottom = 10.dp), verticalAlignment = Alignment.CenterVertically) {
                                T("Music", Nexi.type.display, modifier = Modifier.weight(1f))
                                RoundButton(Icons.Search, c.surface, c.text, 44.dp) { searching = true }
                            }
                            Row(Modifier.padding(horizontal = 20.dp, vertical = 4.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                listOf("Songs", "Albums", "Artists").forEachIndexed { i, name ->
                                    val on by animateFloatAsState(if (tab == i) 1f else 0f, Motion.snappy(), label = "chip")
                                    Box(
                                        Modifier.height(40.dp).clip(CircleShape).background(c.surfaceHigh).background(c.accent.copy(alpha = on))
                                            .pressable(scaleTo = 0.94f) { tab = i }.padding(horizontal = 18.dp),
                                        contentAlignment = Alignment.Center,
                                    ) { T(name, Nexi.type.label, if (tab == i) c.onAccent else c.textDim) }
                                }
                            }
                            when {
                                !Music.loaded -> Box(Modifier.fillMaxSize())
                                Music.tracks.isEmpty() -> Empty(Icons.Music, "No music yet", "Songs in the Music folder show up here")
                                tab == 0 -> TrackList(Music.tracks, miniPad, showHeader = true, onMenu = { menu = it })
                                tab == 1 -> AlbumGrid(miniPad) { id, name -> page = Page.Album(id, name) }
                                else -> ArtistList(miniPad) { page = Page.Artist(it) }
                            }
                        }
                    }
                    is Page.Album -> {
                        val list = remember(p, Music.tracks) { Music.tracks.filter { it.albumId == p.id }.sortedBy { it.number } }
                        Detail(p.name, list.firstOrNull()?.artist.orEmpty(), list, miniPad, { page = Page.Library }) { menu = it }
                    }
                    is Page.Artist -> {
                        val list = remember(p, Music.tracks) { Music.tracks.filter { it.artist == p.name } }
                        Detail(p.name, "${list.size} ${if (list.size == 1) "song" else "songs"}", list, miniPad, { page = Page.Library }) { menu = it }
                    }
                }
            }
        }
        if (Music.current != null) MiniPlayer(Modifier.align(Alignment.BottomCenter)) { setNow(true) }
        NowPlaying(nowOpen) { setNow(false) }
        menu?.let { t ->
            Sheet({ menu = null }) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Cover(t, 52.dp, 14.dp)
                    Column(Modifier.padding(start = 14.dp)) {
                        T(t.title, Nexi.type.headline, maxLines = 1)
                        T("${t.artist} · ${t.album}", Nexi.type.label, c.textDim, maxLines = 1)
                    }
                }
                Spacer(Modifier.height(14.dp))
                MenuRow(Icons.Queue, "Play next") { Music.playNext(t); menu = null }
                MenuRow(Icons.Layers, "Go to album") { page = Page.Album(t.albumId, t.album); searching = false; menu = null }
                MenuRow(Icons.User, "Go to artist") { page = Page.Artist(t.artist); searching = false; menu = null }
                MenuRow(Icons.Share, "Share") {
                    menu = null
                    val ctx = com.nexiloop.nexios.NexiApp.instance
                    ctx.startActivity(
                        Intent.createChooser(
                            Intent(Intent.ACTION_SEND).setType("audio/*").putExtra(Intent.EXTRA_STREAM, t.uri)
                                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION),
                            null,
                        ).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
                    )
                }
            }
        }
    }
}

@Composable
private fun MenuRow(icon: NexiIcon, label: String, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().height(54.dp).clip(Squircle(16.dp)).pressable(scaleTo = 0.98f, onClick = onClick).padding(horizontal = 6.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Icon(icon, Nexi.colors.text, 22.dp)
        T(label, Nexi.type.body, modifier = Modifier.padding(start = 16.dp))
    }
}

@Composable
private fun SearchBar(query: String, onQuery: (String) -> Unit, onClose: () -> Unit) {
    val c = Nexi.colors
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { focus.requestFocus() }
    Row(Modifier.fillMaxWidth().padding(start = 16.dp, end = 16.dp, top = 18.dp, bottom = 8.dp), verticalAlignment = Alignment.CenterVertically) {
        Row(
            Modifier.weight(1f).height(48.dp).clip(CircleShape).background(c.surfaceHigh).padding(horizontal = 16.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Icon(Icons.Search, c.textDim, 20.dp)
            Box(Modifier.weight(1f).padding(start = 10.dp)) {
                if (query.isEmpty()) T("Songs, albums, artists", Nexi.type.body, c.textFaint)
                BasicTextField(
                    query, onQuery, Modifier.fillMaxWidth().focusRequester(focus), singleLine = true,
                    textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = SolidColor(c.accent),
                    keyboardOptions = KeyboardOptions(imeAction = ImeAction.Search),
                )
            }
        }
        Spacer(Modifier.width(8.dp))
        RoundButton(Icons.Close, c.glassHigh, c.text, 44.dp, onClose)
    }
}

@Composable
private fun TrackRow(t: Track, number: Int?, onMenu: () -> Unit, onClick: () -> Unit) {
    val c = Nexi.colors
    val isCurrent = Music.current?.id == t.id
    Row(
        Modifier.fillMaxWidth().height(68.dp).pressable(scaleTo = 0.985f, onLongClick = onMenu, onClick = onClick).padding(start = 20.dp, end = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        if (number != null) {
            Box(Modifier.width(32.dp), contentAlignment = Alignment.CenterStart) {
                if (isCurrent) Bars(Music.playing, c.accent) else T("$number", Nexi.type.body, c.textDim)
            }
        } else {
            Box(contentAlignment = Alignment.Center) {
                Cover(t, 48.dp, 13.dp)
                if (isCurrent) {
                    Box(Modifier.size(48.dp).clip(Squircle(13.dp)).background(Color.Black.copy(alpha = 0.45f)), contentAlignment = Alignment.Center) {
                        Bars(Music.playing, Color.White)
                    }
                }
            }
            Spacer(Modifier.width(14.dp))
        }
        Column(Modifier.weight(1f)) {
            T(t.title, Nexi.type.body.copy(fontWeight = androidx.compose.ui.text.font.FontWeight(550)), if (isCurrent) c.accent else c.text, maxLines = 1)
            T(if (number != null) time(t.duration) else t.artist, Nexi.type.label, c.textDim, Modifier.padding(top = 2.dp), maxLines = 1)
        }
        Box(Modifier.size(44.dp).clip(CircleShape).pressable(onClick = onMenu), contentAlignment = Alignment.Center) { Icon(Icons.More, c.textDim, 20.dp) }
    }
}

@Composable
private fun PlayButtons(list: List<Track>) {
    val c = Nexi.colors
    Row(Modifier.fillMaxWidth().padding(horizontal = 20.dp, vertical = 10.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
        Row(
            Modifier.weight(1f).height(52.dp).clip(CircleShape).background(c.accent).pressable(scaleTo = 0.96f, haptic = true) { Music.playList(list, 0, false) },
            horizontalArrangement = Arrangement.Center, verticalAlignment = Alignment.CenterVertically,
        ) {
            Icon(Icons.Play, c.onAccent, 18.dp)
            T("Play", Nexi.type.headline, c.onAccent, Modifier.padding(start = 8.dp))
        }
        Row(
            Modifier.weight(1f).height(52.dp).clip(CircleShape).background(c.surfaceHigh).pressable(scaleTo = 0.96f, haptic = true) { Music.shuffleAll(list) },
            horizontalArrangement = Arrangement.Center, verticalAlignment = Alignment.CenterVertically,
        ) {
            Icon(Icons.Shuffle, c.text, 20.dp)
            T("Shuffle", Nexi.type.headline, c.text, Modifier.padding(start = 8.dp))
        }
    }
}

@Composable
private fun TrackList(list: List<Track>, bottom: Dp, showHeader: Boolean, onMenu: (Track) -> Unit) {
    LazyColumn(Modifier.fillMaxSize(), contentPadding = PaddingValues(top = 6.dp, bottom = bottom)) {
        if (showHeader) item(key = "header") { PlayButtons(list) }
        itemsIndexed(list, key = { _, t -> t.id }) { i, t -> TrackRow(t, null, { onMenu(t) }) { Music.playList(list, i) } }
    }
}

@Composable
private fun AlbumGrid(bottom: Dp, onOpen: (Long, String) -> Unit) {
    val c = Nexi.colors
    val albums = remember(Music.tracks) { Music.tracks.groupBy { it.albumId }.values.map { it.first() to it.size }.sortedBy { it.first.album.lowercase() } }
    LazyVerticalGrid(
        GridCells.Adaptive(150.dp), Modifier.fillMaxSize(),
        contentPadding = PaddingValues(start = 20.dp, end = 20.dp, top = 14.dp, bottom = bottom),
        horizontalArrangement = Arrangement.spacedBy(14.dp), verticalArrangement = Arrangement.spacedBy(18.dp),
    ) {
        items(albums, key = { it.first.albumId }) { (t, n) ->
            Column(Modifier.pressable(scaleTo = 0.96f) { onOpen(t.albumId, t.album) }) {
                BoxWithConstraints(Modifier.fillMaxWidth().aspectRatio(1f)) { Cover(t, maxWidth, 26.dp) }
                T(t.album, Nexi.type.headline, modifier = Modifier.padding(top = 10.dp), maxLines = 1)
                T("${t.artist} · $n", Nexi.type.label, c.textDim, Modifier.padding(top = 2.dp), maxLines = 1)
            }
        }
    }
}

@Composable
private fun ArtistList(bottom: Dp, onOpen: (String) -> Unit) {
    val c = Nexi.colors
    val artists = remember(Music.tracks) { Music.tracks.groupBy { it.artist }.map { it.value.first() to it.value.size }.sortedBy { it.first.artist.lowercase() } }
    LazyColumn(Modifier.fillMaxSize(), contentPadding = PaddingValues(top = 10.dp, bottom = bottom)) {
        items(artists, key = { it.first.artist }) { (t, n) ->
            Row(
                Modifier.fillMaxWidth().height(76.dp).pressable(scaleTo = 0.985f) { onOpen(t.artist) }.padding(horizontal = 20.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Cover(t, 56.dp, 28.dp)
                Column(Modifier.weight(1f).padding(start = 16.dp)) {
                    T(t.artist, Nexi.type.headline, maxLines = 1)
                    T("$n ${if (n == 1) "song" else "songs"}", Nexi.type.label, c.textDim, Modifier.padding(top = 2.dp))
                }
                Icon(Icons.ChevronRight, c.textFaint, 20.dp)
            }
        }
    }
}

@Composable
private fun Detail(title: String, sub: String, list: List<Track>, bottom: Dp, onBack: () -> Unit, onMenu: (Track) -> Unit) {
    val c = Nexi.colors
    LazyColumn(Modifier.fillMaxSize(), contentPadding = PaddingValues(bottom = bottom)) {
        item(key = "head") {
            Column(Modifier.fillMaxWidth(), horizontalAlignment = Alignment.CenterHorizontally) {
                Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp)) { RoundButton(Icons.ChevronLeft, c.glassHigh, c.text, 44.dp, onBack) }
                Cover(list.firstOrNull(), 220.dp, 40.dp)
                T(title, Nexi.type.title, modifier = Modifier.padding(start = 24.dp, end = 24.dp, top = 20.dp), maxLines = 2, align = androidx.compose.ui.text.style.TextAlign.Center)
                T(
                    "$sub · ${time(list.sumOf { it.duration })}", Nexi.type.label, c.textDim,
                    Modifier.padding(top = 4.dp, bottom = 8.dp), maxLines = 1,
                )
                PlayButtons(list)
            }
        }
        itemsIndexed(list, key = { _, t -> t.id }) { i, t -> TrackRow(t, i + 1, { onMenu(t) }) { Music.playList(list, i) } }
    }
}

@Composable
private fun rememberPosition(): Long {
    var pos by remember { mutableLongStateOf(Music.position()) }
    LaunchedEffect(Music.playing, Music.current?.id) {
        pos = Music.position()
        while (Music.playing) { delay(250); pos = Music.position() }
    }
    return pos
}

@Composable
private fun MiniPlayer(modifier: Modifier, onOpen: () -> Unit) {
    val c = Nexi.colors
    val t = Music.current ?: return
    val pos = rememberPosition()
    Box(
        modifier.navigationBarsPadding().padding(start = 12.dp, end = 12.dp, bottom = 10.dp).fillMaxWidth().widthIn(max = 560.dp).height(68.dp)
            .clip(Squircle(24.dp)).background(c.surfaceHigh).pressable(scaleTo = 0.98f, onClick = onOpen),
    ) {
        Row(Modifier.fillMaxSize().padding(start = 10.dp, end = 6.dp), verticalAlignment = Alignment.CenterVertically) {
            Cover(t, 48.dp, 14.dp)
            Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
                T(t.title, Nexi.type.body.copy(fontWeight = androidx.compose.ui.text.font.FontWeight(600)), maxLines = 1)
                T(t.artist, Nexi.type.label, c.textDim, maxLines = 1)
            }
            Box(Modifier.size(48.dp).clip(CircleShape).pressable(scaleTo = 0.85f, haptic = true) { Music.toggle() }, contentAlignment = Alignment.Center) {
                Icon(if (Music.playing) Icons.Pause else Icons.Play, c.text, 24.dp)
            }
            Box(Modifier.size(48.dp).clip(CircleShape).pressable(scaleTo = 0.85f, haptic = true) { Music.next() }, contentAlignment = Alignment.Center) {
                Icon(Icons.Next, c.text, 22.dp)
            }
        }
        val f = if (t.duration > 0) pos.toFloat() / t.duration else 0f
        Box(Modifier.align(Alignment.BottomStart).padding(horizontal = 22.dp).fillMaxWidth().height(2.5.dp).clip(CircleShape).background(c.stroke)) {
            Box(Modifier.fillMaxWidth(f.coerceIn(0f, 1f)).height(2.5.dp).background(c.accent))
        }
    }
}

/** Thin scrubber: drag anywhere on it; it thickens while held and seeks on release. */
@Composable
private fun Scrubber(fraction: Float, onSeek: (Float) -> Unit, modifier: Modifier = Modifier, onDrag: (Float?) -> Unit = {}) {
    var width by remember { mutableFloatStateOf(1f) }
    var drag by remember { mutableStateOf<Float?>(null) }
    val thick by animateFloatAsState(if (drag != null) 1f else 0f, Motion.snappy(), label = "thick")
    Canvas(
        modifier.fillMaxWidth().height(36.dp)
            .pointerInput(Unit) { detectTapGestures { o -> onSeek((o.x / size.width).coerceIn(0f, 1f)) } }
            .pointerInput(Unit) {
                detectDragGestures(
                    onDragStart = { o -> drag = (o.x / size.width).coerceIn(0f, 1f); onDrag(drag) },
                    onDragEnd = { drag?.let(onSeek); drag = null; onDrag(null) },
                    onDragCancel = { drag = null; onDrag(null) },
                ) { change, _ -> drag = (change.position.x / size.width).coerceIn(0f, 1f); onDrag(drag) }
            },
    ) {
        width = size.width
        val h = (5.dp + 5.dp * thick).toPx()
        val y = (size.height - h) / 2
        val r = CornerRadius(h / 2)
        drawRoundRect(Color.White.copy(alpha = 0.22f), Offset(0f, y), Size(size.width, h), r)
        drawRoundRect(Color.White, Offset(0f, y), Size(size.width * (drag ?: fraction).coerceIn(0f, 1f), h), r)
    }
}

@Composable
private fun NowPlaying(open: Boolean, onClose: () -> Unit) {
    val t = Music.current
    val scope = rememberCoroutineScope()
    val offset = remember { Animatable(1f) }
    var showQueue by remember { mutableStateOf(false) }
    LaunchedEffect(open, t == null) {
        offset.animateTo(if (open && t != null) 0f else 1f, Motion.smooth())
        if (!open) showQueue = false
    }
    if (t == null || (offset.value >= 1f && !open)) return  // a file opened from another app arrives a moment later
    BackHandler(showQueue) { showQueue = false }
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val hPx = constraints.maxHeight.toFloat()
        val bmp = Music.art[t.albumId]
        val img = remember(bmp) { bmp?.asImageBitmap() }
        val (a, b) = remember(t.albumId) { tint(t.albumId) }
        Box(
            Modifier.fillMaxSize().graphicsLayer { translationY = offset.value * hPx }
                .background(Color(0xFF0B0B0F))
                .draggable(
                    rememberDraggableState { d -> scope.launch { offset.snapTo((offset.value + d / hPx).coerceIn(0f, 1f)) } },
                    Orientation.Vertical,
                    onDragStopped = { v ->
                        if (offset.value > 0.22f || v > 1400f) onClose()
                        offset.animateTo(if (offset.value > 0.22f || v > 1400f) 1f else 0f, Motion.smooth())
                    },
                ),
        ) {
            // Backdrop: the cover, blurred far past recognition, so every album gets its own colour wash.
            if (img != null) {
                Image(img, null, Modifier.fillMaxSize().blur(90.dp).graphicsLayer { alpha = 0.75f; scaleX = 1.4f; scaleY = 1.4f }, contentScale = ContentScale.Crop)
            } else {
                Box(Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(a.copy(alpha = 0.7f), b, Color(0xFF0B0B0F)))))
            }
            Box(Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(Color.Black.copy(alpha = 0.25f), Color.Black.copy(alpha = 0.62f)))))
            Column(Modifier.fillMaxSize().statusBarsPadding().navigationBarsPadding().padding(horizontal = 28.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                Row(Modifier.fillMaxWidth().padding(top = 10.dp), verticalAlignment = Alignment.CenterVertically) {
                    RoundButton(Icons.ChevronDown, Color.White.copy(alpha = 0.14f), Color.White, 44.dp, onClose)
                    Column(Modifier.weight(1f), horizontalAlignment = Alignment.CenterHorizontally) {
                        T(if (showQueue) "Up next" else "Now playing", Nexi.type.label, Color.White.copy(alpha = 0.7f))
                        if (!showQueue) T(t.album, Nexi.type.label, Color.White, maxLines = 1)
                    }
                    RoundButton(Icons.Queue, if (showQueue) Color.White else Color.White.copy(alpha = 0.14f), if (showQueue) Color.Black else Color.White, 44.dp) { showQueue = !showQueue }
                }
                Box(Modifier.weight(1f).fillMaxWidth(), contentAlignment = Alignment.Center) {
                    if (showQueue) QueueList() else BoxWithConstraints(contentAlignment = Alignment.Center) {
                        val side = minOf(maxWidth, maxHeight - 24.dp, 420.dp)
                        val scale by animateFloatAsState(if (Music.playing) 1f else 0.86f, Motion.bouncy(), label = "cover")
                        Cover(t, side, 44.dp, Modifier.graphicsLayer { scaleX = scale; scaleY = scale })
                    }
                }
                Column(Modifier.fillMaxWidth().widthIn(max = 520.dp)) {
                    T(t.title, Nexi.type.title, Color.White, maxLines = 1)
                    T(t.artist, Nexi.type.body, Color.White.copy(alpha = 0.7f), Modifier.padding(top = 2.dp), maxLines = 1)
                    val pos = rememberPosition()
                    var held by remember { mutableStateOf<Float?>(null) }
                    var seeked by remember { mutableStateOf<Long?>(null) }
                    LaunchedEffect(pos) { seeked = null }
                    val shown = held?.let { (it * t.duration).toLong() } ?: seeked ?: pos
                    Scrubber(
                        if (t.duration > 0) shown.toFloat() / t.duration else 0f,
                        { f -> seeked = (f * t.duration).toLong(); Music.seekTo(seeked!!) },
                        Modifier.padding(top = 14.dp),
                    ) { held = it }
                    Row(Modifier.fillMaxWidth()) {
                        T(time(shown), Nexi.type.caption.copy(fontFeatureSettings = "tnum"), Color.White.copy(alpha = 0.7f), Modifier.weight(1f))
                        T("-" + time(t.duration - shown), Nexi.type.caption.copy(fontFeatureSettings = "tnum"), Color.White.copy(alpha = 0.7f))
                    }
                    Row(Modifier.fillMaxWidth().padding(top = 14.dp, bottom = 26.dp), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
                        Toggle(Icons.Shuffle, Music.shuffle, false) { Music.toggleShuffle() }
                        Box(Modifier.size(64.dp).clip(CircleShape).pressable(scaleTo = 0.85f, haptic = true) { Music.previous() }, contentAlignment = Alignment.Center) {
                            Icon(Icons.Prev, Color.White, 32.dp)
                        }
                        Box(Modifier.size(84.dp).clip(CircleShape).background(Color.White).pressable(scaleTo = 0.9f, haptic = true) { Music.toggle() }, contentAlignment = Alignment.Center) {
                            Icon(if (Music.playing) Icons.Pause else Icons.Play, Color.Black, 34.dp)
                        }
                        Box(Modifier.size(64.dp).clip(CircleShape).pressable(scaleTo = 0.85f, haptic = true) { Music.next() }, contentAlignment = Alignment.Center) {
                            Icon(Icons.Next, Color.White, 32.dp)
                        }
                        Toggle(Icons.Repeat, Music.repeat != 0, Music.repeat == 2) { Music.cycleRepeat() }
                    }
                }
            }
        }
    }
}

@Composable
private fun Toggle(icon: NexiIcon, on: Boolean, one: Boolean, onClick: () -> Unit) {
    Box(
        Modifier.size(48.dp).clip(CircleShape).background(Color.White.copy(alpha = if (on) 0.95f else 0f)).pressable(scaleTo = 0.85f, haptic = true, onClick = onClick),
        contentAlignment = Alignment.Center,
    ) {
        Icon(icon, if (on) Color.Black else Color.White.copy(alpha = 0.75f), 22.dp)
        if (one) T("1", Nexi.type.caption.copy(fontWeight = androidx.compose.ui.text.font.FontWeight(700)), Color.Black)
    }
}

@Composable
private fun QueueList() {
    val state = rememberLazyListState()
    LaunchedEffect(Unit) { state.scrollToItem(Music.index.coerceAtLeast(0)) }
    LazyColumn(Modifier.fillMaxSize().padding(top = 12.dp), state = state) {
        itemsIndexed(Music.queue, key = { _, t -> t.id }) { i, t ->
            val cur = i == Music.index
            Row(
                Modifier.fillMaxWidth().height(64.dp).clip(Squircle(18.dp)).background(Color.White.copy(alpha = if (cur) 0.14f else 0f))
                    .pressable(scaleTo = 0.985f) { Music.jumpTo(i) }.padding(start = 8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Cover(t, 46.dp, 12.dp)
                Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
                    T(t.title, Nexi.type.body, Color.White, maxLines = 1)
                    T(t.artist, Nexi.type.label, Color.White.copy(alpha = 0.6f), maxLines = 1)
                }
                if (cur) Box(Modifier.padding(end = 16.dp)) { Bars(Music.playing, Color.White) }
                else Box(Modifier.size(44.dp).clip(CircleShape).pressable { Music.removeFromQueue(i) }, contentAlignment = Alignment.Center) {
                    Icon(Icons.Close, Color.White.copy(alpha = 0.6f), 18.dp)
                }
            }
        }
    }
}

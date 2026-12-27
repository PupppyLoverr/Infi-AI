package com.nexiloop.nexios.apps.files

import androidx.compose.ui.unit.sp
import android.content.Intent
import android.graphics.Bitmap
import android.media.ThumbnailUtils
import android.net.Uri
import android.os.Bundle
import android.os.Environment
import android.provider.Settings
import android.text.format.DateUtils
import android.text.format.Formatter
import android.util.LruCache
import android.util.Size
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.slideOutVertically
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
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
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.TextRange
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.TextFieldValue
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
import com.nexiloop.nexios.ui.Prefs
import com.nexiloop.nexios.ui.RoundButton
import com.nexiloop.nexios.ui.Sheet
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import java.io.File

class FilesActivity : ComponentActivity() {
    private var allowed by mutableStateOf(false)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        setContent {
            NexiTheme {
                if (allowed) FilesApp(intent.getStringExtra("path")?.let { File(it).apply { mkdirs() } }) else NeedsAccess {
                    startActivity(Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.parse("package:$packageName")))
                }
            }
        }
    }

    override fun onResume() {
        super.onResume()
        allowed = Environment.isExternalStorageManager()
    }
}

private sealed interface Place {
    data object Home : Place
    data class Dir(val dir: File) : Place
    data class Cat(val category: Category) : Place
    data object Search : Place
}

private val catIcons = mapOf(
    Category.Images to Icons.Image, Category.Videos to Icons.Video, Category.Audio to Icons.Music,
    Category.Documents to Icons.File, Category.Archives to Icons.Layers, Category.Apps to Icons.Apps,
)
private val catColors = mapOf(
    Category.Images to Color(0xFF34C3A0), Category.Videos to Color(0xFFE5564F), Category.Audio to Color(0xFFE08A2E),
    Category.Documents to Color(0xFF3B7BFF), Category.Archives to Color(0xFF8E6CF0), Category.Apps to Color(0xFF4CAF50),
)
private val sorts = listOf("Name", "Newest", "Largest")

private fun sorted(files: List<File>, sort: Int): List<File> {
    val by: Comparator<File> = when (sort) {
        1 -> compareByDescending { it.lastModified() }
        2 -> compareByDescending { if (it.isFile) it.length() else -1 }
        else -> compareBy(String.CASE_INSENSITIVE_ORDER) { it.name }
    }
    return files.sortedWith(compareByDescending<File> { it.isDirectory }.then(by))
}

@Composable
private fun NeedsAccess(onGrant: () -> Unit) {
    val c = Nexi.colors
    Box(Modifier.fillMaxSize().background(c.bg)) {
        Empty(Icons.Folder, "Files needs storage access", "Allow access to browse and manage this device's files")
        PillButton("Allow access", c.accent, c.onAccent, Modifier.align(Alignment.BottomCenter).navigationBarsPadding().padding(bottom = 48.dp), onGrant)
    }
}

@Composable
private fun FilesApp(start: File? = null) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val stack = remember { mutableStateListOf<Place>(Place.Home).apply { if (start != null) add(Place.Dir(start)) } }
    val selected = remember { mutableStateListOf<File>() }
    var sort by remember { mutableIntStateOf(Prefs.int("files_sort", 0)) }
    var hidden by remember { mutableStateOf(Prefs.bool("files_hidden", false)) }
    var menu by remember { mutableStateOf(false) }
    var naming by remember { mutableStateOf<Pair<File, Boolean>?>(null) }  // target, isRename
    var info by remember { mutableStateOf<File?>(null) }
    var confirmDelete by remember { mutableStateOf(false) }
    val place = stack.last()

    fun go(p: Place) { selected.clear(); stack += p }
    fun open(f: File) = if (f.isDirectory) go(Place.Dir(f)) else FilesEngine.open(ctx, f)
    fun toggle(f: File) { if (!selected.remove(f)) selected += f }

    BackHandler(selected.isNotEmpty() || stack.size > 1) {
        if (selected.isNotEmpty()) selected.clear() else stack.removeAt(stack.lastIndex)
    }

    Box(Modifier.fillMaxSize().background(c.bg)) {
        AnimatedContent(place, transitionSpec = { fadeIn(Motion.smooth()) togetherWith fadeOut(Motion.snappy()) }, label = "place") { p ->
            Column(Modifier.fillMaxSize().statusBarsPadding()) {
                when (p) {
                    Place.Home -> Home(onOpen = ::go, onFile = ::open)
                    Place.Search -> SearchPage(selected, hidden, ::open, ::toggle) { stack.removeAt(stack.lastIndex) }
                    is Place.Dir -> {
                        Header(p.dir.name.takeIf { p.dir != FilesEngine.root } ?: "Internal storage", onBack = { stack.removeAt(stack.lastIndex) }) {
                            RoundButton(Icons.Plus, c.surfaceHigh, c.text, 44.dp) { naming = p.dir to false }
                            Spacer(Modifier.width(8.dp))
                            RoundButton(Icons.More, c.surfaceHigh, c.text, 44.dp) { menu = true }
                        }
                        Crumbs(p.dir) { target ->
                            val i = stack.indexOfFirst { it is Place.Dir && it.dir == target }
                            if (i >= 0) { while (stack.lastIndex > i) stack.removeAt(stack.lastIndex); selected.clear() } else go(Place.Dir(target))
                        }
                        val files by produceState<List<File>?>(null, p.dir, hidden, sort, FilesEngine.revision) {
                            value = withContext(Dispatchers.IO) { sorted(FilesEngine.list(p.dir, hidden), sort) }
                        }
                        Listing(files, selected, "This folder is empty", "Tap + to add a folder", ::open, ::toggle)
                    }
                    is Place.Cat -> {
                        Header(p.category.label, onBack = { stack.removeAt(stack.lastIndex) }) {
                            RoundButton(Icons.More, c.surfaceHigh, c.text, 44.dp) { menu = true }
                        }
                        val files by produceState<List<File>?>(null, p.category, sort, FilesEngine.revision) {
                            value = withContext(Dispatchers.IO) {
                                val all = FilesEngine.walk(FilesEngine.root) { FilesEngine.categoryOf(it) == p.category }
                                if (sort == 1) all else sorted(all, sort)
                            }
                        }
                        Listing(files, selected, "No ${p.category.label.lowercase()} yet", "They'll show up here", ::open, ::toggle, showFolder = true)
                    }
                }
            }
        }

        // Bottom bars: selection actions, pending paste, progress, messages.
        Column(Modifier.align(Alignment.BottomCenter).navigationBarsPadding().padding(12.dp), horizontalAlignment = Alignment.CenterHorizontally) {
            AnimatedVisibility(FilesEngine.message.isNotEmpty(), enter = fadeIn(), exit = fadeOut()) {
                Box(Modifier.padding(bottom = 8.dp).clip(CircleShape).background(c.text).padding(horizontal = 18.dp, vertical = 10.dp)) {
                    T(FilesEngine.message, Nexi.type.label, c.bg)
                }
            }
            FilesEngine.job?.let { j ->
                Row(Modifier.padding(bottom = 8.dp).fillMaxWidth().clip(Squircle(24.dp)).background(c.surfaceHigh).padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
                    T(if (j.total == 1) "${j.title}  ${(j.frac * 100).toInt()}%" else "${j.title} ${(j.done + 1).coerceAtMost(j.total)} of ${j.total}", Nexi.type.label, modifier = Modifier.weight(1f))
                    Box(Modifier.width(120.dp).height(6.dp).clip(CircleShape).background(c.glassHigh)) {
                        Box(Modifier.fillMaxWidth(j.frac).height(6.dp).background(c.accent))
                    }
                }
            }
            val bar = Modifier.fillMaxWidth().clip(Squircle(30.dp)).background(c.surfaceHigh).padding(8.dp)
            AnimatedVisibility(selected.isNotEmpty(), enter = slideInVertically { it } + fadeIn(), exit = slideOutVertically { it } + fadeOut()) {
                Row(bar, horizontalArrangement = Arrangement.SpaceEvenly) {
                    Action(Icons.Copy, "Copy") { FilesEngine.copy(selected.toList()); selected.clear(); FilesEngine.say("Choose a folder, then Paste") }
                    Action(Icons.Send, "Move") { FilesEngine.cut(selected.toList()); selected.clear(); FilesEngine.say("Choose a folder, then Paste") }
                    Action(Icons.Share, "Share") { FilesEngine.share(ctx, selected.toList()) }
                    if (selected.size == 1) {
                        Action(Icons.Edit, "Rename") { naming = selected[0] to true }
                        Action(Icons.Info, "Info") { info = selected[0] }
                    }
                    Action(Icons.Trash, "Delete", c.danger) { confirmDelete = true }
                }
            }
            AnimatedVisibility(selected.isEmpty() && FilesEngine.clip.isNotEmpty(), enter = slideInVertically { it } + fadeIn(), exit = slideOutVertically { it } + fadeOut()) {
                Row(bar.padding(start = 12.dp), verticalAlignment = Alignment.CenterVertically) {
                    val n = FilesEngine.clip.size
                    T("${if (FilesEngine.clipIsMove) "Move" else "Copy"} $n ${if (n == 1) "item" else "items"}", Nexi.type.label, modifier = Modifier.weight(1f))
                    PillButton("Cancel", c.glassHigh, c.text, Modifier.height(44.dp)) { FilesEngine.clearClip() }
                    Spacer(Modifier.width(8.dp))
                    val dir = (place as? Place.Dir)?.dir
                    PillButton("Paste", if (dir != null) c.accent else c.glassHigh, if (dir != null) c.onAccent else c.textFaint, Modifier.height(44.dp)) {
                        if (dir != null) FilesEngine.paste(dir) else FilesEngine.say("Open a folder to paste into")
                    }
                }
            }
        }

        if (menu) Sheet({ menu = false }) {
            T("Sort by", Nexi.type.caption, c.textDim, Modifier.padding(bottom = 6.dp))
            sorts.forEachIndexed { i, name ->
                MenuRow(name, sort == i) { sort = i; Prefs.set("files_sort", i); menu = false }
            }
            if (place is Place.Dir) {
                Box(Modifier.padding(vertical = 8.dp).fillMaxWidth().height(1.dp).background(c.stroke))
                MenuRow("Show hidden files", hidden) { hidden = !hidden; Prefs.set("files_hidden", hidden); menu = false }
            }
        }
        naming?.let { (target, isRename) ->
            NameSheet(
                title = if (isRename) "Rename" else "New folder",
                initial = if (isRename) target.name else "",
                action = if (isRename) "Rename" else "Create",
                onDismiss = { naming = null },
            ) { name ->
                val ok = if (isRename) FilesEngine.rename(target, name) else FilesEngine.newFolder(target, name)
                if (ok) { naming = null; selected.clear() }
            }
        }
        info?.let { f -> InfoSheet(f) { info = null } }
        if (confirmDelete) Sheet({ confirmDelete = false }) {
            val n = selected.size
            T(if (n == 1) "Delete \"${selected[0].name}\"?" else "Delete $n items?", Nexi.type.title)
            T("This can't be undone.", Nexi.type.body, c.textDim, Modifier.padding(top = 6.dp, bottom = 20.dp))
            Row {
                PillButton("Cancel", c.glassHigh, c.text, Modifier.weight(1f)) { confirmDelete = false }
                Spacer(Modifier.width(10.dp))
                PillButton("Delete", c.danger, Color.White, Modifier.weight(1f)) {
                    FilesEngine.delete(selected.toList()); selected.clear(); confirmDelete = false
                }
            }
        }
    }
}

@Composable
private fun Header(title: String, onBack: (() -> Unit)?, actions: @Composable () -> Unit = {}) {
    val c = Nexi.colors
    Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 16.dp, top = if (onBack == null) com.nexiloop.nexios.ui.appTitleInset else 10.dp, bottom = 6.dp), verticalAlignment = Alignment.CenterVertically) {
        if (onBack != null) {
            RoundButton(Icons.ChevronLeft, c.surfaceHigh, c.text, 44.dp, onBack)
            Spacer(Modifier.width(12.dp))
        }
        T(title, if (onBack == null) Nexi.type.display else Nexi.type.title, modifier = Modifier.weight(1f), maxLines = 1)
        actions()
    }
}

@Composable
private fun Crumbs(dir: File, onPick: (File) -> Unit) {
    val c = Nexi.colors
    val chain = remember(dir) { generateSequence(dir) { if (it == FilesEngine.root) null else it.parentFile }.toList().reversed() }
    val scroll = rememberScrollState()
    LaunchedEffect(dir) { scroll.scrollTo(Int.MAX_VALUE) }
    Row(Modifier.fillMaxWidth().horizontalScroll(scroll).padding(horizontal = 20.dp, vertical = 6.dp), verticalAlignment = Alignment.CenterVertically) {
        chain.forEachIndexed { i, f ->
            if (i > 0) Icon(Icons.ChevronRight, c.textFaint, 14.dp, Modifier.padding(horizontal = 4.dp))
            val last = i == chain.lastIndex
            T(
                if (f == FilesEngine.root) "Storage" else f.name, Nexi.type.label, if (last) c.text else c.textDim,
                Modifier.clip(CircleShape).pressable(enabled = !last) { onPick(f) }.padding(horizontal = 4.dp, vertical = 4.dp),
            )
        }
    }
}

@Composable
private fun Home(onOpen: (Place) -> Unit, onFile: (File) -> Unit) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val storage = remember(FilesEngine.revision) { FilesEngine.storage() }
    val recent by produceState<List<File>>(emptyList(), FilesEngine.revision) {
        value = withContext(Dispatchers.IO) { FilesEngine.walk(FilesEngine.root, 2000) { true }.take(8) }
    }
    val counts by produceState<Map<Category, Int>>(emptyMap(), FilesEngine.revision) {
        value = withContext(Dispatchers.IO) {
            FilesEngine.walk(FilesEngine.root) { true }.groupingBy { FilesEngine.categoryOf(it) }.eachCount()
                .mapNotNull { (k, v) -> k?.let { it to v } }.toMap()
        }
    }
    LazyColumn(Modifier.fillMaxSize(), contentPadding = PaddingValues(bottom = 120.dp)) {
        item {
            Header("Files", null) { RoundButton(Icons.Search, c.surfaceHigh, c.text, 44.dp) { onOpen(Place.Search) } }
        }
        item {
            Column(Modifier.padding(horizontal = 16.dp, vertical = 6.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                listOf("Downloads" to Environment.DIRECTORY_DOWNLOADS, "Documents" to Environment.DIRECTORY_DOCUMENTS, "Pictures" to Environment.DIRECTORY_PICTURES, "Music" to Environment.DIRECTORY_MUSIC).chunked(2).forEach { pair ->
                    Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        pair.forEach { (label, d) ->
                            val dir = File(FilesEngine.root, d)
                            val n = remember(FilesEngine.revision) { dir.list()?.size ?: 0 }
                            Column(Modifier.weight(1f).clip(Squircle(26.dp)).background(c.surface).pressable { onOpen(Place.Dir(dir)) }.padding(horizontal = 17.dp, vertical = 16.dp)) {
                                FolderArt(Modifier.size(54.dp, 43.dp))
                                T(label, Nexi.type.headline.copy(fontSize = 16.5.sp), modifier = Modifier.padding(top = 13.dp), maxLines = 1)
                                T("$n ${if (n == 1) "item" else "items"}", Nexi.type.label.copy(fontSize = 13.5.sp), c.textDim, Modifier.padding(top = 1.dp))
                            }
                        }
                    }
                }
            }
        }
        if (recent.isNotEmpty()) {
            item { T("Recent", Nexi.type.headline, modifier = Modifier.padding(start = 22.dp, top = 14.dp, bottom = 6.dp)) }
            items(recent, key = { it.path }) { f -> FileRow(f, false, false, true, { onFile(f) }, null) }
        }
        item { T("On this phone", Nexi.type.headline, modifier = Modifier.padding(start = 22.dp, top = 16.dp, bottom = 6.dp)) }
        item {
            Column(Modifier.padding(horizontal = 16.dp, vertical = 8.dp).clip(Squircle(26.dp)).background(c.surface).padding(vertical = 8.dp)) {
                Category.entries.chunked(3).forEach { row ->
                    Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        row.forEach { cat ->
                            Column(
                                Modifier.weight(1f).pressable { onOpen(Place.Cat(cat)) }.padding(vertical = 12.dp),
                                horizontalAlignment = Alignment.CenterHorizontally,
                            ) {
                                val tint = catColors.getValue(cat)
                                Box(Modifier.size(42.dp).clip(CircleShape).background(tint), contentAlignment = Alignment.Center) {
                                    Icon(catIcons.getValue(cat), Color.White, 21.dp)
                                }
                                T(cat.label, Nexi.type.label, modifier = Modifier.padding(top = 7.dp))
                                if ((counts[cat] ?: 0) > 0) T("${counts[cat]}", Nexi.type.caption, c.textDim)
                            }
                        }
                    }
                }
            }
        }
        item {
            val (used, total) = storage
            val frac by animateFloatAsState(if (total == 0L) 0f else used / total.toFloat(), Motion.gentle(), label = "used")
            Column(
                Modifier.padding(horizontal = 16.dp, vertical = 8.dp).fillMaxWidth().clip(Squircle(26.dp)).background(c.surface)
                    .pressable(scaleTo = 0.98f) { onOpen(Place.Dir(FilesEngine.root)) }.padding(20.dp),
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        T("Phone storage", Nexi.type.headline)
                        Row(Modifier.padding(top = 10.dp), verticalAlignment = Alignment.Bottom) {
                            T(Formatter.formatShortFileSize(ctx, used), Nexi.type.display)
                            T("of ${Formatter.formatShortFileSize(ctx, total)}", Nexi.type.label, c.textDim,
                                Modifier.padding(start = 8.dp, bottom = 5.dp))
                        }
                    }
                    Icon(Icons.ChevronRight, c.textFaint, 20.dp)
                }
                Box(Modifier.padding(top = 16.dp).fillMaxWidth().height(13.dp).clip(CircleShape).background(c.glassHigh)) {
                    Box(Modifier.fillMaxWidth(frac).height(13.dp).clip(CircleShape).background(if (frac > 0.9f) c.danger else c.accent))
                }
            }
        }
        item {
            val link = com.nexiloop.nexios.sys.Link
            Box(Modifier.padding(horizontal = 16.dp, vertical = 6.dp).clip(Squircle(22.dp)).background(c.surface)) {
                com.nexiloop.nexios.apps.settings.Item(link.peerName.ifBlank { "Nexi Link" },
                    if (link.connected) "Browse computer" else "Connect to a computer", Icons.Laptop, chevron = true, onClick = {
                        ctx.startActivity(android.content.Intent(ctx, com.nexiloop.nexios.apps.settings.LinkActivity::class.java))
                    })
            }
        }
    }
}

@Composable
private fun FolderArt(modifier: Modifier) = androidx.compose.foundation.Canvas(modifier) {
    val r = androidx.compose.ui.geometry.CornerRadius(size.height * .15f)
    drawRoundRect(Color(0xFFF2A30F), size = androidx.compose.ui.geometry.Size(size.width * .5f, size.height * .6f), cornerRadius = r)
    drawRoundRect(Color(0xFFF2A30F), androidx.compose.ui.geometry.Offset(0f, size.height * .13f), androidx.compose.ui.geometry.Size(size.width, size.height * .6f), r)
    drawRoundRect(androidx.compose.ui.graphics.Brush.verticalGradient(listOf(Color(0xFFFFCB57), Color(0xFFFFB62E))), androidx.compose.ui.geometry.Offset(0f, size.height * .28f), androidx.compose.ui.geometry.Size(size.width, size.height * .72f), r)
}

@Composable
private fun androidx.compose.foundation.layout.ColumnScope.Listing(
    files: List<File>?, selected: List<File>, emptyTitle: String, emptySub: String,
    onOpen: (File) -> Unit, onToggle: (File) -> Unit, showFolder: Boolean = false,
) {
    when {
        files == null -> Box(Modifier.weight(1f))
        files.isEmpty() -> Box(Modifier.weight(1f)) { Empty(Icons.Folder, emptyTitle, emptySub) }
        else -> LazyColumn(Modifier.weight(1f), contentPadding = PaddingValues(top = 4.dp, bottom = 130.dp)) {
            items(files, key = { it.path }) { f ->
                val picking = selected.isNotEmpty()
                FileRow(f, picking, f in selected, showFolder, { if (picking) onToggle(f) else onOpen(f) }, { onToggle(f) })
            }
        }
    }
}

@Composable
private fun FileRow(f: File, picking: Boolean, picked: Boolean, showFolder: Boolean, onClick: () -> Unit, onLong: (() -> Unit)?) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val sub = remember(f.path, f.lastModified()) {
        val now = System.currentTimeMillis()
        val date = if (now - f.lastModified() < DateUtils.MINUTE_IN_MILLIS) "Just now"
        else DateUtils.getRelativeTimeSpanString(f.lastModified(), now, DateUtils.MINUTE_IN_MILLIS).toString()
        when {
            f.isDirectory -> { val n = f.list()?.size ?: 0; "$n ${if (n == 1) "item" else "items"}  ·  $date" }
            showFolder -> "${Formatter.formatShortFileSize(ctx, f.length())}  ·  ${f.parentFile?.name.orEmpty()}"
            else -> "${Formatter.formatShortFileSize(ctx, f.length())}  ·  $date"
        }
    }
    Row(
        Modifier.padding(horizontal = 10.dp).fillMaxWidth().clip(Squircle(22.dp)).background(if (picked) c.accent.copy(alpha = 0.12f) else Color.Transparent)
            .pressable(scaleTo = 0.98f, onLongClick = onLong, onClick = onClick).padding(horizontal = 12.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Thumb(f, 48.dp)
        Column(Modifier.weight(1f).padding(horizontal = 14.dp)) {
            T(f.name, Nexi.type.headline.copy(fontSize = 16.sp), maxLines = 1)
            T(sub, Nexi.type.label.copy(fontSize = 13.5.sp), c.textDim, Modifier.padding(top = 2.dp), maxLines = 1)
        }
        if (picking) {
            Box(Modifier.size(24.dp).clip(CircleShape).background(if (picked) c.accent else c.glassHigh), contentAlignment = Alignment.Center) {
                if (picked) Icon(Icons.Check, c.onAccent, 14.dp, weight = 2.6f)
            }
        } else if (f.isDirectory) Icon(Icons.ChevronRight, c.textFaint, 18.dp)
    }
}

private val thumbs = object : LruCache<String, Bitmap>(24 * 1024 * 1024) {
    override fun sizeOf(key: String, value: Bitmap) = value.byteCount
}

@Composable
private fun Thumb(f: File, size: Dp) {
    val c = Nexi.colors
    val cat = remember(f.path) { if (f.isDirectory) null else FilesEngine.categoryOf(f) }
    val key = "${f.path}:${f.lastModified()}"
    val bmp by produceState<ImageBitmap?>(thumbs.get(key)?.asImageBitmap(), key) {
        if (value != null || cat !in setOf(Category.Images, Category.Videos, Category.Audio)) return@produceState
        value = withContext(Dispatchers.IO) {
            try {
                val s = Size(192, 192)
                when (cat) {
                    Category.Images -> ThumbnailUtils.createImageThumbnail(f, s, null)
                    Category.Videos -> ThumbnailUtils.createVideoThumbnail(f, s, null)
                    else -> ThumbnailUtils.createAudioThumbnail(f, s, null)
                }.also { thumbs.put(key, it) }.asImageBitmap()
            } catch (e: Exception) {
                null  // no embedded art or unreadable: keep the type icon
            }
        }
    }
    val tint = if (f.isDirectory) c.accent else cat?.let { catColors.getValue(it) } ?: c.textDim
    Box(Modifier.size(size).clip(Squircle(size * 0.3f)).background(tint.copy(alpha = 0.14f)), contentAlignment = Alignment.Center) {
        val b = bmp
        if (b != null) Image(b, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
        else Icon(if (f.isDirectory) Icons.Folder else cat?.let { catIcons.getValue(it) } ?: Icons.File, tint, size * 0.46f)
    }
}

@Composable
private fun Action(icon: NexiIcon, label: String, tint: Color = Nexi.colors.text, onClick: () -> Unit) {
    Column(
        Modifier.clip(Squircle(20.dp)).pressable(haptic = true, onClick = onClick).widthIn(min = 54.dp).padding(vertical = 8.dp, horizontal = 4.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Icon(icon, tint, 22.dp)
        T(label, Nexi.type.caption, tint, Modifier.padding(top = 4.dp))
    }
}

@Composable
private fun MenuRow(text: String, on: Boolean, onClick: () -> Unit) {
    val c = Nexi.colors
    Row(Modifier.fillMaxWidth().clip(Squircle(16.dp)).pressable(scaleTo = 0.98f, onClick = onClick).padding(vertical = 14.dp, horizontal = 4.dp), verticalAlignment = Alignment.CenterVertically) {
        T(text, Nexi.type.body, modifier = Modifier.weight(1f))
        if (on) Icon(Icons.Check, c.accent, 20.dp, weight = 2.4f)
    }
}

@Composable
private fun NameSheet(title: String, initial: String, action: String, onDismiss: () -> Unit, onDone: (String) -> Unit) {
    val c = Nexi.colors
    // Select the name without its extension, so typing replaces just that part.
    var value by remember { mutableStateOf(TextFieldValue(initial, TextRange(0, initial.substringBeforeLast('.', initial).length))) }
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { delay(120); focus.requestFocus() }
    Sheet(onDismiss) {
        T(title, Nexi.type.title)
        Box(Modifier.padding(vertical = 16.dp).fillMaxWidth().clip(Squircle(18.dp)).background(c.glassHigh).padding(16.dp)) {
            if (value.text.isEmpty()) T("Name", Nexi.type.body, c.textFaint)
            BasicTextField(
                value, { value = it }, Modifier.fillMaxWidth().focusRequester(focus), singleLine = true,
                textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = SolidColor(c.accent),
                keyboardOptions = KeyboardOptions(imeAction = ImeAction.Done), keyboardActions = KeyboardActions(onDone = { onDone(value.text) }),
            )
        }
        Row {
            PillButton("Cancel", c.glassHigh, c.text, Modifier.weight(1f), onDismiss)
            Spacer(Modifier.width(10.dp))
            PillButton(action, c.accent, c.onAccent, Modifier.weight(1f)) { onDone(value.text) }
        }
    }
}

@Composable
private fun InfoSheet(f: File, onDismiss: () -> Unit) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    val size by produceState(if (f.isFile) f.length() else -1L, f) { if (f.isDirectory) value = withContext(Dispatchers.IO) { FilesEngine.size(f) } }
    Sheet(onDismiss) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Thumb(f, 56.dp)
            T(f.name, Nexi.type.headline, modifier = Modifier.padding(start = 14.dp))
        }
        Spacer(Modifier.height(14.dp))
        listOf(
            "Kind" to if (f.isDirectory) "Folder" else (FilesEngine.categoryOf(f)?.label?.removeSuffix("s") ?: f.extension.uppercase().ifEmpty { "File" }),
            "Size" to if (size < 0) "Calculating…" else Formatter.formatFileSize(ctx, size),
            "Modified" to DateUtils.formatDateTime(ctx, f.lastModified(), DateUtils.FORMAT_SHOW_DATE or DateUtils.FORMAT_SHOW_TIME or DateUtils.FORMAT_SHOW_YEAR),
            "Location" to (f.parent ?: "").replace(FilesEngine.root.path, "Storage"),
        ).forEach { (k, v) ->
            Row(Modifier.fillMaxWidth().padding(vertical = 9.dp)) {
                T(k, Nexi.type.body, c.textDim, Modifier.width(96.dp))
                T(v, Nexi.type.body, modifier = Modifier.weight(1f))
            }
        }
    }
}

@Composable
private fun androidx.compose.foundation.layout.ColumnScope.SearchPage(
    selected: List<File>, hidden: Boolean, onOpen: (File) -> Unit, onToggle: (File) -> Unit, onClose: () -> Unit,
) {
    val c = Nexi.colors
    var query by remember { mutableStateOf("") }
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { delay(120); focus.requestFocus() }
    Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 10.dp), verticalAlignment = Alignment.CenterVertically) {
        Row(Modifier.weight(1f).height(48.dp).clip(CircleShape).background(c.surfaceHigh).padding(horizontal = 16.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.Search, c.textDim, 20.dp)
            Box(Modifier.weight(1f).padding(start = 10.dp)) {
                if (query.isEmpty()) T("Search files and folders", Nexi.type.body, c.textFaint)
                BasicTextField(
                    query, { query = it }, Modifier.fillMaxWidth().focusRequester(focus), singleLine = true,
                    textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = SolidColor(c.accent),
                    keyboardOptions = KeyboardOptions(imeAction = ImeAction.Search),
                )
            }
        }
        Spacer(Modifier.width(8.dp))
        RoundButton(Icons.Close, c.glassHigh, c.text, 44.dp, onClose)
    }
    val q = query.trim()
    val results by produceState<List<File>?>(emptyList(), q, FilesEngine.revision) {
        if (q.isEmpty()) { value = emptyList(); return@produceState }
        delay(180)
        value = withContext(Dispatchers.IO) {
            FilesEngine.root.walkTopDown()
                .onEnter { (hidden || !it.name.startsWith(".")) && it.path != FilesEngine.root.path + "/Android" }
                .filter { it != FilesEngine.root && it.name.contains(q, ignoreCase = true) && (hidden || !it.name.startsWith(".")) }
                .take(300).toList()
        }
    }
    if (q.isEmpty()) Box(Modifier.weight(1f)) { Empty(Icons.Search, "Search this device", "Find files and folders by name") }
    else Listing(results, selected, "Nothing found", "No names contain \"$q\"", onOpen, onToggle, showFolder = true)
}

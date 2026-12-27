package com.nexiloop.nexios.home

import androidx.compose.ui.unit.sp
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.draw.clip
import androidx.compose.foundation.border
import android.text.format.DateUtils
import android.Manifest
import android.content.ContentUris
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.graphics.Rect
import android.net.Uri
import android.provider.ContactsContract
import android.provider.MediaStore
import androidx.activity.compose.BackHandler
import androidx.compose.animation.core.AnimationState
import androidx.compose.animation.core.animateTo
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.TransformOrigin
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.apps.ai.Ai
import com.nexiloop.nexios.apps.ai.AiActivity
import com.nexiloop.nexios.sys.Hidden
import com.nexiloop.nexios.ui.*
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext

private class Found(val icon: NexiIcon, val title: String, val sub: String, val app: String = "", val open: (Context) -> Unit)

private fun Context.go(i: Intent) = Hidden.tryOr(Unit) { startActivity(i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }

private fun people(ctx: Context, q: String): List<Found> {
    if (ctx.checkSelfPermission(Manifest.permission.READ_CONTACTS) != PackageManager.PERMISSION_GRANTED) return emptyList()
    val uri = Uri.withAppendedPath(ContactsContract.Contacts.CONTENT_FILTER_URI, Uri.encode(q))
    return ctx.contentResolver.query(uri, arrayOf(ContactsContract.Contacts._ID, ContactsContract.Contacts.DISPLAY_NAME), null, null, null)?.use { c ->
        buildList {
            while (c.moveToNext() && size < 3) {
                val id = c.getLong(0)
                add(Found(Icons.Phone, c.getString(1).orEmpty(), "Contact", "ContactsActivity") {
                    it.go(Intent(Intent.ACTION_VIEW, ContentUris.withAppendedId(ContactsContract.Contacts.CONTENT_URI, id)))
                })
            }
        }
    }.orEmpty()
}

private fun files(ctx: Context, q: String): List<Found> {
    val base = MediaStore.Files.getContentUri("external")
    val cols = arrayOf(MediaStore.Files.FileColumns._ID, MediaStore.Files.FileColumns.DISPLAY_NAME, MediaStore.Files.FileColumns.MIME_TYPE, MediaStore.Files.FileColumns.RELATIVE_PATH, MediaStore.Files.FileColumns.TITLE)
    val like = "%" + q.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_") + "%"
    return ctx.contentResolver.query(base, cols, "(${cols[1]} LIKE ? ESCAPE '\\' OR ${cols[4]} LIKE ? ESCAPE '\\') AND ${cols[2]} IS NOT NULL", arrayOf(like, like), "${MediaStore.Files.FileColumns.DATE_MODIFIED} DESC")?.use { c ->
        buildList {
            while (c.moveToNext() && size < 4) {
                val uri = ContentUris.withAppendedId(base, c.getLong(0))
                val type = c.getString(2)
                val song = type.startsWith("audio")
                add(Found(if (type.startsWith("image")) Icons.Image else if (song) Icons.Music else Icons.File, (if (song) c.getString(4) else null) ?: c.getString(1).orEmpty(), c.getString(3).orEmpty().trimEnd('/'), if (type.startsWith("image")) "GalleryActivity" else if (song) "MusicActivity" else "FilesActivity") {
                    it.go(Intent(Intent.ACTION_VIEW).setDataAndType(uri, type).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION))
                })
            }
        }
    }.orEmpty()
}

/** Search or ask: one glass panel that drops from the top and finds apps, people and files, then offers the web and Nexi AI. */
@Composable
internal fun SearchSheet(onDismiss: () -> Unit, icon: @Composable (AppEntry, Modifier) -> Unit) {
    val ctx = LocalContext.current
    val focus = remember { FocusRequester() }
    var query by remember { mutableStateOf("") }
    var found by remember { mutableStateOf(emptyList<Found>()) }
    val appear = remember { mutableFloatStateOf(0f) }
    LaunchedEffect(Unit) {
        focus.requestFocus()
        AnimationState(0f).animateTo(1f, Motion.smooth()) { appear.floatValue = value }
    }
    BackHandler(onBack = onDismiss)
    val q = query.trim()
    LaunchedEffect(q) {
        if (q.isEmpty()) { found = emptyList(); return@LaunchedEffect }
        delay(120)
        found = withContext(Dispatchers.IO) { Hidden.tryOr(emptyList()) { people(ctx, q) } + Hidden.tryOr(emptyList()) { files(ctx, q) } }
    }
    val apps = if (q.isEmpty()) (Apps.recent() + Apps.dock.mapNotNull(Apps::byKey)).distinct().take(4)
    else Apps.all.filter { it.label.contains(q, true) }.sortedBy { !it.label.startsWith(q, true) }.take(4)

    fun web() {
        onDismiss()
        ctx.go(Intent(Intent.ACTION_VIEW, Uri.parse("https://duckduckgo.com/?q=" + Uri.encode(q))))
    }
    fun ask() {
        onDismiss()
        ctx.go(Intent(ctx, AiActivity::class.java).putExtra(AiActivity.EXTRA_ASK, q))
    }
    fun launch(app: AppEntry) { onDismiss(); Apps.launch(app, null as Rect?) }

    val p = appear.floatValue
    val leads = remember { leads(ctx) }
    Box(Modifier.fillMaxSize().pointerInput(Unit) { detectTapGestures { onDismiss() } }) {
        Frost(p)
        Column(
            Modifier.align(Alignment.TopCenter).imePadding().widthIn(max = 620.dp).fillMaxWidth()
                .graphicsLayer {
                    alpha = (p * 1.6f).coerceIn(0f, 1f)
                    translationY = (1f - p) * -size.height * .55f
                    scaleX = .7f + .3f * p
                    transformOrigin = TransformOrigin(.5f, 0f)
                }
                .ink(p).pointerInput(Unit) { detectTapGestures { } }.statusBarsPadding().padding(top = 12.dp, bottom = 22.dp),
        ) {
            Row(Modifier.padding(horizontal = 18.dp).fillMaxWidth().height(54.dp).inkField().padding(start = 18.dp, end = 10.dp), verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Search, Color.White, 20.dp)
                Box(Modifier.weight(1f).padding(horizontal = 11.dp), Alignment.CenterStart) {
                    if (query.isEmpty()) T(if (Ai.on) "Search or ask" else "Search", Nexi.type.body.copy(fontSize = 17.sp), Color.White.copy(alpha = .7f))
                    BasicTextField(
                        query, { query = it }, Modifier.fillMaxWidth().focusRequester(focus), singleLine = true,
                        textStyle = Nexi.type.body.copy(fontSize = 17.sp, color = Color.White), cursorBrush = SolidColor(Color(0xFF4DA0FF)),
                        keyboardOptions = KeyboardOptions(imeAction = ImeAction.Go),
                        keyboardActions = KeyboardActions(onGo = {
                            val first = apps.firstOrNull()
                            when {
                                q.isEmpty() -> Unit
                                first != null -> launch(first)
                                found.isNotEmpty() -> { onDismiss(); found.first().open(ctx) }
                                Ai.on && Ai.ready && q.contains(' ') -> ask()
                                else -> web()
                            }
                        }),
                    )
                }
                Box(Modifier.size(38.dp).pressable { if (query.isEmpty()) onDismiss() else query = "" }, Alignment.Center) { Icon(Icons.Close, Color.White, 18.dp) }
            }
            Column(Modifier.verticalScroll(rememberScrollState()).padding(top = 18.dp)) {
                if (apps.isNotEmpty()) {
                    Label(if (q.isEmpty()) "Suggested" else "Apps")
                    Row(Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 11.dp)) {
                        apps.forEach { app ->
                            Column(Modifier.weight(1f).pressable { launch(app) }, horizontalAlignment = Alignment.CenterHorizontally) {
                                icon(app, Modifier.size(58.dp))
                                T(app.label, Nexi.type.caption.copy(fontSize = 12.sp, fontWeight = FontWeight(570)), Color.White, Modifier.padding(top = 7.dp), maxLines = 1)
                            }
                        }
                        repeat(4 - apps.size) { Spacer(Modifier.weight(1f)) }
                    }
                }
                if (q.isEmpty()) {
                    if (leads.isNotEmpty()) Label("Pick up where you left off", Modifier.padding(top = 10.dp, bottom = 4.dp))
                    leads.forEach { f -> Result(f, icon) { onDismiss(); f.open(ctx) } }
                } else {
                    if (Ai.on) Result(Found(Icons.Sparkle, "Ask Nexi AI", q, "AiActivity") {}, icon, ::ask)
                    found.forEach { f -> Result(f, icon) { onDismiss(); f.open(ctx) } }
                    Result(Found(Icons.Globe, "Search the web", q, "BrowserActivity") {}, icon, ::web)
                }
            }
        }
    }
}

/** Things already in progress on the phone: the latest note, the next event, and a question for Nexi AI. */
private fun leads(ctx: Context): List<Found> = buildList {
    Hidden.tryOr(Unit) {
        com.nexiloop.nexios.apps.notes.Notes.load()
        com.nexiloop.nexios.apps.notes.Notes.all.filter { !it.blank }.maxByOrNull { it.modified }?.let { n ->
            add(Found(Icons.Note, n.title.ifBlank { n.plain.lineSequence().first() }, "Note edited " + DateUtils.getRelativeTimeSpanString(n.modified), "NotesActivity") { openWidget(it, WidgetKind.Notes) })
        }
    }
    val now = System.currentTimeMillis()
    NextUp.find(ctx, now)?.let { e -> add(Found(e.icon, e.title, e.detail, if (e.widget == WidgetKind.Calendar) "CalendarActivity" else "ClockActivity") { openWidget(it, e.widget) }) }
    if (Ai.on) add(Found(Icons.Sparkle, "Plan the rest of my day", "Ask Nexi AI", "AiActivity") { it.go(Intent(it, AiActivity::class.java).putExtra(AiActivity.EXTRA_ASK, "Plan the rest of my day in three short steps")) })
}

/** Black that pours from the island and clears at its lower edge. Solid when glass is off. */
@Composable
internal fun Modifier.ink(p: Float = 1f): Modifier {
    val shape = androidx.compose.foundation.shape.RoundedCornerShape(bottomStart = 46.dp, bottomEnd = 46.dp)
    if (!com.nexiloop.nexios.ui.GlassStyle.on) return clip(shape).background(Color(0xFF0B0C0F))
    return clip(shape).background(Brush.verticalGradient(0f to Color.Black, .62f to Color.Black.copy(alpha = .96f), .84f to Color.Black.copy(alpha = .8f), 1f to Color.Black.copy(alpha = .42f)))
        .border(.8.dp, Brush.verticalGradient(.7f to Color.Transparent, 1f to Color.White.copy(alpha = .32f)), shape)
}

/** The text field that sits on [ink]. */
@Composable
internal fun Modifier.inkField(): Modifier {
    val shape = androidx.compose.foundation.shape.RoundedCornerShape(27.dp)
    return clip(shape).background(if (com.nexiloop.nexios.ui.GlassStyle.on) Color(0x24FFFFFF) else com.nexiloop.nexios.ui.GlassStyle.Solid)
        .border(.8.dp, Brush.verticalGradient(listOf(Color.White.copy(alpha = .34f), Color.White.copy(alpha = .12f))), shape)
}

@Composable
private fun Label(text: String, modifier: Modifier = Modifier) =
    T(text, Nexi.type.label.copy(fontSize = 14.sp, fontWeight = FontWeight(600)), Color.White.copy(alpha = .58f), modifier.padding(horizontal = 26.dp))

@Composable
private fun Result(f: Found, icon: @Composable (AppEntry, Modifier) -> Unit, onClick: () -> Unit) {
    val app = Apps.all.firstOrNull { it.activity == f.app && it.pkg.startsWith("com.nexiloop.") }
    Row(Modifier.fillMaxWidth().pressable(scaleTo = .98f, onClick = onClick).padding(horizontal = 26.dp, vertical = 9.dp), verticalAlignment = Alignment.CenterVertically) {
        if (app != null) icon(app, Modifier.size(44.dp))
        else Box(Modifier.size(44.dp).background(Color.White.copy(alpha = .16f), androidx.compose.foundation.shape.CircleShape), Alignment.Center) { Icon(f.icon, Color.White, 20.dp) }
        Column(Modifier.weight(1f).padding(start = 14.dp)) {
            T(f.title, Nexi.type.body.copy(fontSize = 16.5.sp, fontWeight = FontWeight(570)), Color.White, maxLines = 1)
            if (f.sub.isNotBlank()) T(f.sub, Nexi.type.caption.copy(fontSize = 13.5.sp), Color.White.copy(alpha = .6f), maxLines = 1)
        }
    }
}

package com.nexiloop.nexios.home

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

private class Found(val icon: NexiIcon, val title: String, val sub: String, val open: (Context) -> Unit)

private fun Context.go(i: Intent) = Hidden.tryOr(Unit) { startActivity(i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) }

private fun people(ctx: Context, q: String): List<Found> {
    if (ctx.checkSelfPermission(Manifest.permission.READ_CONTACTS) != PackageManager.PERMISSION_GRANTED) return emptyList()
    val uri = Uri.withAppendedPath(ContactsContract.Contacts.CONTENT_FILTER_URI, Uri.encode(q))
    return ctx.contentResolver.query(uri, arrayOf(ContactsContract.Contacts._ID, ContactsContract.Contacts.DISPLAY_NAME), null, null, null)?.use { c ->
        buildList {
            while (c.moveToNext() && size < 3) {
                val id = c.getLong(0)
                add(Found(Icons.Phone, c.getString(1).orEmpty(), "Contact") {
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
                add(Found(if (type.startsWith("image")) Icons.Image else if (song) Icons.Music else Icons.File, (if (song) c.getString(4) else null) ?: c.getString(1).orEmpty(), c.getString(3).orEmpty().trimEnd('/')) {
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
    Box(Modifier.fillMaxSize().pointerInput(Unit) { detectTapGestures { onDismiss() } }) {
        Frost(p * .85f)
        Column(
            Modifier.align(Alignment.TopCenter).statusBarsPadding().imePadding().padding(horizontal = 14.dp, vertical = 12.dp).widthIn(max = 520.dp)
                .graphicsLayer {
                    alpha = p.coerceIn(0f, 1f)
                    translationY = (1f - p) * -46.dp.toPx()
                    scaleX = .92f + .08f * p; scaleY = scaleX
                    transformOrigin = TransformOrigin(.5f, 0f)
                }
                .fillMaxWidth().liquid(32.dp).pointerInput(Unit) { detectTapGestures { } }.padding(vertical = 8.dp),
        ) {
            Row(Modifier.height(50.dp).padding(horizontal = 18.dp), verticalAlignment = Alignment.CenterVertically) {
                Icon(if (Ai.on) Icons.Sparkle else Icons.Search, Color.White, 21.dp)
                Box(Modifier.weight(1f).padding(horizontal = 12.dp), Alignment.CenterStart) {
                    if (query.isEmpty()) T(if (Ai.on) "Search or ask" else "Search", Nexi.type.headline, Color.White.copy(alpha = .72f))
                    BasicTextField(
                        query, { query = it }, Modifier.fillMaxWidth().focusRequester(focus), singleLine = true,
                        textStyle = Nexi.type.headline.copy(color = Color.White), cursorBrush = SolidColor(Color.White),
                        keyboardOptions = KeyboardOptions(imeAction = ImeAction.Go),
                        keyboardActions = KeyboardActions(onGo = {
                            val first = apps.firstOrNull()
                            when {
                                q.isEmpty() -> Unit
                                first != null -> launch(first)
                                found.isNotEmpty() -> { onDismiss(); found.first().open(ctx) }
                                else -> web()
                            }
                        }),
                    )
                }
                Box(Modifier.size(32.dp).pressable { if (query.isEmpty()) onDismiss() else query = "" }, Alignment.Center) { Icon(Icons.Close, Color.White, 18.dp) }
            }
            Column(Modifier.verticalScroll(rememberScrollState())) {
                if (apps.isNotEmpty()) {
                    Row(Modifier.fillMaxWidth().padding(horizontal = 10.dp, vertical = 10.dp)) {
                        apps.forEach { app ->
                            Column(Modifier.weight(1f).pressable { launch(app) }, horizontalAlignment = Alignment.CenterHorizontally) {
                                icon(app, Modifier.size(54.dp))
                                T(app.label, Nexi.type.caption, Color.White, Modifier.padding(top = 6.dp), maxLines = 1)
                            }
                        }
                        repeat(4 - apps.size) { Spacer(Modifier.weight(1f)) }
                    }
                }
                found.forEach { f -> Result(f.icon, f.title, f.sub) { onDismiss(); f.open(ctx) } }
                if (q.isNotEmpty()) {
                    if (Ai.on) Result(Icons.Sparkle, "Ask Nexi AI", q, ::ask)
                    Result(Icons.Globe, "Search the web", q, ::web)
                }
            }
        }
    }
}

@Composable
private fun Result(icon: NexiIcon, title: String, sub: String, onClick: () -> Unit) {
    Row(Modifier.fillMaxWidth().pressable(scaleTo = .98f, onClick = onClick).padding(horizontal = 18.dp, vertical = 9.dp), verticalAlignment = Alignment.CenterVertically) {
        Box(Modifier.size(38.dp).background(Color.White.copy(alpha = .18f), androidx.compose.foundation.shape.CircleShape), Alignment.Center) { Icon(icon, Color.White, 19.dp) }
        Column(Modifier.weight(1f).padding(start = 13.dp)) {
            T(title, Nexi.type.body.copy(fontWeight = FontWeight(600)), Color.White, maxLines = 1)
            if (sub.isNotBlank()) T(sub, Nexi.type.caption, Color.White.copy(alpha = .75f), maxLines = 1)
        }
    }
}

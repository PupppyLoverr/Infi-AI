package com.nexiloop.nexios.apps.notes

import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.format.DateUtils
import android.util.Log
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.scaleIn
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.staggeredgrid.LazyVerticalStaggeredGrid
import androidx.compose.foundation.lazy.staggeredgrid.StaggeredGridCells
import androidx.compose.foundation.lazy.staggeredgrid.StaggeredGridItemSpan
import androidx.compose.foundation.lazy.staggeredgrid.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.runtime.Composable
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
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.compositeOver
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardCapitalization
import androidx.compose.ui.text.style.TextDecoration
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.NexiApp
import com.nexiloop.nexios.ui.Empty
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Motion
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.RoundButton
import com.nexiloop.nexios.ui.Sheet
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.delay
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.util.concurrent.Executors

/** In a checklist, each line of [body] is an item; a leading "\u0001" marks it done. */
data class Note(
    val id: Long, val title: String = "", val body: String = "", val color: Int = 0,
    val pinned: Boolean = false, val checklist: Boolean = false, val modified: Long = System.currentTimeMillis(),
) {
    val blank get() = title.isBlank() && body.replace(DONE, "").isBlank()
    val plain get() = if (!checklist) body else body.lines().joinToString("\n") { if (it.startsWith(DONE)) "✓ ${it.drop(1)}" else "○ $it" }
}

const val DONE = "\u0001"

/** Tints mixed over the surface colour; index 0 is the plain card. */
val noteTints = listOf(Color.Transparent, Color(0xFFF5B83D), Color(0xFFEF6F5E), Color(0xFF4FC38A), Color(0xFF4C8DFF), Color(0xFF9A72F5))

object Notes {
    var all by mutableStateOf<List<Note>>(emptyList()); private set
    private var loaded = false
    private val io = Executors.newSingleThreadExecutor()
    private val main = Handler(Looper.getMainLooper())
    private val ctx: Context get() = NexiApp.instance
    private val file get() = File(ctx.filesDir, "notes.json")

    fun load() {
        if (loaded) return
        loaded = true
        try {
            if (file.exists()) {
                val a = JSONArray(file.readText())
                all = List(a.length()) { i ->
                    a.getJSONObject(i).run {
                        Note(getLong("id"), optString("title"), optString("body"), optInt("color"), optBoolean("pinned"), optBoolean("checklist"), optLong("modified"))
                    }
                }
            }
        } catch (e: Exception) {
            Log.e("NexiNotes", "notes file unreadable, keeping a copy", e)
            runCatching { file.copyTo(File(ctx.filesDir, "notes.corrupt.json"), overwrite = true) }
        }
    }

    private val write = Runnable {
        val snapshot = all
        io.execute {
            val a = JSONArray()
            snapshot.forEach {
                a.put(
                    JSONObject().put("id", it.id).put("title", it.title).put("body", it.body).put("color", it.color)
                        .put("pinned", it.pinned).put("checklist", it.checklist).put("modified", it.modified),
                )
            }
            val tmp = File(ctx.filesDir, "notes.json.tmp")
            tmp.writeText(a.toString())
            tmp.renameTo(file)
        }
    }

    private fun save() { main.removeCallbacks(write); main.postDelayed(write, 300) }
    fun flush() { main.removeCallbacks(write); write.run() }

    fun create(title: String = "", body: String = ""): Note {
        val n = Note(System.currentTimeMillis(), title, body)
        all = all + n
        save()
        return n
    }

    fun update(n: Note) { all = all.map { if (it.id == n.id) n else it }; save() }
    fun delete(id: Long) { all = all.filter { it.id != id }; save() }
    fun get(id: Long) = all.firstOrNull { it.id == id }
}

class NotesActivity : ComponentActivity() {
    private var open by mutableStateOf<Long?>(null)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        Notes.load()
        open = savedInstanceState?.getLong("open", 0)?.takeIf { it != 0L }
        if (savedInstanceState == null) handle(intent)
        setContent { NexiTheme { NotesApp(open) { open = it } } }
    }

    override fun onNewIntent(intent: Intent) { super.onNewIntent(intent); handle(intent) }

    /** Text shared from another app becomes a new note. */
    private fun handle(intent: Intent) {
        if (intent.action != Intent.ACTION_SEND) return
        val text = intent.getStringExtra(Intent.EXTRA_TEXT) ?: return
        open = Notes.create(intent.getStringExtra(Intent.EXTRA_SUBJECT).orEmpty(), text).id
    }

    override fun onSaveInstanceState(outState: Bundle) { super.onSaveInstanceState(outState); open?.let { outState.putLong("open", it) } }
    override fun onStop() { super.onStop(); Notes.flush() }
}

@Composable
private fun tint(i: Int): Color {
    val c = Nexi.colors
    val t = noteTints.getOrElse(i) { Color.Transparent }
    return if (t == Color.Transparent) c.surface else t.copy(alpha = if (c.dark) 0.26f else 0.22f).compositeOver(c.surface)
}

private fun ago(ms: Long): String {
    val now = System.currentTimeMillis()
    return if (now - ms < DateUtils.MINUTE_IN_MILLIS) "Just now"
    else DateUtils.getRelativeTimeSpanString(ms, now, DateUtils.MINUTE_IN_MILLIS, DateUtils.FORMAT_ABBREV_RELATIVE).toString()
}

@Composable
private fun NotesApp(open: Long?, onOpen: (Long?) -> Unit) {
    val c = Nexi.colors
    fun close() {
        // An untouched new note isn't worth keeping.
        open?.let { id -> Notes.get(id)?.takeIf { it.blank }?.let { Notes.delete(id) } }
        onOpen(null)
    }
    BackHandler(open != null) { close() }
    Box(Modifier.fillMaxSize().background(c.bg)) {
        AnimatedContent(open, transitionSpec = { (fadeIn(Motion.smooth()) + scaleIn(Motion.smooth(), 0.96f)) togetherWith fadeOut(Motion.snappy()) }, label = "note") { id ->
            val note = id?.let { Notes.get(it) }
            if (note != null) Editor(note, ::close) else NoteList(onOpen)
        }
    }
}

@Composable
private fun NoteList(onOpen: (Long) -> Unit) {
    val c = Nexi.colors
    var query by remember { mutableStateOf("") }
    var single by remember { mutableStateOf(com.nexiloop.nexios.ui.Prefs.bool("notes_list", true)) }
    val q = query.trim()
    val notes = remember(Notes.all, q) {
        Notes.all.filter { q.isEmpty() || it.title.contains(q, true) || it.body.contains(q, true) }
            .sortedWith(compareByDescending<Note> { it.pinned }.thenByDescending { it.modified })
    }
    BackHandler(query.isNotEmpty()) { query = "" }
    Box(Modifier.fillMaxSize()) {
        Column(Modifier.fillMaxSize().statusBarsPadding()) {
            Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 16.dp, top = com.nexiloop.nexios.ui.appTitleInset, bottom = 10.dp),
                verticalAlignment = Alignment.CenterVertically) {
                T("Notes", Nexi.type.display, modifier = Modifier.weight(1f))
                RoundButton(if (single) Icons.Grid else Icons.Queue, c.surface, c.text, 44.dp) {
                    single = !single
                    com.nexiloop.nexios.ui.Prefs.set("notes_list", single)
                }
            }
            com.nexiloop.nexios.ui.SearchField(query, { query = it }, "Search notes", Modifier.padding(horizontal = 16.dp))
            Spacer(Modifier.height(10.dp))
            when {
                notes.isEmpty() && q.isNotEmpty() -> Empty(Icons.Search, "Nothing found", "No notes contain \"$q\"")
                notes.isEmpty() -> Empty(Icons.Note, "No notes yet", "Tap + to write your first one")
                else -> LazyVerticalStaggeredGrid(
                    StaggeredGridCells.Adaptive(158.dp), Modifier.fillMaxSize(),
                    contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 4.dp, bottom = 130.dp),
                    horizontalArrangement = Arrangement.spacedBy(10.dp), verticalItemSpacing = 10.dp,
                ) {
                    val pinned = notes.count { it.pinned }
                    if (pinned > 0) item(span = StaggeredGridItemSpan.FullLine, key = "h1") { T("Pinned", Nexi.type.caption, c.textDim, Modifier.padding(start = 6.dp, top = 6.dp)) }
                    items(notes.take(pinned), key = { it.id }) { Card(it) { onOpen(it.id) } }
                    if (pinned > 0 && pinned < notes.size) item(span = StaggeredGridItemSpan.FullLine, key = "h2") { T("All notes", Nexi.type.caption, c.textDim, Modifier.padding(start = 6.dp, top = 10.dp)) }
                    val rest = notes.drop(pinned)
                    if (single) item(span = StaggeredGridItemSpan.FullLine, key = "list") {
                        Column(Modifier.fillMaxWidth().clip(Squircle(24.dp)).background(c.surface)) {
                            rest.forEachIndexed { i, n ->
                                if (i > 0) Box(Modifier.padding(start = 16.dp).fillMaxWidth().height(.6.dp).background(c.stroke))
                                Line(n) { onOpen(n.id) }
                            }
                        }
                    } else items(rest, key = { it.id }) { Card(it) { onOpen(it.id) } }
                }
            }
        }
        Box(Modifier.align(Alignment.BottomEnd).navigationBarsPadding().padding(22.dp)) {
            RoundButton(Icons.Plus, c.accent, c.onAccent, 64.dp) { onOpen(Notes.create().id) }
        }
    }
}

@Composable
private fun Line(n: Note, onClick: () -> Unit) {
    val c = Nexi.colors
    val text = n.plain.lines().filter { it.isNotBlank() }
    Row(Modifier.fillMaxWidth().pressable(scaleTo = .98f, onClick = onClick).padding(horizontal = 16.dp, vertical = 13.dp), verticalAlignment = Alignment.CenterVertically) {
        if (n.color > 0) Box(Modifier.padding(end = 12.dp).size(8.dp).clip(CircleShape).background(noteTints[n.color.coerceIn(noteTints.indices)]))
        Column(Modifier.weight(1f)) {
            T(n.title.ifBlank { text.firstOrNull() ?: "Note" }, Nexi.type.headline, maxLines = 1)
            val preview = text.drop(if (n.title.isBlank()) 1 else 0).joinToString(", ")
            if (preview.isNotEmpty()) T(preview, Nexi.type.label, c.textDim, Modifier.padding(top = 2.dp), maxLines = 1)
        }
        T(ago(n.modified), Nexi.type.label, c.textDim, Modifier.padding(start = 12.dp))
    }
}

@Composable
private fun Card(n: Note, onClick: () -> Unit) {
    val c = Nexi.colors
    Column(Modifier.fillMaxWidth().clip(Squircle(26.dp)).background(tint(n.color)).pressable(scaleTo = 0.97f, onClick = onClick).padding(16.dp)) {
        if (n.title.isNotBlank()) T(n.title, Nexi.type.headline, maxLines = 2, modifier = Modifier.padding(bottom = 6.dp))
        if (n.checklist) {
            val lines = n.body.lines().filter { it.replace(DONE, "").isNotBlank() }
            lines.take(6).forEach { line ->
                val done = line.startsWith(DONE)
                Row(Modifier.padding(vertical = 2.dp), verticalAlignment = Alignment.CenterVertically) {
                    Tick(done, 16.dp)
                    T(
                        line.removePrefix(DONE), Nexi.type.body.copy(textDecoration = if (done) TextDecoration.LineThrough else null),
                        if (done) c.textFaint else c.textDim, Modifier.padding(start = 8.dp), maxLines = 1,
                    )
                }
            }
            if (lines.size > 6) T("+ ${lines.size - 6} more", Nexi.type.caption, c.textFaint, Modifier.padding(top = 4.dp))
        } else if (n.body.isNotBlank()) T(n.body.trim(), Nexi.type.body, c.textDim, maxLines = 8)
        T(ago(n.modified), Nexi.type.caption, c.textFaint, Modifier.padding(top = 10.dp))
    }
}

@Composable
private fun Tick(done: Boolean, size: androidx.compose.ui.unit.Dp, onClick: (() -> Unit)? = null) {
    val c = Nexi.colors
    val p by animateFloatAsState(if (done) 1f else 0f, Motion.snappy(), label = "tick")
    Box(
        Modifier.size(size).clip(CircleShape).background(c.accent.copy(alpha = p)).border(1.6.dp, if (done) Color.Transparent else c.textFaint, CircleShape)
            .then(if (onClick != null) Modifier.pressable(scaleTo = 0.8f, haptic = true, onClick = onClick) else Modifier),
        contentAlignment = Alignment.Center,
    ) { if (done) Icon(Icons.Check, c.onAccent, size * 0.6f, weight = 2.8f) }
}

@Composable
private fun Editor(note: Note, onClose: () -> Unit) {
    val c = Nexi.colors
    val ctx = LocalContext.current
    // Edits go straight to the store; this composable re-reads the live copy.
    val n = Notes.get(note.id) ?: note
    fun edit(change: Note.() -> Note) = Notes.update(n.change().copy(modified = System.currentTimeMillis()))
    var palette by remember { mutableStateOf(false) }
    var confirm by remember { mutableStateOf(false) }
    val bodyFocus = remember { FocusRequester() }
    LaunchedEffect(Unit) { if (note.blank) { delay(250); bodyFocus.requestFocus() } }

    Column(Modifier.fillMaxSize().background(tint(n.color)).statusBarsPadding().imePadding()) {
        Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            RoundButton(Icons.ChevronLeft, c.glassHigh, c.text, 44.dp, onClose)
            Spacer(Modifier.weight(1f))
            RoundButton(Icons.Pin, if (n.pinned) c.accent else c.glassHigh, if (n.pinned) c.onAccent else c.text, 44.dp) { Notes.update(n.copy(pinned = !n.pinned)) }
            Spacer(Modifier.width(8.dp))
            RoundButton(Icons.Check, if (n.checklist) c.accent else c.glassHigh, if (n.checklist) c.onAccent else c.text, 44.dp) {
                edit { if (checklist) copy(checklist = false, body = body.replace(DONE, "")) else copy(checklist = true) }
            }
            Spacer(Modifier.width(8.dp))
            RoundButton(Icons.Palette, c.glassHigh, c.text, 44.dp) { palette = true }
            Spacer(Modifier.width(8.dp))
            RoundButton(Icons.Share, c.glassHigh, c.text, 44.dp) {
                val text = listOf(n.title, n.plain).filter { it.isNotBlank() }.joinToString("\n\n")
                ctx.startActivity(Intent.createChooser(Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, text).putExtra(Intent.EXTRA_SUBJECT, n.title), null))
            }
            Spacer(Modifier.width(8.dp))
            RoundButton(Icons.Trash, c.glassHigh, c.danger, 44.dp) { if (n.blank) { Notes.delete(n.id); onClose() } else confirm = true }
        }
        Box(Modifier.padding(horizontal = 24.dp, vertical = 8.dp)) {
            if (n.title.isEmpty()) T("Title", Nexi.type.title, c.textFaint)
            BasicTextField(
                n.title, { v -> if ('\n' in v) bodyFocus.requestFocus(); edit { copy(title = v.replace("\n", "")) } }, Modifier.fillMaxWidth(),
                textStyle = Nexi.type.title.copy(color = c.text), cursorBrush = SolidColor(c.accent),
                keyboardOptions = KeyboardOptions(capitalization = KeyboardCapitalization.Sentences, imeAction = ImeAction.Next),
                keyboardActions = KeyboardActions(onNext = { bodyFocus.requestFocus() }),
            )
        }
        T("Edited ${ago(n.modified).replaceFirstChar { it.lowercase() }}", Nexi.type.caption, c.textFaint, Modifier.padding(horizontal = 24.dp))
        if (n.checklist) Checklist(n, bodyFocus) { body -> edit { copy(body = body) } }
        else Box(Modifier.weight(1f).fillMaxWidth().padding(horizontal = 24.dp, vertical = 14.dp)) {
            if (n.body.isEmpty()) T("Start writing", Nexi.type.body, c.textFaint)
            BasicTextField(
                n.body, { v -> edit { copy(body = v) } }, Modifier.fillMaxSize().focusRequester(bodyFocus),
                textStyle = Nexi.type.body.copy(color = c.text, lineHeight = Nexi.type.body.lineHeight * 1.15f), cursorBrush = SolidColor(c.accent),
                keyboardOptions = KeyboardOptions(capitalization = KeyboardCapitalization.Sentences),
            )
        }
    }

    if (palette) Sheet({ palette = false }) {
        T("Colour", Nexi.type.title, modifier = Modifier.padding(bottom = 16.dp))
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
            noteTints.forEachIndexed { i, t ->
                Box(
                    Modifier.size(46.dp).clip(CircleShape).background(if (i == 0) c.glassHigh else t)
                        .border(3.dp, if (n.color == i) c.text else Color.Transparent, CircleShape).pressable(haptic = true) { Notes.update(n.copy(color = i)); palette = false },
                )
            }
        }
    }
    if (confirm) Sheet({ confirm = false }) {
        T("Delete this note?", Nexi.type.title)
        T("This can't be undone.", Nexi.type.body, c.textDim, Modifier.padding(top = 6.dp, bottom = 20.dp))
        Row {
            PillButton("Cancel", c.glassHigh, c.text, Modifier.weight(1f)) { confirm = false }
            Spacer(Modifier.width(10.dp))
            PillButton("Delete", c.danger, Color.White, Modifier.weight(1f)) { confirm = false; onClose(); Notes.delete(n.id) }
        }
    }
}

@Composable
private fun androidx.compose.foundation.layout.ColumnScope.Checklist(n: Note, first: FocusRequester, onBody: (String) -> Unit) {
    val c = Nexi.colors
    val lines = n.body.split("\n")
    var focusRow by remember { mutableIntStateOf(-1) }
    fun put(i: Int, line: String?) = onBody(lines.toMutableList().also { if (line == null) it.removeAt(i) else it[i] = line }.joinToString("\n"))
    LazyColumn(Modifier.weight(1f).fillMaxWidth(), contentPadding = PaddingValues(start = 20.dp, end = 12.dp, top = 12.dp, bottom = 40.dp)) {
        itemsIndexed(lines) { i, line ->
            val done = line.startsWith(DONE)
            val text = line.removePrefix(DONE)
            val focus = remember { FocusRequester() }
            LaunchedEffect(focusRow) { if (focusRow == i) { focus.requestFocus(); focusRow = -1 } }
            Row(Modifier.fillMaxWidth().padding(vertical = 7.dp), verticalAlignment = Alignment.CenterVertically) {
                Tick(done, 24.dp) { put(i, if (done) text else DONE + text) }
                Box(Modifier.weight(1f).padding(start = 12.dp)) {
                    if (text.isEmpty()) T("List item", Nexi.type.body, c.textFaint)
                    BasicTextField(
                        text,
                        { v ->
                            // Enter splits the item and moves to the new row.
                            if ('\n' in v) {
                                val (a, b) = v.split("\n", limit = 2)
                                onBody(lines.toMutableList().also { it[i] = (if (done) DONE else "") + a; it.add(i + 1, b.replace("\n", " ")) }.joinToString("\n"))
                                focusRow = i + 1
                            } else put(i, (if (done) DONE else "") + v)
                        },
                        Modifier.fillMaxWidth().then(if (i == 0) Modifier.focusRequester(first) else Modifier).focusRequester(focus),
                        textStyle = Nexi.type.body.copy(color = if (done) c.textFaint else c.text, textDecoration = if (done) TextDecoration.LineThrough else null),
                        cursorBrush = SolidColor(c.accent), keyboardOptions = KeyboardOptions(capitalization = KeyboardCapitalization.Sentences),
                    )
                }
                if (lines.size > 1) Box(Modifier.size(36.dp).clip(CircleShape).pressable { put(i, null) }, contentAlignment = Alignment.Center) { Icon(Icons.Close, c.textFaint, 16.dp) }
            }
        }
        item {
            Row(
                Modifier.padding(top = 6.dp).clip(CircleShape).pressable { onBody(n.body + "\n"); focusRow = lines.size }.padding(vertical = 8.dp, horizontal = 2.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Icon(Icons.Plus, c.accent, 20.dp)
                T("Add item", Nexi.type.label, c.accent, Modifier.padding(start = 14.dp))
            }
        }
    }
}

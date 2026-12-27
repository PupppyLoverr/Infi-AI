package com.nexiloop.nexios.apps.ai

import androidx.compose.animation.core.animateFloat
import com.nexiloop.nexios.home.inkField
import androidx.compose.ui.graphics.graphicsLayer
import android.content.Context
import android.content.Intent
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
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
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.RoundButton
import com.nexiloop.nexios.ui.Sheet
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable

class AiActivity : ComponentActivity() {
    private var chat by mutableStateOf<AiChat?>(null)
    private var settings by mutableStateOf(false)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (!Ai.on) return finish()
        window.setDecorFitsSystemWindows(false)
        Ai.load()
        handle(intent)
        setContent { NexiTheme(dark = true) { AiApp(chat, { chat = it }, settings) { settings = it } } }
    }

    override fun onStart() { super.onStart(); if (!Ai.on) finish() }

    override fun onNewIntent(intent: Intent) { super.onNewIntent(intent); if (Ai.on) handle(intent) }

    /** Text selected or shared in another app, or the screen the user asked about, becomes the subject of a new chat. */
    private fun handle(intent: Intent) {
        intent.getStringExtra(EXTRA_ASK)?.takeIf { it.isNotBlank() }?.let { q ->
            chat = Ai.newChat().also { if (Ai.ready) Ai.send(it, q) else settings = true }
            return
        }
        if (intent.getBooleanExtra(EXTRA_SETTINGS, false)) { settings = true; return }
        val about = intent.getCharSequenceExtra(Intent.EXTRA_PROCESS_TEXT)?.toString()
            ?: intent.getStringExtra(Intent.EXTRA_TEXT)
        if (!about.isNullOrBlank()) {
            chat = Ai.newChat(about, intent.getStringExtra(Intent.EXTRA_SUBJECT) ?: intent.getStringExtra(EXTRA_TITLE) ?: "Selected text")
        }
    }

    companion object {
        const val EXTRA_SETTINGS = "settings"
        const val EXTRA_TITLE = "title"
        const val EXTRA_ASK = "ask"

        /** Opens Nexi AI on the content of the app that is in front right now. */
        fun askScreen(ctx: Context) {
            com.nexiloop.nexios.apps.space.Space.readFront(ctx) { title, text ->
                val i = Intent(ctx, AiActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                if (text.isNotBlank()) i.putExtra(Intent.EXTRA_TEXT, text).putExtra(EXTRA_TITLE, title.ifBlank { "This screen" })
                ctx.startActivity(i)
            }
        }
    }
}

private val starters = listOf("Summarise this", "What should I do next?", "Explain it simply", "Draft a reply")
private val openers = listOf("Plan my day in three steps", "Write a short message saying I'm running late", "Explain how a VPN works", "Give me a 20-minute workout")

@Composable
private fun AiApp(chat: AiChat?, onChat: (AiChat?) -> Unit, settings: Boolean, onSettings: (Boolean) -> Unit) {
    val c = Nexi.colors
    var history by remember { mutableStateOf(false) }
    val current = chat ?: remember { Ai.newChat() }.also { if (chat == null) LaunchedEffect(Unit) { onChat(it) } }
    BackHandler(settings && Ai.ready) { onSettings(false) }
    Box(Modifier.fillMaxSize().background(Color.Black), Alignment.TopCenter) {
        if (com.nexiloop.nexios.ui.GlassStyle.on) {
            com.nexiloop.nexios.ui.Frost(1f)
            Box(Modifier.fillMaxSize().background(androidx.compose.ui.graphics.Brush.verticalGradient(0f to Color.Black, .6f to Color.Black.copy(alpha = .94f), 1f to Color.Black.copy(alpha = .35f))))
        }
        if (settings || !Ai.ready) {
            Setup(canClose = Ai.ready && settings, hold = { onSettings(true) }) { onSettings(false) }
        } else {
            Column(Modifier.align(Alignment.TopCenter).widthIn(max = 760.dp).fillMaxSize().statusBarsPadding().imePadding().navigationBarsPadding()) {
                Row(Modifier.fillMaxWidth().padding(start = 20.dp, end = 16.dp, top = 10.dp, bottom = 6.dp), verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.weight(1f)) { if (current.messages.isNotEmpty()) Orb(50.dp, Ai.busy) }
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        RoundButton(Icons.Plus, Color(0x24FFFFFF), c.text, 44.dp) { if (!Ai.busy) onChat(Ai.newChat()) }
                        RoundButton(Icons.Clock, Color(0x24FFFFFF), c.text, 44.dp) { history = true }
                        RoundButton(Icons.Settings, Color(0x24FFFFFF), c.text, 44.dp) { onSettings(true) }
                    }
                }
                Conversation(current, Modifier.weight(1f))
                Composer(current)
            }
        }
        if (history) Sheet({ history = false }) {
            T("Chats", Nexi.type.title, modifier = Modifier.padding(bottom = 10.dp))
            val saved = Ai.chats.filter { it.messages.isNotEmpty() }
            if (saved.isEmpty()) T("No chats yet", Nexi.type.body, c.textDim, Modifier.padding(vertical = 18.dp))
            Column(Modifier.heightIn(max = 420.dp).verticalScroll(rememberScrollState())) {
                saved.forEach { ch ->
                    Row(Modifier.fillMaxWidth().clip(Squircle(18.dp)).pressable(scaleTo = 0.98f) { onChat(ch); history = false }.padding(vertical = 12.dp, horizontal = 6.dp), verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f)) {
                            T(ch.title, Nexi.type.headline, maxLines = 1)
                            T(ch.messages.last().text.replace('\n', ' '), Nexi.type.caption, c.textDim, maxLines = 1)
                        }
                        Box(Modifier.size(36.dp).pressable { if (ch === current) onChat(null); Ai.delete(ch) }, contentAlignment = Alignment.Center) { Icon(Icons.Trash, c.textDim, 18.dp) }
                    }
                }
            }
        }
    }
}

@Composable
private fun Conversation(chat: AiChat, modifier: Modifier) {
    val c = Nexi.colors
    val list = rememberLazyListState()
    val last = chat.messages.lastOrNull()
    LaunchedEffect(chat.messages.size, last?.text?.length) { if (chat.messages.isNotEmpty()) list.scrollToItem(chat.messages.lastIndex + 1) }
    if (chat.messages.isEmpty()) {
        Column(modifier.fillMaxWidth().verticalScroll(rememberScrollState()).padding(20.dp),
            verticalArrangement = Arrangement.Center, horizontalAlignment = Alignment.CenterHorizontally) {
            Orb(150.dp, true)
            T(if (chat.context.isBlank()) "How can I help?" else "Ask about ${chat.contextTitle.ifBlank { "this" }}", Nexi.type.display.copy(fontSize = 30.sp, lineHeight = 36.sp), modifier = Modifier.padding(top = 18.dp))
            T("${Ai.provider.label} · ${Ai.model}", Nexi.type.label, c.textDim, Modifier.padding(top = 6.dp), maxLines = 1)
            if (chat.context.isNotBlank()) {
                T(chat.context.replace('\n', ' '), Nexi.type.body, c.textDim, Modifier.padding(top = 10.dp).clip(Squircle(18.dp)).background(c.surface).padding(14.dp), maxLines = 4)
            }
            Column(Modifier.padding(top = 40.dp).widthIn(max = 480.dp).clip(Squircle(28.dp)).background(Color(0x1FFFFFFF))) {
                (if (chat.context.isBlank()) openers else starters).forEachIndexed { i, s ->
                    com.nexiloop.nexios.apps.settings.Item(s, icon = listOf(Icons.Calendar, Icons.Edit, Icons.Globe, Icons.Bolt)[i],
                        tint = com.nexiloop.nexios.ui.AccentPresets[i], chevron = true, onClick = { Ai.send(chat, s) })
                }
            }
        }
        return
    }
    LazyColumn(modifier.fillMaxWidth(), state = list, contentPadding = PaddingValues(horizontal = 26.dp, vertical = 10.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
        if (chat.context.isNotBlank()) item {
            Row(Modifier.clip(CircleShape).background(c.surface).padding(horizontal = 12.dp, vertical = 7.dp), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                Icon(Icons.Layers, c.textDim, 14.dp)
                T("About: ${chat.contextTitle.ifBlank { "shared text" }}", Nexi.type.caption, c.textDim, maxLines = 1)
            }
        }
        items(chat.messages) { m ->
            if (m.user) T(m.text, Nexi.type.body.copy(fontSize = 15.sp, fontWeight = androidx.compose.ui.text.font.FontWeight(520)), Color.White.copy(alpha = .58f), Modifier.padding(top = 14.dp))
            else if (m.text.isEmpty()) T("Thinking…", Nexi.type.title.copy(fontSize = 22.sp), Color.White.copy(alpha = .5f))
            else {
                // A short answer is read at a glance, so it is set large; a long one is set for reading.
                val short = m.text.length < 200 && !m.text.contains("```")
                val style = if (short) Nexi.type.title.copy(fontSize = 24.sp, lineHeight = 31.sp, fontWeight = androidx.compose.ui.text.font.FontWeight(560)) else Nexi.type.body.copy(fontSize = 17.sp, lineHeight = 25.sp)
                SelectionContainer { androidx.compose.foundation.text.BasicText(markdown(m.text, c.accent, Color(0x26FFFFFF)), style = style.copy(color = Color.White)) }
            }
        }
        item { Spacer(Modifier.height(4.dp)) }
    }
}

@Composable
private fun Composer(chat: AiChat) {
    val c = Nexi.colors
    var draft by remember(chat.id) { mutableStateOf("") }
    Row(Modifier.fillMaxWidth().padding(start = 12.dp, end = 12.dp, top = 6.dp, bottom = 10.dp), verticalAlignment = Alignment.Bottom, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Box(with(Modifier) { weight(1f).heightIn(min = 54.dp).inkField() }.padding(horizontal = 18.dp, vertical = 14.dp), contentAlignment = Alignment.CenterStart) {
            if (draft.isEmpty()) T(if (chat.messages.isEmpty()) "Ask anything" else "Ask a follow-up", Nexi.type.body.copy(fontSize = 17.sp), Color.White.copy(alpha = .7f))
            BasicTextField(draft, { draft = it }, Modifier.fillMaxWidth().heightIn(max = 140.dp), textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = SolidColor(c.accent))
        }
        if (Ai.busy) RoundButton(Icons.Close, c.surfaceHigh, c.text, 52.dp) { Ai.stop() }
        else RoundButton(Icons.Send, if (draft.isBlank()) Color(0x24FFFFFF) else c.accent, if (draft.isBlank()) c.textFaint else c.onAccent, 52.dp) {
            if (draft.isNotBlank()) { Ai.send(chat, draft); draft = "" }
        }
    }
}

@Composable
private fun Field(label: String, value: String, hint: String, secret: Boolean = false, onChange: (String) -> Unit) {
    val c = Nexi.colors
    Column(Modifier.padding(top = 14.dp)) {
        T(label, Nexi.type.caption, c.textDim, Modifier.padding(start = 6.dp, bottom = 6.dp))
        Box(Modifier.fillMaxWidth().clip(Squircle(18.dp)).background(c.surfaceHigh).padding(horizontal = 16.dp, vertical = 15.dp)) {
            if (value.isEmpty()) T(hint, Nexi.type.body, c.textFaint, maxLines = 1)
            BasicTextField(
                value, onChange, Modifier.fillMaxWidth(), singleLine = true, textStyle = Nexi.type.body.copy(color = c.text), cursorBrush = SolidColor(c.accent),
                visualTransformation = if (secret) PasswordVisualTransformation() else androidx.compose.ui.text.input.VisualTransformation.None,
            )
        }
    }
}

/** The Nexi AI orb. While it is awake it breathes and slowly turns. */
@Composable
private fun Orb(size: androidx.compose.ui.unit.Dp, awake: Boolean) {
    val pic = androidx.compose.ui.res.painterResource(com.nexiloop.nexios.R.drawable.ai_orb)
    if (!awake) return androidx.compose.foundation.Image(pic, null, Modifier.size(size))
    val t = androidx.compose.animation.core.rememberInfiniteTransition(label = "orb")
    val s by t.animateFloat(.96f, 1.04f, androidx.compose.animation.core.infiniteRepeatable(androidx.compose.animation.core.tween(1900), androidx.compose.animation.core.RepeatMode.Reverse), label = "breath")
    val a by t.animateFloat(-9f, 9f, androidx.compose.animation.core.infiniteRepeatable(androidx.compose.animation.core.tween(3700), androidx.compose.animation.core.RepeatMode.Reverse), label = "turn")
    androidx.compose.foundation.Image(pic, null, Modifier.size(size).graphicsLayer { scaleX = s; scaleY = s; rotationZ = a })
}

@Composable
private fun Setup(canClose: Boolean, hold: () -> Unit, onClose: () -> Unit) {
    val c = Nexi.colors
    val p = Ai.provider
    var key by remember(p) { mutableStateOf("") }
    var model by remember(p) { mutableStateOf(Ai.model) }
    var url by remember(p) { mutableStateOf(Ai.baseUrl) }
    var status by remember(p) { mutableStateOf("") }
    var testing by remember { mutableStateOf(false) }
    Column(Modifier.widthIn(max = 620.dp).fillMaxSize().statusBarsPadding().imePadding().navigationBarsPadding().verticalScroll(rememberScrollState()).padding(horizontal = 20.dp, vertical = 12.dp)) {
        if (!canClose) Box(Modifier.padding(top = com.nexiloop.nexios.ui.appTitleInset, bottom = 22.dp)) { Orb(96.dp, true) }
        Row(verticalAlignment = Alignment.CenterVertically) {
            if (canClose) { RoundButton(Icons.ChevronLeft, c.surfaceHigh, c.text, 44.dp, onClose); Spacer(Modifier.width(12.dp)) }
            T("Nexi AI", if (canClose) Nexi.type.title else Nexi.type.display)
        }
        T("Choose a provider. Your key is encrypted on this phone. Only the selected provider receives your prompts and key.", Nexi.type.body, c.textDim, Modifier.padding(top = 10.dp))
        Row(Modifier.padding(top = 18.dp).horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            AiProvider.entries.forEach { e ->
                val on = e == p
                Row(Modifier.clip(CircleShape).background(if (on) c.accent else c.surfaceHigh).pressable { Ai.setProvider(e) }.padding(horizontal = 13.dp, vertical = 10.dp)) {
                    T(e.label, Nexi.type.label, if (on) c.onAccent else c.text)
                }
            }
        }
        if (p == AiProvider.Custom) Field("Address (OpenAI-compatible)", url, "https://host/v1") { url = it }
        Field("API key", key, if (Ai.hasKey()) "Saved. Type to replace" else "Paste your key", secret = true) { key = it }
        Field("Model", model, "Model name") { model = it }
        if (status.isNotEmpty()) T(status, Nexi.type.body, if (status.startsWith("Connected")) c.good else c.danger, Modifier.padding(top = 14.dp, start = 6.dp))
        PillButton(if (testing) "Checking…" else "Check and save", c.accent, c.onAccent, Modifier.padding(top = 20.dp).fillMaxWidth()) {
            if (testing) return@PillButton
            if (p == AiProvider.Custom) Ai.setUrl(url)
            Ai.setModel(model)
            val before = Ai.sealedKey()
            if (key.isNotBlank()) Ai.setKey(key)
            if (!Ai.ready) { status = "Enter a key and a model first"; return@PillButton }
            hold(); testing = true; status = ""
            Ai.test { err ->
                testing = false
                status = if (err == null) "Connected to ${Ai.provider.label}" else err
                if (err == null) { key = ""; onClose() } else if (before.isNotEmpty()) Ai.restoreKey(before)
            }
        }
        if (Ai.hasKey()) {
            PillButton("Remove key", c.surfaceHigh, c.danger, Modifier.padding(top = 10.dp).fillMaxWidth()) { Ai.setKey(""); key = ""; status = "" }
        }
    }
}

private val inline = Regex("""\*\*(.+?)\*\*|`([^`]+)`|(?<![\w*])\*(?!\s)(.+?)(?<!\s)\*(?![\w*])""")

/** Renders the Markdown that models answer in: headings, bullets, bold, italic and code. */
private fun markdown(src: String, accent: Color, codeBg: Color): androidx.compose.ui.text.AnnotatedString = androidx.compose.ui.text.buildAnnotatedString {
    val bold = androidx.compose.ui.text.SpanStyle(fontWeight = androidx.compose.ui.text.font.FontWeight.SemiBold)
    var fenced = false
    src.lines().forEachIndexed { n, raw ->
        if (n > 0) append('\n')
        if (raw.trimStart().startsWith("```")) { fenced = !fenced; return@forEachIndexed }
        if (fenced) {
            pushStyle(androidx.compose.ui.text.SpanStyle(fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace, fontSize = 13.sp, background = codeBg)); append(raw); pop()
            return@forEachIndexed
        }
        var line = raw
        val head = Regex("""^#{1,6}\s+""").find(line)
        if (head != null) line = line.substring(head.value.length)
        Regex("""^(\s*)[-*•]\s+""").find(line)?.let { line = it.groupValues[1] + "•  " + line.substring(it.value.length) }
        if (head != null) pushStyle(bold)
        var at = 0
        inline.findAll(line).forEach { m ->
            append(line, at, m.range.first)
            val (b, code, i) = m.destructured
            when {
                b.isNotEmpty() -> { pushStyle(bold); append(b); pop() }
                code.isNotEmpty() -> { pushStyle(androidx.compose.ui.text.SpanStyle(fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace, color = accent, background = codeBg)); append(code); pop() }
                else -> { pushStyle(androidx.compose.ui.text.SpanStyle(fontStyle = androidx.compose.ui.text.font.FontStyle.Italic)); append(i); pop() }
            }
            at = m.range.last + 1
        }
        append(line, at, line.length)
        if (head != null) pop()
    }
}

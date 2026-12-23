package com.nexiloop.nexios.apps.calc

import android.content.ClipData
import android.content.ClipboardManager
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.foundation.background
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Motion
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.Prefs
import com.nexiloop.nexios.ui.RoundButton
import com.nexiloop.nexios.ui.Sheet
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.launch

class CalcActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        setContent { NexiTheme { CalcApp() } }
    }
}

private const val SEP = "\u001F"

private class CalcState {
    var expr by mutableStateOf(Prefs.string("calc.expr", ""))
    var error by mutableStateOf("")
    var degrees by mutableStateOf(Prefs.bool("calc.deg", true))
    /** True right after '=': the next digit starts a new sum, the next operator continues from the answer. */
    var answered by mutableStateOf(false)
    val history = mutableStateListOf<Pair<String, String>>().apply {
        Prefs.string("calc.history", "").split('\n').filter { SEP in it }.forEach { add(it.substringBefore(SEP) to it.substringAfter(SEP)) }
    }

    val preview: String
        get() {
            if (expr.isEmpty() || expr.all { it.isDigit() || it == '.' }) return ""
            return try { Calc.format(Calc.eval(Calc.balanced(expr), degrees)) } catch (e: Calc.Error) { "" }
        }

    private fun store() {
        Prefs.set("calc.expr", expr)
        Prefs.set("calc.history", history.joinToString("\n") { it.first + SEP + it.second })
    }

    fun key(k: String) {
        error = ""
        val ops = "+−×÷^"
        when (k) {
            "AC" -> { expr = ""; answered = false }
            "⌫" -> {
                answered = false
                val fn = Calc.functions.map { "$it(" }.firstOrNull { expr.endsWith(it) }
                expr = expr.dropLast(fn?.length ?: 1)
            }
            "=" -> {
                if (expr.isEmpty()) return
                try {
                    val full = Calc.balanced(expr)
                    val r = Calc.format(Calc.eval(full, degrees))
                    if (r != full) {
                        history.add(0, full to r)
                        while (history.size > 60) history.removeAt(history.lastIndex)
                    }
                    expr = r.replace(",", "")
                    answered = true
                } catch (e: Calc.Error) {
                    error = e.message.orEmpty()
                }
            }
            "( )" -> {
                val open = expr.count { it == '(' } - expr.count { it == ')' }
                val last = expr.lastOrNull()
                expr += if (open > 0 && last != null && last != '(' && last !in ops) ")" else "("
                answered = false
            }
            "±" -> {
                // Flip the sign of the number being typed.
                var i = expr.length
                while (i > 0 && (expr[i - 1].isDigit() || expr[i - 1] == '.')) i--
                expr = if (i > 0 && expr[i - 1] == '−' && (i == 1 || expr[i - 2] in "$ops(")) expr.removeRange(i - 1, i)
                else expr.substring(0, i) + "−" + expr.substring(i)
                answered = false
            }
            else -> {
                val isOp = k.length == 1 && k[0] in ops
                if (answered && !isOp && k !in listOf("%", "!", "²")) expr = ""
                answered = false
                when {
                    isOp -> {
                        if (expr.isEmpty()) { if (k == "−") expr = "−"; return store() }
                        // Typing a second operator replaces the first, except a minus used as a sign.
                        if (expr.last() in ops) {
                            if (k == "−" && expr.last() in "×÷^") expr += k
                            else expr = expr.trimEnd { it in ops }.let { if (it.isEmpty()) "" else it + k }
                        } else if (expr.last() != '(' || k == "−") expr += k
                    }
                    k == "." -> {
                        val tail = expr.takeLastWhile { it.isDigit() || it == '.' }
                        if ('.' !in tail) expr += if (tail.isEmpty()) "0." else "."
                    }
                    k in Calc.functions -> expr += "$k("
                    else -> expr += k
                }
            }
        }
        store()
    }

    fun recall(text: String) {
        expr = text.replace(",", "")
        answered = false
        error = ""
        store()
    }

    fun clearHistory() { history.clear(); store() }
}

@Composable
private fun CalcApp() {
    val c = Nexi.colors
    val s = remember { CalcState() }
    var showHistory by remember { mutableStateOf(false) }
    var sciOpen by remember { mutableStateOf(Prefs.bool("calc.sci", false)) }
    val context = androidx.compose.ui.platform.LocalContext.current
    BackHandler(showHistory) { showHistory = false }
    val shake = remember { Animatable(0f) }
    val scope = rememberCoroutineScope()
    LaunchedEffect(s.error) {
        if (s.error.isNotEmpty()) { shake.snapTo(18f); shake.animateTo(0f, Motion.bouncy()) }
    }
    BoxWithConstraints(Modifier.fillMaxSize().background(c.bg)) {
        val wide = maxWidth > maxHeight || maxWidth > 700.dp
        Column(Modifier.fillMaxSize().statusBarsPadding().navigationBarsPadding().padding(horizontal = 16.dp)) {
            Row(Modifier.fillMaxWidth().padding(top = 12.dp), verticalAlignment = Alignment.CenterVertically) {
                RoundButton(Icons.Clock, c.glassHigh, c.text, 44.dp) { showHistory = true }
                Spacer(Modifier.width(8.dp))
                Box(
                    Modifier.height(44.dp).clip(CircleShape).background(c.glassHigh)
                        .pressable(scaleTo = 0.94f) { s.degrees = !s.degrees; Prefs.set("calc.deg", s.degrees) }.padding(horizontal = 16.dp),
                    contentAlignment = Alignment.Center,
                ) { T(if (s.degrees) "DEG" else "RAD", Nexi.type.label, c.textDim) }
                if (!wide) {
                    Spacer(Modifier.width(8.dp))
                    Box(
                        Modifier.height(44.dp).clip(CircleShape).background(if (sciOpen) c.accent else c.glassHigh)
                            .pressable(scaleTo = 0.94f) { sciOpen = !sciOpen; Prefs.set("calc.sci", sciOpen) }.padding(horizontal = 16.dp),
                        contentAlignment = Alignment.Center,
                    ) { T("f(x)", Nexi.type.label, if (sciOpen) c.onAccent else c.textDim) }
                    Spacer(Modifier.weight(1f))
                    Box(
                        Modifier.height(44.dp).width(60.dp).clip(CircleShape).background(c.glassHigh)
                            .pressable(scaleTo = 0.9f, haptic = true, onLongClick = { s.key("AC") }) { s.key("⌫") },
                        contentAlignment = Alignment.Center,
                    ) { Icon(Icons.Backspace, c.text, 22.dp) }
                }
            }
            // Display
            Column(
                Modifier.weight(1f).fillMaxWidth().padding(horizontal = 8.dp, vertical = 10.dp).graphicsLayer { translationX = shake.value },
                verticalArrangement = Arrangement.Bottom, horizontalAlignment = Alignment.End,
            ) {
                val shown = s.expr.ifEmpty { "0" }
                val size = when { shown.length <= 8 -> 68.sp; shown.length <= 12 -> 52.sp; shown.length <= 18 -> 38.sp; else -> 30.sp }
                val scroll = rememberScrollState()
                LaunchedEffect(shown) { scroll.scrollTo(scroll.maxValue) }
                T(
                    pretty(shown),
                    Nexi.type.display.copy(fontSize = size, lineHeight = size * 1.1f, fontWeight = FontWeight(400), letterSpacing = (-0.03).em, fontFeatureSettings = "tnum"),
                    if (s.answered) c.accent else c.text,
                    Modifier.horizontalScroll(scroll).pressable(scaleTo = 1f, onLongClick = {
                        context.getSystemService(ClipboardManager::class.java).setPrimaryClip(ClipData.newPlainText("result", s.expr))
                    }) {},
                    maxLines = 1,
                )
                T(
                    s.error.ifEmpty { if (s.answered) "" else s.preview },
                    Nexi.type.title.copy(fontWeight = FontWeight(450), fontFeatureSettings = "tnum"),
                    if (s.error.isNotEmpty()) c.danger else c.textDim,
                    Modifier.padding(top = 6.dp).heightIn(min = 28.dp), maxLines = 1, align = TextAlign.End,
                )
            }
            // Keys
            val basic = listOf(
                listOf("AC", "( )", "%", "÷"),
                listOf("7", "8", "9", "×"),
                listOf("4", "5", "6", "−"),
                listOf("1", "2", "3", "+"),
                listOf("±", "0", ".", "="),
            )
            val sci = listOf(
                listOf("sin", "cos", "tan"),
                listOf("asin", "acos", "atan"),
                listOf("ln", "log", "√"),
                listOf("^", "²", "!"),
                listOf("π", "e", "⌫"),
            )
            // Phones: the scientific keys fold out as a strip above the keypad.
            val strip by animateFloatAsState(if (sciOpen && !wide) 1f else 0f, Motion.smooth(), label = "sci")
            if (strip > 0.01f) {
                val phoneSci = listOf(
                    listOf("sin", "cos", "tan", "ln", "log"),
                    listOf("asin", "acos", "atan", "√", "^"),
                    listOf("π", "e", "²", "!", "E"),
                )
                Box(Modifier.fillMaxWidth().height(156.dp * strip).graphicsLayer { alpha = strip; clip = true }) {
                    Pad(phoneSci, s, Modifier.fillMaxWidth().height(146.dp), true)
                }
            }
            val keysH = if (wide) this@BoxWithConstraints.maxHeight * 0.56f else (this@BoxWithConstraints.maxWidth - 32.dp) / 4 * 5 * 0.92f
            Row(Modifier.fillMaxWidth().height(keysH.coerceAtMost(this@BoxWithConstraints.maxHeight * (if (sciOpen && !wide) 0.5f else 0.62f))).padding(bottom = 14.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                if (wide) Pad(sci, s, Modifier.weight(3f), true)
                Pad(basic, s, Modifier.weight(4f), false)
            }
        }
        if (showHistory) {
            Sheet({ showHistory = false }) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    T("History", Nexi.type.title, modifier = Modifier.weight(1f))
                    if (s.history.isNotEmpty()) T("Clear", Nexi.type.label, c.accent, Modifier.pressable { s.clearHistory() }.padding(8.dp))
                }
                if (s.history.isEmpty()) {
                    T("Sums you finish with = are kept here", Nexi.type.body, c.textDim, Modifier.padding(vertical = 28.dp))
                } else {
                    LazyColumn(Modifier.heightIn(max = 420.dp).padding(top = 8.dp)) {
                        itemsIndexed(s.history) { _, (e, r) ->
                            Column(
                                Modifier.fillMaxWidth().pressable(scaleTo = 0.985f) { s.recall(r); showHistory = false }.padding(vertical = 10.dp),
                                horizontalAlignment = Alignment.End,
                            ) {
                                T(pretty(e), Nexi.type.body, c.textDim, maxLines = 1)
                                T(r, Nexi.type.title.copy(fontFeatureSettings = "tnum"), maxLines = 1)
                            }
                        }
                    }
                }
            }
        }
    }
}

/** Adds thousands separators to the numbers inside an expression. */
private fun pretty(expr: String): String = Regex("\\d+(\\.\\d*)?").replace(expr) { m ->
    val whole = m.value.substringBefore('.')
    val rest = m.value.substring(whole.length)
    val before = m.range.first.let { if (it > 0) expr[it - 1] else ' ' }
    if (before == 'E' || before == '.' || whole.length < 4) m.value
    else whole.reversed().chunked(3).joinToString(",").reversed() + rest
}

@Composable
private fun Pad(rows: List<List<String>>, s: CalcState, modifier: Modifier, small: Boolean) {
    val c = Nexi.colors
    Column(modifier.fillMaxHeight(), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        rows.forEach { row ->
            Row(Modifier.weight(1f).fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                row.forEach { k ->
                    val op = k in listOf("÷", "×", "−", "+")
                    val bg = when {
                        k == "=" -> c.accent
                        op -> c.accent.copy(alpha = 0.16f)
                        k in listOf("AC", "( )", "%") || small -> c.surfaceHigh
                        else -> c.surface
                    }
                    val fg = when {
                        k == "=" -> c.onAccent
                        op -> c.accent
                        k == "AC" -> c.danger
                        else -> c.text
                    }
                    Box(
                        Modifier.weight(1f).fillMaxHeight().clip(CircleShape).background(bg)
                            .pressable(scaleTo = 0.9f, haptic = true, onLongClick = if (k == "⌫") ({ s.key("AC") }) else null) { s.key(k) },
                        contentAlignment = Alignment.Center,
                    ) {
                        if (k == "⌫") Icon(Icons.Backspace, fg, 24.dp)
                        else T(
                            k,
                            if (small || k.length > 1) Nexi.type.headline.copy(fontSize = if (small) 17.sp else 22.sp)
                            else Nexi.type.title.copy(fontSize = if (op || k == "=") 32.sp else 28.sp, fontWeight = FontWeight(450)),
                            fg,
                        )
                    }
                }
            }
        }
    }
}

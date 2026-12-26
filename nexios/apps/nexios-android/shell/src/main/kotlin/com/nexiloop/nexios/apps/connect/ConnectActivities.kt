package com.nexiloop.nexios.apps.connect

import android.Manifest.permission.*
import android.content.ContentUris
import android.content.Intent
import android.content.pm.PackageManager
import android.database.ContentObserver
import android.database.Cursor
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.CallLog.Calls
import android.provider.ContactsContract.CommonDataKinds.Phone
import android.provider.ContactsContract.Contacts
import android.provider.Telephony.Sms
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.apps.settings.Field
import com.nexiloop.nexios.apps.settings.Item
import com.nexiloop.nexios.ui.*
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.text.DateFormat
import java.util.Date

private data class Contact(val id: Long, val name: String, val number: String, val favourite: Boolean)
private data class Call(val number: String, val name: String, val kind: Int, val date: Long)
private data class TextMessage(val id: Long, val thread: Long, val address: String, val body: String, val date: Long, val sent: Boolean)
/** The time today, the weekday this week, then the date. */
private fun stamp(date: Long): String {
    val days = java.time.temporal.ChronoUnit.DAYS.between(java.time.Instant.ofEpochMilli(date).atZone(java.time.ZoneId.systemDefault()).toLocalDate(), java.time.LocalDate.now())
    return when (days) {
        0L -> DateFormat.getTimeInstance(DateFormat.SHORT).format(Date(date))
        1L -> "Yesterday"
        in 2L..6L -> java.text.SimpleDateFormat("EEEE", java.util.Locale.getDefault()).format(Date(date))
        else -> DateFormat.getDateInstance(DateFormat.SHORT).format(Date(date))
    }
}

private enum class Page(val label: String, val icon: NexiIcon) {
    Dial("Dial", Icons.Grid), Contacts("Contacts", Icons.User), Favourites("Favourites", Icons.Star)
}

class PhoneActivity : ConnectActivity()
class ContactsActivity : ConnectActivity()
class MessagesActivity : ConnectActivity()

abstract class ConnectActivity : ComponentActivity() {
    private var refresh by mutableIntStateOf(0)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (savedInstanceState == null) take(intent)
        setContent {
            NexiTheme {
                Box(Modifier.fillMaxSize().background(Nexi.colors.bg).systemBarsPadding().imePadding(), Alignment.TopCenter) {
                    if (this@ConnectActivity is MessagesActivity) Messages() else Dialler()
                }
            }
        }
    }

    private var requested by mutableStateOf<Long?>(null)

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        take(intent)
    }
    /** A number passed in by another app, shown on the keypad ready to call. */
    private var asked by mutableStateOf<String?>(null)
    private fun take(intent: Intent) {
        intent.data?.takeIf { it.scheme == "tel" }?.let { asked = it.schemeSpecificPart }
        intent.getLongExtra(TextReceiver.THREAD, -1L).takeIf { it >= 0 }?.let { requested = it }
    }

    override fun onResume() { super.onResume(); refresh++ }

    private fun open(intent: Intent) {
        runCatching { startActivity(intent) }.onFailure { Toast.makeText(this, "No compatible app found", Toast.LENGTH_SHORT).show() }
    }
    private var pendingCall = ""
    private val callPermission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { if (it) dial(pendingCall) }
    private var pendingText: (() -> Unit)? = null
    private val smsPermission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { if (it) pendingText?.invoke(); pendingText = null }

    private fun dial(number: String) {
        if (number.isBlank()) return
        // Only the system dialler may place emergency calls.
        val emergency = runCatching {
            getSystemService(android.telephony.TelephonyManager::class.java).isEmergencyNumber(number)
        }.getOrDefault(true)
        if (!emergency && checkSelfPermission(CALL_PHONE) != PackageManager.PERMISSION_GRANTED) {
            pendingCall = number
            callPermission.launch(CALL_PHONE)
            return
        }
        open(Intent(if (emergency) Intent.ACTION_DIAL else Intent.ACTION_CALL, Uri.fromParts("tel", number, null))
            .apply { if (emergency) setPackage(getSystemService(android.telecom.TelecomManager::class.java).systemDialerPackage) })
    }

    private fun send(number: String, body: String, sent: () -> Unit) {
        if (checkSelfPermission(SEND_SMS) != PackageManager.PERMISSION_GRANTED) {
            pendingText = { send(number, body, sent) }
            smsPermission.launch(SEND_SMS)
            return
        }
        runCatching {
            val sms = getSystemService(android.telephony.SmsManager::class.java)
            sms.sendMultipartTextMessage(number, null, sms.divideMessage(body), null, null)
        }.onSuccess { sent() }.onFailure { Toast.makeText(this, "Message couldn’t be sent", Toast.LENGTH_LONG).show() }
    }

    @Composable
    private fun nameOf(number: String): String {
        val name by produceState(number, number, refresh) { value = withContext(Dispatchers.IO) { contactName(this@ConnectActivity, number) } }
        return name
    }

    private fun compose(number: String, body: String = "") {
        val uri = if (number.isBlank()) Uri.parse("smsto:") else Uri.fromParts("smsto", number, null)
        open(Intent(Intent.ACTION_SENDTO, uri).putExtra("sms_body", body))
    }
    private fun add(number: String) = open(Intent(Intent.ACTION_INSERT, Contacts.CONTENT_URI)
        .putExtra(android.provider.ContactsContract.Intents.Insert.PHONE, number))

    @Composable
    private fun Access(permission: String, title: String, explanation: String, content: @Composable () -> Unit) {
        val c = Nexi.colors
        val granted = remember(permission, refresh) { checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED }
        val request = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { refresh++ }
        if (granted) content() else {
            Column(Modifier.fillMaxWidth().clip(Squircle(24.dp)).background(c.surface).padding(18.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp)) {
                T(title, Nexi.type.headline)
                T(explanation, Nexi.type.body, c.textDim)
                T("Allow access", Nexi.type.headline, c.accent, Modifier.pressable { request.launch(permission) }.padding(vertical = 8.dp))
            }
        }
    }

    @Composable
    private fun <T> rows(uri: Uri, columns: Array<String>, order: String, limit: Int = 1000, parse: (Cursor) -> T): List<T> {
        DisposableEffect(uri) {
            val observer = object : ContentObserver(Handler(Looper.getMainLooper())) {
                override fun onChange(selfChange: Boolean) { refresh++ }
            }
            runCatching { contentResolver.registerContentObserver(uri, true, observer) }
            onDispose { contentResolver.unregisterContentObserver(observer) }
        }
        val data by produceState<List<T>>(emptyList(), uri, refresh) {
            value = withContext(Dispatchers.IO) {
                runCatching {
                    buildList {
                        contentResolver.query(uri, columns, null, null, order)?.use { cursor ->
                            while (size < limit && cursor.moveToNext()) add(parse(cursor))
                        }
                    }
                }.getOrDefault(emptyList())
            }
        }
        return data
    }

    @Composable
    private fun Header(title: String, icon: NexiIcon, onClick: () -> Unit) {
        val small = androidx.compose.ui.platform.LocalConfiguration.current.screenHeightDp < 550
        Row(Modifier.fillMaxWidth().padding(top = if (small) 4.dp else 42.dp, bottom = 14.dp),
            verticalAlignment = Alignment.CenterVertically) {
            T(title, if (small) Nexi.type.title else Nexi.type.display, modifier = Modifier.weight(1f))
            RoundButton(icon, Nexi.colors.surface, Nexi.colors.text, 44.dp, onClick)
        }
    }

    @Composable
    private fun Person(name: String, detail: String, action: NexiIcon, onAction: () -> Unit, open: () -> Unit) {
        val c = Nexi.colors
        val tint = AccentPresets[name.hashCode().mod(AccentPresets.size)]
        Row(Modifier.fillMaxWidth().pressable(onClick = open).padding(horizontal = 12.dp, vertical = 11.dp),
            verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.size(44.dp).clip(CircleShape).background(tint.copy(.14f)), Alignment.Center) {
                T(name.take(1).uppercase(), Nexi.type.headline, tint)
            }
            Column(Modifier.weight(1f).padding(horizontal = 12.dp)) {
                T(name, Nexi.type.headline, maxLines = 1)
                T(detail, Nexi.type.label, c.textDim, maxLines = 2)
            }
            RoundButton(action, c.surface, c.textDim, 44.dp, onAction)
        }
    }

    @Composable
    private fun Conversation(name: String, text: String, time: String, open: () -> Unit) {
        val c = Nexi.colors
        val tint = AccentPresets[Math.floorMod(name.hashCode(), AccentPresets.size)]
        Row(Modifier.fillMaxWidth().pressable(scaleTo = .98f, onClick = open).padding(vertical = 11.dp), verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.size(48.dp).clip(CircleShape).background(tint.copy(alpha = .16f)), Alignment.Center) { T(name.take(1).uppercase(), Nexi.type.headline, tint) }
            Column(Modifier.weight(1f).padding(start = 14.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    T(name, Nexi.type.headline, modifier = Modifier.weight(1f), maxLines = 1)
                    T(time, Nexi.type.label, c.textDim, Modifier.padding(start = 10.dp))
                }
                T(text, Nexi.type.label, c.textDim, Modifier.padding(top = 2.dp), maxLines = 1)
            }
        }
    }

    @Composable
    private fun Dialler() {
        val c = Nexi.colors
        var page by rememberSaveable { mutableStateOf(if (this is ContactsActivity) Page.Contacts else Page.Dial) }
        var number by rememberSaveable { mutableStateOf("") }
        LaunchedEffect(asked) { asked?.let { number = it; page = Page.Dial; asked = null } }
        var search by rememberSaveable { mutableStateOf("") }
        val layout = androidx.compose.ui.platform.LocalConfiguration.current
        val wide = layout.screenWidthDp >= 660 && page == Page.Dial
        var selected by remember { mutableStateOf<Contact?>(null) }
        Column(Modifier.widthIn(max = if (wide) 1000.dp else 560.dp).fillMaxSize()) {
            Column(Modifier.weight(1f).padding(horizontal = 18.dp)) {
                Header(page.label, Icons.Plus) { add(number) }
                if (page == Page.Dial) {
                    val history = @Composable {
                        Access(READ_CALL_LOG, "Recent calls", "Allow Phone to show your call history here.") {
                            val calls = rows(Calls.CONTENT_URI, arrayOf(Calls.NUMBER, Calls.CACHED_NAME, Calls.TYPE, Calls.DATE),
                                "${Calls.DATE} DESC", 100) { Call(it.getString(0).orEmpty(), it.getString(1).orEmpty(), it.getInt(2), it.getLong(3)) }
                            LazyColumn(Modifier.fillMaxWidth().clip(Squircle(24.dp)).background(c.surface)) {
                                if (calls.isEmpty()) item { Item("No recent calls", "Use the keypad to dial a number", Icons.Phone) }
                                items(calls) { call ->
                                    val kind = when (call.kind) { Calls.MISSED_TYPE -> "Missed"; Calls.OUTGOING_TYPE -> "Outgoing"; else -> "Incoming" }
                                    Person(call.name.ifBlank { if (call.number.isBlank()) "Unknown" else nameOf(call.number) }, "${stamp(call.date)} · $kind",
                                        Icons.Message, { compose(call.number) }) { number = call.number }
                                }
                            }
                        }
                    }
                    val keypad = @Composable {
                        Keypad(number, { number = it.take(60) }, { dial(number) }, small = layout.screenHeightDp < 620)
                    }
                    if (wide) Row(Modifier.weight(1f), Arrangement.spacedBy(18.dp)) {
                        Box(Modifier.weight(1f)) { history() }
                        Box(Modifier.weight(1f)) { keypad() }
                    } else {
                        Box(Modifier.weight(1f)) { history() }
                        keypad()
                    }
                } else {
                    SearchField(search, { search = it }, "Search contacts")
                    Spacer(Modifier.height(12.dp))
                    Access(READ_CONTACTS, "Your contacts", "Show names and numbers saved on this phone.") {
                        val contacts = rows(Phone.CONTENT_URI, arrayOf(Phone.CONTACT_ID, Phone.DISPLAY_NAME, Phone.NUMBER, Phone.STARRED),
                            "${Phone.DISPLAY_NAME} COLLATE LOCALIZED ASC", Int.MAX_VALUE) {
                            Contact(it.getLong(0), it.getString(1).orEmpty(), it.getString(2).orEmpty(), it.getInt(3) != 0)
                        }
                        val list = contacts.filter { (page != Page.Favourites || it.favourite) &&
                            (it.name.contains(search, true) || it.number.contains(search)) }
                        LazyColumn(Modifier.fillMaxWidth().clip(Squircle(24.dp)).background(c.surface)) {
                            if (list.isEmpty()) item { Item(if (page == Page.Favourites) "No favourites" else "No contacts found",
                                if (page == Page.Favourites) "Star contacts in their details" else "Tap + to add a contact", Icons.User) }
                            items(list) { contact ->
                                Person(contact.name.ifBlank { contact.number }, contact.number, Icons.Phone, { dial(contact.number) }) { selected = contact }
                            }
                        }
                    }
                }
            }
            TabBar(Page.entries.map { it.icon to it.label }, page.ordinal, Modifier.align(Alignment.CenterHorizontally)) { page = Page.entries[it]; search = "" }
        }
        selected?.let { person ->
            BackHandler { selected = null }
            Sheet({ selected = null }) {
                T(person.name, Nexi.type.title)
                Item(person.number, icon = Icons.Phone, onClick = { dial(person.number) })
                Item("Message", icon = Icons.Message, onClick = { compose(person.number) })
                Item("Contact details", icon = Icons.User, onClick = {
                    open(Intent(Intent.ACTION_VIEW, ContentUris.withAppendedId(Contacts.CONTENT_URI, person.id)))
                })
            }
        }
    }

    @Composable
    private fun Keypad(number: String, change: (String) -> Unit, call: () -> Unit, small: Boolean) {
        val c = Nexi.colors
        val keys = listOf("", "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ", "", "+", "")
        Column(Modifier.fillMaxWidth().padding(vertical = if (small) 0.dp else 10.dp), horizontalAlignment = Alignment.CenterHorizontally) {
            T(number, if (small) Nexi.type.title else Nexi.type.display, maxLines = 1, align = TextAlign.Center)
            repeat(4) { row ->
                Row {
                    repeat(3) { col ->
                        val i = row * 3 + col
                        val digit = "123456789*0#"[i]
                        Column(Modifier.weight(1f).height(if (small) 39.dp else 64.dp)
                            .pressable(haptic = true, onLongClick = { change(number + if (digit == '0') '+' else digit) }) { change(number + digit) },
                            verticalArrangement = Arrangement.Center, horizontalAlignment = Alignment.CenterHorizontally) {
                            T("$digit", Nexi.type.title.copy(fontSize = if (small) 20.sp else 27.sp))
                            if (!small) T(keys[i], Nexi.type.caption, c.textDim)
                        }
                    }
                }
            }
            Row(Modifier.fillMaxWidth(), Arrangement.SpaceEvenly, Alignment.CenterVertically) {
                RoundButton(Icons.Message, c.surface, c.text, 44.dp) { compose(number) }
                RoundButton(Icons.Phone, Color(0xFF26B953), Color.White, if (small) 44.dp else 60.dp, call)
                Box(Modifier.size(44.dp).pressable(onLongClick = { change("") }) { change(number.dropLast(1)) }, Alignment.Center) {
                    Icon(Icons.Backspace, c.text)
                }
            }
        }
    }

    @Composable
    private fun NewMessage(back: () -> Unit, sent: (Long?) -> Unit) {
        val c = Nexi.colors
        var to by rememberSaveable { mutableStateOf("") }
        var body by rememberSaveable { mutableStateOf("") }
        BackHandler(onBack = back)
        Column(Modifier.widthIn(max = 680.dp).fillMaxSize().padding(18.dp)) {
            Row(Modifier.padding(top = 8.dp, bottom = 14.dp), verticalAlignment = Alignment.CenterVertically) {
                RoundButton(Icons.ChevronLeft, c.surface, c.text, 44.dp, back)
                T("New message", Nexi.type.title, modifier = Modifier.padding(start = 14.dp))
            }
            Field(to, { to = it }, "Phone number")
            Spacer(Modifier.weight(1f))
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
                Field(body, { body = it }, "Text message", modifier = Modifier.weight(1f))
                RoundButton(Icons.Send, c.accent, c.onAccent, 48.dp) {
                    val number = to.trim()
                    if (number.any(Char::isDigit) && body.isNotBlank()) send(number, body.trim()) {
                        sent(runCatching { android.provider.Telephony.Threads.getOrCreateThreadId(this@ConnectActivity, number) }.getOrNull())
                    }
                }
            }
        }
    }

    @Composable
    private fun Messages() {
        val c = Nexi.colors
        var query by rememberSaveable { mutableStateOf("") }
        var thread by rememberSaveable { mutableStateOf<Long?>(null) }
        var writing by rememberSaveable { mutableStateOf(false) }
        LaunchedEffect(requested) { requested?.let { thread = it; writing = false; requested = null } }
        LaunchedEffect(thread, refresh) { thread?.let { TextReceiver.clear(this@ConnectActivity, it) } }
        if (writing) {
            NewMessage({ writing = false }) { writing = false; thread = it }
            return
        }
        Column(Modifier.widthIn(max = 680.dp).fillMaxSize().padding(18.dp)) {
            if (thread == null) {
                Header("Messages", Icons.Edit) { writing = true }
                SearchField(query, { query = it }, "Search messages")
                Spacer(Modifier.height(12.dp))
            }
            Access(READ_SMS, "Messages on this phone", "Allow SMS access to read and send texts here.") {
                val messages = rows(Sms.CONTENT_URI, arrayOf(Sms._ID, Sms.THREAD_ID, Sms.ADDRESS, Sms.BODY, Sms.DATE, Sms.TYPE),
                    "${Sms.DATE} DESC") {
                    TextMessage(it.getLong(0), it.getLong(1), it.getString(2).orEmpty(), it.getString(3).orEmpty(),
                        it.getLong(4), it.getInt(5) == Sms.MESSAGE_TYPE_SENT)
                }
                val selected = messages.filter { it.thread == thread }
                if (selected.isEmpty()) {
                    LaunchedEffect(messages) { if (messages.isNotEmpty()) thread = null }
                    val conversations = messages.filter { it.address.contains(query, true) || it.body.contains(query, true) }.distinctBy { it.thread }
                    LazyColumn(Modifier.weight(1f, fill = false).fillMaxWidth()) {
                        if (conversations.isEmpty()) item { Item("No messages", "Tap the pencil to start a conversation", Icons.Message) }
                        items(conversations, key = { it.thread }) { m ->
                            Conversation(nameOf(m.address), m.body.replace('\n', ' '), stamp(m.date)) { thread = m.thread }
                        }
                    }
                    T("Picture messages open in Android Messages", Nexi.type.caption, c.textDim,
                        Modifier.pressable { packageManager.getLaunchIntentForPackage("com.android.messaging")?.let(::open) }.padding(12.dp))
                } else {
                    BackHandler { thread = null }
                    val first = selected.first()
                    val name = nameOf(first.address)
                    Row(Modifier.fillMaxWidth().padding(top = 8.dp, bottom = 14.dp), verticalAlignment = Alignment.CenterVertically) {
                        RoundButton(Icons.ChevronLeft, c.surface, c.text, 44.dp) { thread = null }
                        Column(Modifier.weight(1f).padding(horizontal = 14.dp)) {
                            T(name, Nexi.type.title, maxLines = 1)
                            if (name != first.address) T(first.address, Nexi.type.label, c.textDim)
                        }
                        RoundButton(Icons.Phone, c.surface, c.accent, 44.dp) { dial(first.address) }
                    }
                    LazyColumn(Modifier.weight(1f), reverseLayout = true, verticalArrangement = Arrangement.spacedBy(12.dp)) {
                        items(selected, key = { it.id }) { m ->
                            Column(Modifier.fillMaxWidth(), horizontalAlignment = if (m.sent) Alignment.End else Alignment.Start) {
                                T(m.body, Nexi.type.body, if (m.sent) c.onAccent else c.text,
                                    Modifier.widthIn(max = 290.dp).clip(Squircle(22.dp)).background(if (m.sent) c.accent else c.surface).padding(15.dp))
                                T(stamp(m.date), Nexi.type.caption, c.textDim, Modifier.padding(4.dp))
                            }
                        }
                    }
                    var reply by rememberSaveable(thread) { mutableStateOf("") }
                    Row(Modifier.padding(top = 12.dp), Arrangement.spacedBy(10.dp), Alignment.CenterVertically) {
                        Field(reply, { reply = it }, "Text message", modifier = Modifier.weight(1f))
                        RoundButton(Icons.Send, c.accent, c.onAccent, 48.dp) {
                            if (reply.isNotBlank()) send(first.address, reply.trim()) { reply = "" }
                        }
                    }
                }
            }
        }
    }
}

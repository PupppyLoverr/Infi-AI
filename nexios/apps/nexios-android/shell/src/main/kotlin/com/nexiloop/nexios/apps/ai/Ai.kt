package com.nexiloop.nexios.apps.ai

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.NexiApp
import com.nexiloop.nexios.ui.Prefs
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import java.security.KeyStore
import java.util.concurrent.Executors
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

enum class AiProvider(val label: String, val url: String, val model: String) {
    Anthropic("Anthropic", "https://api.anthropic.com/v1", "claude-sonnet-4-5"),
    OpenAI("OpenAI", "https://api.openai.com/v1", "gpt-4o-mini"),
    OpenRouter("OpenRouter", "https://openrouter.ai/api/v1", "openai/gpt-4o-mini"),
    Custom("Custom", "", ""),
}

class AiMessage(val user: Boolean, text: String) {
    var text by mutableStateOf(text)
}

class AiChat(val id: Long, title: String) {
    var title by mutableStateOf(title)
    val messages = mutableStateListOf<AiMessage>()
    /** Screen or shared text the conversation is about; sent with the system prompt, not shown as a bubble. */
    var context by mutableStateOf("")
    var contextTitle by mutableStateOf("")
}

/**
 * Nexi AI talks to the model provider the owner chose, with their own key. The key is encrypted
 * with a hardware-backed key that never leaves the Android keystore.
 */
object Ai {
    private val ctx: Context get() = NexiApp.instance
    private val io = Executors.newCachedThreadPool()
    private val disk = Executors.newSingleThreadExecutor()
    private val main = Handler(Looper.getMainLooper())
    private val file get() = File(ctx.filesDir, "ai-chats.json")

    val chats = mutableStateListOf<AiChat>()
    var busy by mutableStateOf(false); private set
    private var loaded = false
    @Volatile private var call: HttpURLConnection? = null
    @Volatile private var cancelled = false

    // ---- Settings ---------------------------------------------------------------------------

    val provider get() = AiProvider.entries[Prefs.int("ai_provider", 0).coerceIn(0, AiProvider.entries.lastIndex)]
    val model get() = Prefs.string("ai_model_${provider.name}", provider.model)
    val baseUrl get() = if (provider == AiProvider.Custom) Prefs.string("ai_url", "") else provider.url
    /** The user's master switch. Off removes Nexi AI from the launcher, search, controls and the text menu. */
    val on get() = Prefs.bool("ai_on", true)

    fun enable(ctx: android.content.Context, on: Boolean) {
        Prefs.set("ai_on", on)
        if (!on) stop()
        sync(ctx)
    }

    /** Android can lose the component state across a restart, so this also runs at startup. */
    fun sync(ctx: android.content.Context) {
        ctx.packageManager.setComponentEnabledSetting(
            android.content.ComponentName(ctx, AiActivity::class.java),
            if (on) android.content.pm.PackageManager.COMPONENT_ENABLED_STATE_DEFAULT else android.content.pm.PackageManager.COMPONENT_ENABLED_STATE_DISABLED,
            android.content.pm.PackageManager.DONT_KILL_APP,
        )
    }

    val ready get() = Prefs.string("ai_key_${provider.name}", "").isNotEmpty() && baseUrl.isNotBlank() && model.isNotBlank()

    fun setProvider(p: AiProvider) = Prefs.set("ai_provider", p.ordinal)
    fun setModel(m: String) = Prefs.set("ai_model_${provider.name}", m.trim())
    fun setUrl(u: String) = Prefs.set("ai_url", u.trim().trimEnd('/'))
    fun setKey(k: String) = Prefs.set("ai_key_${provider.name}", if (k.isBlank()) "" else seal(k.trim()))
    /** The stored (encrypted) key, so a key that fails its check can be rolled back. */
    fun sealedKey() = Prefs.string("ai_key_${provider.name}", "")
    fun restoreKey(sealed: String) = Prefs.set("ai_key_${provider.name}", sealed)
    fun hasKey(p: AiProvider = provider) = Prefs.string("ai_key_${p.name}", "").isNotEmpty()
    private fun key() = open(Prefs.string("ai_key_${provider.name}", ""))

    private fun secret(): SecretKey {
        val ks = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        (ks.getKey("nexi_ai", null) as? SecretKey)?.let { return it }
        return KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore").run {
            init(
                KeyGenParameterSpec.Builder("nexi_ai", KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                    .setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build(),
            )
            generateKey()
        }
    }

    internal fun seal(plain: String): String {
        val c = Cipher.getInstance("AES/GCM/NoPadding").apply { init(Cipher.ENCRYPT_MODE, secret()) }
        return Base64.encodeToString(c.iv + c.doFinal(plain.toByteArray()), Base64.NO_WRAP)
    }

    internal fun open(sealed: String): String = try {
        val raw = Base64.decode(sealed, Base64.NO_WRAP)
        val c = Cipher.getInstance("AES/GCM/NoPadding").apply { init(Cipher.DECRYPT_MODE, secret(), GCMParameterSpec(128, raw, 0, 12)) }
        String(c.doFinal(raw, 12, raw.size - 12))
    } catch (e: Exception) { "" }

    // ---- Conversations ----------------------------------------------------------------------

    fun load() {
        if (loaded) return
        loaded = true
        runCatching {
            val a = JSONArray(file.readText())
            for (i in 0 until a.length()) {
                val o = a.getJSONObject(i)
                val chat = AiChat(o.getLong("id"), o.optString("title"))
                chat.context = o.optString("context"); chat.contextTitle = o.optString("contextTitle")
                val m = o.getJSONArray("messages")
                for (j in 0 until m.length()) m.getJSONObject(j).let { chat.messages += AiMessage(it.getBoolean("user"), it.getString("text")) }
                chats += chat
            }
        }
    }

    fun save() {
        val a = JSONArray()
        chats.filter { it.messages.isNotEmpty() }.take(60).forEach { c ->
            val m = JSONArray()
            c.messages.forEach { m.put(JSONObject().put("user", it.user).put("text", it.text)) }
            a.put(JSONObject().put("id", c.id).put("title", c.title).put("context", c.context).put("contextTitle", c.contextTitle).put("messages", m))
        }
        val text = a.toString()
        disk.execute { File(ctx.filesDir, "ai-chats.json.tmp").apply { writeText(text) }.renameTo(file) }
    }

    fun newChat(context: String = "", contextTitle: String = ""): AiChat {
        val c = AiChat(System.currentTimeMillis(), "New chat")
        c.context = context.take(12000); c.contextTitle = contextTitle
        chats.add(0, c)
        return c
    }

    fun delete(c: AiChat) { chats.remove(c); save() }

    // ---- Talking to the model ---------------------------------------------------------------

    private fun system(chat: AiChat): String {
        val base = "You are Nexi AI, the assistant built into NexiOS on the user's phone. Be direct and brief; use plain text without Markdown tables."
        return if (chat.context.isBlank()) base
        else "$base\n\nThe user is asking about this content${if (chat.contextTitle.isNotBlank()) " (${chat.contextTitle})" else ""}:\n\"\"\"\n${chat.context}\n\"\"\""
    }

    fun send(chat: AiChat, text: String) {
        if (busy || text.isBlank()) return
        chat.messages += AiMessage(true, text.trim())
        if (chat.title == "New chat") chat.title = text.trim().lineSequence().first().take(48)
        val reply = AiMessage(false, "")
        val history = chat.messages.toList()
        chat.messages += reply
        busy = true
        cancelled = false
        val sys = system(chat)
        io.execute {
            val error = try {
                stream(sys, history) { piece -> main.post { reply.text += piece } }
                null
            } catch (e: Exception) {
                if (cancelled) null else (e.message ?: e.javaClass.simpleName)
            }
            main.post {
                if (error != null) reply.text = (reply.text + "\n\n").trimStart() + "Couldn't finish: $error"
                else if (reply.text.isBlank()) reply.text = if (cancelled) "Stopped." else "The model returned an empty reply."
                busy = false
                save()
            }
        }
    }

    fun stop() { cancelled = true; io.execute { runCatching { call?.disconnect() } } }

    /** One short request to prove the address, key and model work. Calls back on the main thread with null on success. */
    fun test(done: (String?) -> Unit) {
        io.execute {
            val err = try {
                val sb = StringBuilder()
                stream("Reply with the single word OK.", listOf(AiMessage(true, "Say OK")), 16) { sb.append(it) }
                if (sb.isBlank()) "The model returned nothing" else null
            } catch (e: Exception) { e.message ?: e.javaClass.simpleName }
            main.post { done(err) }
        }
    }

    private fun stream(system: String, history: List<AiMessage>, maxTokens: Int = 2048, onPiece: (String) -> Unit) {
        check(on) { "Nexi AI is turned off" }
        val anthropic = provider == AiProvider.Anthropic
        val msgs = JSONArray()
        if (!anthropic) msgs.put(JSONObject().put("role", "system").put("content", system))
        history.takeLast(24).forEach { msgs.put(JSONObject().put("role", if (it.user) "user" else "assistant").put("content", it.text)) }
        val body = JSONObject().put("model", model).put("stream", true).put("max_tokens", maxTokens).put("messages", msgs)
        if (anthropic) body.put("system", system)
        val url = URL(baseUrl.trimEnd('/') + if (anthropic) "/messages" else "/chat/completions")
        if (url.protocol != "https" && url.host !in setOf("localhost", "127.0.0.1", "10.0.2.2")) error("The address must start with https://")
        val http = (url.openConnection() as HttpURLConnection).apply {
            requestMethod = "POST"; doOutput = true; connectTimeout = 15000; readTimeout = 60000
            setRequestProperty("Content-Type", "application/json")
            setRequestProperty("Accept", "text/event-stream")
            if (anthropic) { setRequestProperty("x-api-key", key()); setRequestProperty("anthropic-version", "2023-06-01") }
            else setRequestProperty("Authorization", "Bearer ${key()}")
        }
        call = http
        try {
            http.outputStream.use { it.write(body.toString().toByteArray()) }
            val code = http.responseCode
            if (code !in 200..299) {
                val raw = http.errorStream?.bufferedReader()?.use { it.readText() }.orEmpty()
                val msg = runCatching { JSONObject(raw).let { o -> o.optJSONObject("error")?.optString("message") ?: o.optString("error") } }.getOrNull()
                error(
                    when (code) {
                        401, 403 -> "The provider rejected the key"
                        404 -> "Model or address not found"
                        429 -> "Rate limit or credit reached"
                        else -> "Error $code"
                    } + if (!msg.isNullOrBlank()) " (${msg.take(160)})" else "",
                )
            }
            http.inputStream.bufferedReader().useLines { lines ->
                for (line in lines) {
                    if (cancelled) break
                    if (!line.startsWith("data:")) continue
                    val data = line.substring(5).trim()
                    if (data == "[DONE]") break
                    val o = runCatching { JSONObject(data) }.getOrNull() ?: continue
                    val piece = if (anthropic) {
                        if (o.optString("type") == "error") error(o.optJSONObject("error")?.optString("message") ?: "Provider error")
                        o.optJSONObject("delta")?.takeIf { o.optString("type") == "content_block_delta" }?.optString("text").orEmpty()
                    } else {
                        o.optJSONObject("error")?.let { error(it.optString("message", "Provider error")) }
                        o.optJSONArray("choices")?.optJSONObject(0)?.optJSONObject("delta")?.let { d -> if (d.isNull("content")) "" else d.optString("content") }.orEmpty()
                    }
                    if (piece.isNotEmpty()) onPiece(piece)
                }
            }
        } finally {
            call = null
            http.disconnect()
        }
    }
}

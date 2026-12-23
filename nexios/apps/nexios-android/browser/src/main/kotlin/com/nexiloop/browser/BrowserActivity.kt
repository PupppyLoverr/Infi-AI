package com.nexiloop.browser

import android.app.Activity
import android.app.AlertDialog
import android.app.DownloadManager
import android.content.Intent
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.net.Uri
import android.os.Bundle
import android.os.Environment
import android.text.InputType
import android.text.TextUtils
import android.view.Gravity
import android.view.View
import android.view.ViewGroup.LayoutParams.*
import android.view.WindowInsets
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.webkit.*
import android.widget.*
import android.window.OnBackInvokedDispatcher
import org.json.JSONArray

/** The WebView and its storage live in an ordinary app, never in the privileged shell. */
class BrowserActivity : Activity() {
    private val tabs = mutableListOf<WebView>()
    private var current: WebView? = null
    private val store by lazy { getSharedPreferences("library", MODE_PRIVATE) }
    private val dark get() = resources.configuration.isNightModeActive
    private val surface get() = if (dark) 0xff212128.toInt() else -1
    private val ink get() = if (dark) -1 else 0xff16181c.toInt()
    private val bg get() = if (dark) 0xff0c0c10.toInt() else 0xfff3f4f8.toInt()
    private val blue = 0xff2676fa.toInt()
    private lateinit var body: FrameLayout
    private lateinit var address: EditText
    private lateinit var title: TextView
    private lateinit var star: ImageView
    private lateinit var forward: View
    private lateinit var progress: ProgressBar
    private lateinit var tabCount: TextView
    private fun dp(n: Int) = (n * resources.displayMetrics.density).toInt()
    private fun card(radius: Int) = GradientDrawable().apply { cornerRadius = dp(radius).toFloat(); setColor(surface) }
    private fun row() = LinearLayout(this).apply { gravity = Gravity.CENTER_VERTICAL }
    private fun label(text: String, size: Int, click: (() -> Unit)? = null) = TextView(this).apply {
        this.text = text
        textSize = size.toFloat()
        setTextColor(ink)
        typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
        gravity = Gravity.CENTER
        if (click != null) setOnClickListener { click() }
    }
    private fun icon(res: Int, name: String, click: () -> Unit) = ImageView(this).apply {
        setImageResource(res)
        setColorFilter(ink)
        scaleType = ImageView.ScaleType.CENTER
        contentDescription = name
        setOnClickListener { click() }
    }
    private fun tool(res: Int, name: String, click: () -> Unit) = label(name, 11, click).apply {
        val image = getDrawable(res)!!.mutate().apply { setTint(ink); setBounds(0, 0, dp(22), dp(22)) }
        setCompoundDrawables(null, image, null, null)
        compoundDrawablePadding = dp(3)
        setPadding(0, dp(9), 0, dp(7))
        maxLines = 1
    }
    private fun LinearLayout.part(child: View, height: Int) = addView(child, LinearLayout.LayoutParams(0, dp(height), 1f))

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        val root = row().apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(bg)
            setOnApplyWindowInsetsListener { v, i ->
                val pad = i.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.ime() or WindowInsets.Type.displayCutout())
                v.setPadding(pad.left, pad.top, pad.right, pad.bottom)
                i
            }
        }
        title = label("Browser", 34).apply {
            gravity = Gravity.START
            letterSpacing = -.04f
            setPadding(dp(22), dp(54), 0, dp(14))
        }
        root.addView(title, MATCH_PARENT, WRAP_CONTENT)
        val search = row().apply { background = card(28) }
        search.addView(icon(R.drawable.ic_search, "Search") { address.requestFocus(); getSystemService(InputMethodManager::class.java).showSoftInput(address, 0) }, dp(46), dp(48))
        address = EditText(this).apply {
            background = null
            hint = "Search or enter address"
            setTextColor(ink)
            setHintTextColor(0xff898d96.toInt())
            textSize = 16f
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
            imeOptions = EditorInfo.IME_ACTION_GO
            setSingleLine()
            setSelectAllOnFocus(true)
            setOnEditorActionListener { _, _, _ -> open(text.toString()); true }
        }
        search.part(address, 50)
        star = icon(R.drawable.ic_star, "Favourite") {
            val url = current?.url
            if (url == null) library("Favourites") else {
                val fav = read("Favourites").toMutableList()
                if (!fav.remove(url)) fav.add(0, url)
                save("Favourites", fav)
                update()
            }
        }
        search.addView(star, dp(50), dp(50))
        root.addView(search, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { setMargins(dp(14), dp(6), dp(14), dp(6)) })
        progress = ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal)
        root.addView(progress, MATCH_PARENT, dp(3))
        body = FrameLayout(this)
        root.addView(body, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f))
        val nav = row().apply { background = card(32); elevation = dp(6).toFloat(); setPadding(dp(8), 0, dp(8), 0) }
        nav.part(tool(R.drawable.ic_back, "Back") { back() }, 60)
        forward = tool(R.drawable.ic_forward, "Forward") { current?.goForward() }
        nav.part(forward, 60)
        nav.part(tool(R.drawable.ic_home, "Home") { show(null) }, 60)
        tabCount = tool(R.drawable.ic_tabs, "Tabs") { chooseTab() }
        nav.part(tabCount, 60)
        nav.part(tool(R.drawable.ic_menu, "Menu") { menu() }, 60)
        val width = minOf(resources.displayMetrics.widthPixels - dp(28), dp(480))
        root.addView(nav, LinearLayout.LayoutParams(width, WRAP_CONTENT).apply { gravity = Gravity.CENTER_HORIZONTAL; setMargins(0, dp(8), 0, dp(8)) })
        setContentView(root)
        onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT) { back() }
        show(null)
        (state?.getString("url") ?: intent.dataString)?.let { open(it) }
    }

    override fun onNewIntent(intent: Intent) { super.onNewIntent(intent); intent.dataString?.let { open(it, true) } }
    override fun onSaveInstanceState(out: Bundle) { out.putString("url", current?.url); super.onSaveInstanceState(out) }
    private fun back() {
        val web = current
        when { web == null -> finish(); web.canGoBack() -> web.goBack(); else -> show(null) }
    }

    private fun read(key: String): List<String> {
        val list = JSONArray(store.getString(key, "[]")!!)
        return List(list.length()) { list.getString(it) }
    }
    private fun save(key: String, values: List<String>) = store.edit().putString(key, JSONArray(values).toString()).apply()
    private fun update() {
        val url = current?.url.orEmpty()
        if (!address.hasFocus()) address.setText(url)
        star.setImageResource(if (url in read("Favourites")) R.drawable.ic_starred else R.drawable.ic_star)
        star.setColorFilter(blue)
        forward.alpha = if (current?.canGoForward() == true) 1f else .35f
        tabCount.text = if (tabs.isEmpty()) "Tabs" else "Tabs ${tabs.size}"
    }
    private fun show(web: WebView?, key: String = "Recent") {
        current?.onPause()
        body.removeAllViews()
        current = web
        title.visibility = if (web == null && resources.configuration.screenHeightDp > 500) View.VISIBLE else View.GONE
        address.clearFocus()
        progress.visibility = View.INVISIBLE
        update()
        if (web == null) library(key) else {
            body.addView(web)
            web.onResume()
            web.requestFocus()
        }
    }

    private fun library(key: String) {
        if (current != null) return show(null, key)
        body.removeAllViews()
        val content = row().apply { orientation = LinearLayout.VERTICAL; setPadding(dp(16), dp(10), dp(16), dp(22)) }
        val links = row()
        for (name in listOf("Recent", "Favourites", "Downloads")) {
            links.part(label(name, 14) {
                if (name == "Downloads") startActivity(Intent(DownloadManager.ACTION_VIEW_DOWNLOADS)) else library(name)
            }.apply { if (key == name) { background = card(22); setTextColor(blue) } }, 44)
        }
        content.addView(links)
        val header = row()
        header.part(label(if (key == "Recent") "Recently visited" else key, 15).apply { gravity = Gravity.CENTER_VERTICAL }, 66)
        if (read(key).isNotEmpty()) header.addView(label("Clear", 14) {
            AlertDialog.Builder(this).setMessage("Clear $key?").setNegativeButton("Cancel", null)
                .setPositiveButton("Clear") { _, _ -> save(key, emptyList()); library(key) }.show()
        }, dp(64), dp(48))
        content.addView(header)
        read(key).forEach { url ->
            content.addView(label("${Uri.parse(url).host}\n$url", 14) { open(url) }.apply {
                gravity = Gravity.CENTER_VERTICAL
                setPadding(dp(18), 0, dp(15), 0)
                maxLines = 2
                ellipsize = TextUtils.TruncateAt.END
                background = card(20)
            }, LinearLayout.LayoutParams(MATCH_PARENT, dp(72)).apply { bottomMargin = dp(6) })
        }
        if (read(key).isEmpty()) content.addView(label(if (key == "Recent") "Pages you visit will appear here" else "Tap the star to save a page", 15)
            .apply { alpha = .6f }, MATCH_PARENT, dp(120))
        body.addView(ScrollView(this).apply { addView(content) })
    }

    private fun open(text: String, new: Boolean = false) {
        val input = text.trim()
        if (input.isBlank()) return
        val url = when {
            input.startsWith("https://", true) -> input
            input.startsWith("http://", true) -> "https://" + input.substring(7)
            android.util.Patterns.WEB_URL.matcher(input).matches() && !input.contains("://") -> "https://$input"
            input.contains("://") -> return
            else -> "https://duckduckgo.com/?q=${Uri.encode(input)}"
        }
        val parsed = Uri.parse(url)
        if (parsed.host.isNullOrBlank() || parsed.userInfo != null) return
        getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(address.windowToken, 0)
        val web = if (new) makeTab() else current ?: makeTab()
        show(web)
        web.loadUrl(url)
    }

    private fun makeTab(): WebView {
        if (tabs.size >= 8) close(tabs.first { it !== current })
        return WebView(this).apply {
            tabs += this
            settings.apply {
                javaScriptEnabled = true
                domStorageEnabled = true
                allowFileAccess = false
                allowContentAccess = false
                mixedContentMode = WebSettings.MIXED_CONTENT_NEVER_ALLOW
                useWideViewPort = true
                builtInZoomControls = true
                displayZoomControls = false
            }
            webViewClient = object : WebViewClient() {
                override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest) = request.url.scheme != "https"
                override fun onPageStarted(view: WebView, url: String, icon: android.graphics.Bitmap?) {
                    if (view == current) update()
                }
                override fun onPageFinished(view: WebView, url: String) {
                    if (url.startsWith("https://")) save("Recent", (listOf(url) + read("Recent")).distinct().take(80))
                    if (view == current) update()
                }
            }
            webChromeClient = object : WebChromeClient() {
                override fun onProgressChanged(view: WebView, value: Int) {
                    if (view == current) this@BrowserActivity.progress.apply {
                        progress = value
                        visibility = if (value == 100) View.INVISIBLE else View.VISIBLE
                    }
                }
            }
            setDownloadListener { url, _, disposition, mime, _ ->
                val uri = Uri.parse(url)
                if (uri.scheme != "https") return@setDownloadListener
                val name = URLUtil.guessFileName(url, disposition, mime).substringAfterLast('/')
                AlertDialog.Builder(this@BrowserActivity).setMessage("Download $name from ${uri.host}?")
                    .setNegativeButton("Cancel", null).setPositiveButton("Download") { _, _ ->
                        val request = DownloadManager.Request(uri)
                            .setNotificationVisibility(DownloadManager.Request.VISIBILITY_VISIBLE_NOTIFY_COMPLETED)
                            .setDestinationInExternalPublicDir(Environment.DIRECTORY_DOWNLOADS, name)
                        runCatching { getSystemService(DownloadManager::class.java).enqueue(request) }
                            .onFailure { Toast.makeText(context, "Could not download file", Toast.LENGTH_SHORT).show() }
                    }.show()
            }
        }
    }

    private fun chooseTab() {
        val list = tabs.toList()
        val names = list.map { it.title ?: it.url.orEmpty() } + "New tab"
        AlertDialog.Builder(this).setTitle("Tabs").setItems(names.toTypedArray()) { _, i -> show(list.getOrNull(i)) }.show()
    }
    private fun menu() {
        val actions = linkedMapOf<String, () -> Unit>("New tab" to { show(null) }, "Favourites" to { library("Favourites") },
            "History" to { library("Recent") })
        current?.let { tab ->
            actions["Reload"] = { tab.reload() }
            actions["Share"] = { startActivity(Intent.createChooser(Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, tab.url), null)) }
            actions["Close tab"] = { close(tab) }
        }
        AlertDialog.Builder(this).setItems(actions.keys.toTypedArray()) { _, i -> actions.values.elementAt(i)() }.show()
    }
    private fun close(web: WebView) {
        tabs.remove(web)
        if (current == web) show(tabs.lastOrNull())
        web.destroy()
    }
    override fun onPause() { current?.onPause(); super.onPause() }
    override fun onResume() { super.onResume(); current?.onResume() }
    override fun onDestroy() {
        body.removeAllViews()
        tabs.forEach { it.destroy() }
        super.onDestroy()
    }
}

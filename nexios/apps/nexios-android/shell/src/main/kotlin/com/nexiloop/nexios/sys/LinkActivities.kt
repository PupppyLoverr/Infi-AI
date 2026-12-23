package com.nexiloop.nexios.sys

import android.app.KeyguardManager
import android.content.Intent
import android.graphics.ImageFormat
import android.graphics.SurfaceTexture
import android.hardware.biometrics.BiometricManager
import android.hardware.biometrics.BiometricPrompt
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.media.ImageReader
import android.net.Uri
import android.os.Bundle
import android.os.CancellationSignal
import android.os.Handler
import android.os.HandlerThread
import android.provider.OpenableColumns
import android.view.Surface
import android.view.TextureView
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.systemBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.graphicsLayer
import com.nexiloop.nexios.ui.pressable
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import com.google.zxing.BinaryBitmap
import com.google.zxing.PlanarYUVLuminanceSource
import com.google.zxing.common.HybridBinarizer
import com.google.zxing.qrcode.QRCodeReader
import com.nexiloop.link.PairingCode
import com.nexiloop.nexios.apps.settings.Field
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.PillButton
import com.nexiloop.nexios.ui.T
import java.io.File
import kotlin.concurrent.thread

/** Shows what a desktop agent is asking for and answers it, behind the screen lock when one is set. */
class LinkApproveActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        val id = intent.getStringExtra("id").orEmpty()
        val a = Link.approval(id) ?: return finish()
        setContent {
            NexiTheme {
                val c = Nexi.colors
                if (Link.approval(id) == null) finish()
                val shown = androidx.compose.runtime.remember { androidx.compose.animation.core.Animatable(0f) }
                androidx.compose.runtime.LaunchedEffect(Unit) { shown.animateTo(1f, androidx.compose.animation.core.spring(0.82f, 320f)) }
                Box(Modifier.fillMaxSize().pressable(scaleTo = 1f) { finish() }.systemBarsPadding().padding(10.dp), contentAlignment = Alignment.BottomCenter) {
                    Column(
                        Modifier.widthIn(max = 460.dp).fillMaxWidth()
                            .graphicsLayer { translationY = (1f - shown.value) * 600f; alpha = shown.value.coerceIn(0f, 1f) }
                            .clip(RoundedCornerShape(36.dp)).background(c.surface)
                            .pressable(scaleTo = 1f) {}
                            .padding(start = 20.dp, end = 20.dp, top = 10.dp, bottom = 20.dp),
                        horizontalAlignment = Alignment.CenterHorizontally,
                    ) {
                        Box(Modifier.size(width = 36.dp, height = 4.dp).clip(CircleShape).background(c.textFaint.copy(alpha = 0.5f)))
                        LinkHero(Modifier.padding(top = 14.dp).fillMaxWidth().height(132.dp), live = true)
                        Row(Modifier.padding(top = 10.dp).clip(CircleShape).background(c.accent.copy(alpha = 0.14f)).padding(horizontal = 12.dp, vertical = 6.dp), verticalAlignment = Alignment.CenterVertically) {
                            Icon(Icons.Sparkle, c.accent, 14.dp)
                            Spacer(Modifier.width(6.dp))
                            T("${a.agent}  ·  ${Link.peerName}", Nexi.type.label, c.accent, maxLines = 1)
                        }
                        T(a.action, Nexi.type.title, c.text, Modifier.padding(top = 14.dp), align = TextAlign.Center)
                        T("Asking before it goes ahead on your computer", Nexi.type.label, c.textDim, Modifier.padding(top = 6.dp), align = TextAlign.Center)
                        if (a.detail.isNotEmpty()) {
                            Row(Modifier.padding(top = 18.dp).fillMaxWidth().clip(RoundedCornerShape(20.dp)).background(c.bg).padding(horizontal = 16.dp, vertical = 14.dp)) {
                                T("$", Nexi.type.body.copy(fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace), c.accent)
                                Spacer(Modifier.width(10.dp))
                                T(a.detail, Nexi.type.body.copy(fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace), c.text, maxLines = 8)
                            }
                        }
                        Row(Modifier.padding(top = 20.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                            PillButton("Deny", c.surfaceHigh, c.text, Modifier.weight(1f)) { Link.answer(id, false); finish() }
                            PillButton("Approve", c.accent, c.onAccent, Modifier.weight(1f)) { approve(id) }
                        }
                        if (secure) Row(Modifier.padding(top = 14.dp), verticalAlignment = Alignment.CenterVertically) {
                            Icon(Icons.Lock, c.textFaint, 13.dp)
                            Spacer(Modifier.width(6.dp))
                            T("Approve asks for your fingerprint or PIN", Nexi.type.caption, c.textFaint)
                        }
                    }
                }
            }
        }
    }

    private val secure get() = getSystemService(KeyguardManager::class.java).isDeviceSecure

    private fun approve(id: String) {
        if (!getSystemService(KeyguardManager::class.java).isDeviceSecure) { Link.answer(id, true); return finish() }
        BiometricPrompt.Builder(this)
            .setTitle("Approve on ${Link.peerName}")
            .setSubtitle(Link.approval(id)?.action.orEmpty())
            .setAllowedAuthenticators(BiometricManager.Authenticators.BIOMETRIC_STRONG or BiometricManager.Authenticators.DEVICE_CREDENTIAL)
            .build()
            .authenticate(CancellationSignal(), mainExecutor, object : BiometricPrompt.AuthenticationCallback() {
                override fun onAuthenticationSucceeded(result: BiometricPrompt.AuthenticationResult) { Link.answer(id, true); finish() }
            })
    }
}

/** Pairs with a computer: scans the code its screen shows, or takes the link typed, pasted or opened from another app. */
class LinkPairActivity : ComponentActivity() {
    private var status by mutableStateOf("")
    private var busy by mutableStateOf(false)
    private var camera: CameraDevice? = null
    private var reader: ImageReader? = null
    private val worker = HandlerThread("nexi-link-scan").apply { start() }
    private val bg by lazy { Handler(worker.looper) }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        intent.data?.let { pair(it.toString()) }
        setContent {
            NexiTheme {
                val c = Nexi.colors
                var typed by androidx.compose.runtime.remember { mutableStateOf("") }
                Column(Modifier.fillMaxSize().background(c.bg).systemBarsPadding().imePadding().padding(horizontal = 24.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                    Row(Modifier.fillMaxWidth().height(60.dp), verticalAlignment = Alignment.CenterVertically) {
                        com.nexiloop.nexios.ui.RoundButton(Icons.Close, c.surface, c.text, 44.dp) { finish() }
                    }
                    T("Pair with your computer", Nexi.type.display, c.text, align = TextAlign.Center)
                    T("Open Nexi Link on Solyra and point the camera at the code on its screen", Nexi.type.body, c.textDim, Modifier.widthIn(max = 320.dp).padding(top = 8.dp, bottom = 24.dp), align = TextAlign.Center)
                    Box(Modifier.widthIn(max = 300.dp).fillMaxWidth().aspectRatio(1f), contentAlignment = Alignment.Center) {
                        Box(Modifier.fillMaxSize().padding(10.dp).clip(RoundedCornerShape(34.dp)).background(c.surface), contentAlignment = Alignment.Center) {
                            if (Privacy.cameraBlocked) T("The camera is switched off in Privacy", Nexi.type.body, c.textDim, Modifier.padding(24.dp), align = TextAlign.Center)
                            else AndroidView({ TextureView(it).apply { surfaceTextureListener = preview } }, Modifier.fillMaxSize())
                        }
                        ScanFrame(Modifier.fillMaxSize(), c.accent)
                    }
                    Spacer(Modifier.height(18.dp))
                    Row(Modifier.clip(CircleShape).background(c.surface).padding(horizontal = 14.dp, vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                        Icon(Icons.Shield, c.good, 14.dp)
                        Spacer(Modifier.width(8.dp))
                        T(if (busy) "Pairing…" else status.ifEmpty { "Encrypted, on your own network only" }, Nexi.type.label, if (status.isNotEmpty() && !busy) c.danger else c.textDim)
                    }
                    Spacer(Modifier.weight(1f))
                    T("Or paste the link shown under the code", Nexi.type.label, c.textDim, Modifier.padding(bottom = 8.dp))
                    Row(Modifier.widthIn(max = 520.dp).padding(bottom = 20.dp), verticalAlignment = Alignment.CenterVertically) {
                        Field(typed, { typed = it }, "nexilink://…", modifier = Modifier.weight(1f))
                        Spacer(Modifier.width(10.dp))
                        PillButton("Pair", c.accent, c.onAccent) { pair(typed.trim()) }
                    }
                }
            }
        }
    }

    override fun onNewIntent(intent: Intent) { super.onNewIntent(intent); intent.data?.let { pair(it.toString()) } }

    private fun pair(link: String) {
        if (busy) return
        val code = PairingCode.parse(link) ?: run { status = "That isn't a Nexi Link code"; return }
        busy = true
        thread {
            val error = Link.pair(code)
            runOnUiThread { busy = false; if (error == null) finish() else status = error }
        }
    }

    private val preview = object : TextureView.SurfaceTextureListener {
        override fun onSurfaceTextureAvailable(st: SurfaceTexture, w: Int, h: Int) = open(st)
        override fun onSurfaceTextureSizeChanged(st: SurfaceTexture, w: Int, h: Int) {}
        override fun onSurfaceTextureDestroyed(st: SurfaceTexture): Boolean { close(); return true }
        override fun onSurfaceTextureUpdated(st: SurfaceTexture) {}
    }

    @android.annotation.SuppressLint("MissingPermission")
    private fun open(st: SurfaceTexture) {
        val cm = getSystemService(CameraManager::class.java)
        val id = Hidden.tryOr(null) {
            cm.cameraIdList.firstOrNull { cm.getCameraCharacteristics(it).get(CameraCharacteristics.LENS_FACING) == CameraCharacteristics.LENS_FACING_BACK } ?: cm.cameraIdList.firstOrNull()
        } ?: run { status = "No camera on this device"; return }
        st.setDefaultBufferSize(640, 480)
        val qr = QRCodeReader()
        val frames = ImageReader.newInstance(640, 480, ImageFormat.YUV_420_888, 2).also { reader = it }
        frames.setOnImageAvailableListener({ r ->
            val img = r.acquireLatestImage() ?: return@setOnImageAvailableListener
            try {
                val p = img.planes[0]
                val row = p.rowStride
                val luma = ByteArray(p.buffer.remaining()).also { p.buffer.get(it) }
                val src = PlanarYUVLuminanceSource(luma, row, luma.size / row, 0, 0, img.width, minOf(img.height, luma.size / row), false)
                val text = qr.decode(BinaryBitmap(HybridBinarizer(src))).text
                if (text.startsWith("nexilink://")) runOnUiThread { pair(text) }
            } catch (e: Exception) {
            } finally { img.close() }
        }, bg)
        try {
            cm.openCamera(id, object : CameraDevice.StateCallback() {
                override fun onOpened(d: CameraDevice) {
                    camera = d
                    val screen = Surface(st)
                    val targets = listOf(screen, frames.surface)
                    @Suppress("DEPRECATION")
                    d.createCaptureSession(targets, object : CameraCaptureSession.StateCallback() {
                        override fun onConfigured(s: CameraCaptureSession) {
                            val req = d.createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW).apply { targets.forEach(::addTarget) }.build()
                            Hidden.tryOr(Unit) { s.setRepeatingRequest(req, null, bg) }
                        }
                        override fun onConfigureFailed(s: CameraCaptureSession) { status = "Couldn't start the camera" }
                    }, bg)
                }
                override fun onDisconnected(d: CameraDevice) = d.close()
                override fun onError(d: CameraDevice, e: Int) { d.close(); status = "Couldn't start the camera" }
            }, bg)
        } catch (e: Exception) { status = "Couldn't start the camera" }
    }

    private fun close() { camera?.close(); camera = null; reader?.close(); reader = null }

    override fun onDestroy() { super.onDestroy(); close(); worker.quitSafely() }
}

/** "Send to computer" in every app's share sheet. */
class LinkSendActivity : android.app.Activity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val uris = when (intent.action) {
            Intent.ACTION_SEND_MULTIPLE -> intent.getParcelableArrayListExtra(Intent.EXTRA_STREAM, Uri::class.java).orEmpty()
            else -> listOfNotNull(intent.getParcelableExtra(Intent.EXTRA_STREAM, Uri::class.java))
        }
        val text = intent.getCharSequenceExtra(Intent.EXTRA_TEXT)?.toString()
        if (!Link.connected) {
            Island.flash(IslandItem("link-off", IslandKind.Event, Icons.Laptop, "Computer not connected", "Open Settings, Nexi Link"), 2600)
        } else if (uris.isEmpty() && text != null) {
            Link.send(org.json.JSONObject().put("t", "clip").put("text", text))
            Island.flash(IslandItem("link-clip", IslandKind.Event, Icons.Copy, "Sent to ${Link.peerName}", "On its clipboard"), 2200)
        } else thread {
            val out = File(cacheDir, "link-out").apply { deleteRecursively(); mkdirs() }
            uris.forEach { u ->
                val name = Hidden.tryOr(null) {
                    contentResolver.query(u, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { if (it.moveToFirst()) it.getString(0) else null }
                } ?: u.lastPathSegment?.substringAfterLast('/') ?: "file"
                val f = File(out, File(name).name)
                Hidden.tryOr(null) { contentResolver.openInputStream(u)?.use { i -> f.outputStream().use { i.copyTo(it) } } } ?: return@forEach
                Link.sendFile(f)
            }
        }
        finish()
    }
}

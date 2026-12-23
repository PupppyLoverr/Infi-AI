package com.nexiloop.nexios.apps.camera

import android.Manifest
import android.content.ContentValues
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Bundle
import android.provider.MediaStore
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.camera.core.*
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.camera.video.*
import androidx.camera.view.PreviewView
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import com.nexiloop.nexios.apps.gallery.GalleryActivity
import com.nexiloop.nexios.sys.Privacy
import com.nexiloop.nexios.ui.*
import kotlinx.coroutines.delay
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter

class CameraActivity : ComponentActivity() {
    private var recording by mutableStateOf<Recording?>(null)
    private var status by mutableStateOf("")
    private var busy by mutableStateOf(false)
    private var duration by mutableLongStateOf(0L)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { NexiTheme(dark = true) { CameraScreen() } }
    }

    override fun onStop() {
        recording?.stop()
        super.onStop()
    }

    private fun metadata(video: Boolean) = ContentValues().apply {
        val name = LocalDateTime.now().format(DateTimeFormatter.ofPattern("yyyyMMdd_HHmmss_SSS"))
        put(MediaStore.MediaColumns.DISPLAY_NAME, if (video) "VID_$name.mp4" else "IMG_$name.jpg")
        put(MediaStore.MediaColumns.MIME_TYPE, if (video) "video/mp4" else "image/jpeg")
        put(MediaStore.MediaColumns.RELATIVE_PATH, "DCIM/Camera")
    }

    private fun capture(photo: ImageCapture) {
        val output = ImageCapture.OutputFileOptions.Builder(contentResolver, MediaStore.Images.Media.EXTERNAL_CONTENT_URI, metadata(false)).build()
        busy = true
        photo.takePicture(output, mainExecutor, object : ImageCapture.OnImageSavedCallback {
            override fun onImageSaved(result: ImageCapture.OutputFileResults) { busy = false; status = "Photo saved" }
            override fun onError(exception: ImageCaptureException) { busy = false; status = "Couldn’t save photo" }
        })
    }

    private fun film(video: VideoCapture<Recorder>, sound: Boolean) {
        val output = MediaStoreOutputOptions.Builder(contentResolver, MediaStore.Video.Media.EXTERNAL_CONTENT_URI)
            .setContentValues(metadata(true)).build()
        duration = 0
        busy = true
        try {
            val request = video.output.prepareRecording(this, output)
            if (sound && !Privacy.micBlocked && checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) {
                request.withAudioEnabled()
            }
            recording = request.start(mainExecutor) { event ->
                duration = event.recordingStats.recordedDurationNanos / 1000000000
                if (event is VideoRecordEvent.Finalize) {
                    recording = null
                    busy = false
                    status = if (event.hasError()) "Couldn’t save video" else "Video saved"
                }
            }
        } catch (_: Exception) { busy = false; status = "Couldn’t start video" }
    }

    @Composable
    private fun CameraScreen() {
        var granted by remember { mutableStateOf(checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) }
        val grant = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted = it }
        val preview = remember { PreviewView(this).apply { implementationMode = PreviewView.ImplementationMode.COMPATIBLE } }
        var front by remember { mutableStateOf(false) }
        var movie by remember { mutableStateOf(false) }
        var sound by remember { mutableStateOf(false) }
        val audio = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { sound = it }
        var flash by remember { mutableStateOf(false) }
        var timer by remember { mutableIntStateOf(0) }
        var countdown by remember { mutableIntStateOf(0) }
        var camera by remember { mutableStateOf<Camera?>(null) }
        var photo by remember { mutableStateOf<ImageCapture?>(null) }
        var video by remember { mutableStateOf<VideoCapture<Recorder>?>(null) }
        var zoom by remember { mutableFloatStateOf(1f) }
        val blocked = Privacy.cameraBlocked
        val locked = busy || countdown > 0
        DisposableEffect(granted, blocked, front, movie) {
            var disposed = false
            var provider: ProcessCameraProvider? = null
            var own = emptyList<UseCase>()
            if (granted && !blocked) {
                val future = ProcessCameraProvider.getInstance(this@CameraActivity)
                future.addListener({
                    if (!disposed) try {
                        val p = future.get()
                        provider = p
                        val finder = Preview.Builder().build().also { it.surfaceProvider = preview.surfaceProvider }
                        val selector = if (front) CameraSelector.DEFAULT_FRONT_CAMERA else CameraSelector.DEFAULT_BACK_CAMERA
                        val capture = if (movie) {
                            VideoCapture.withOutput(Recorder.Builder().build()).also { video = it }
                        } else ImageCapture.Builder().setCaptureMode(ImageCapture.CAPTURE_MODE_MINIMIZE_LATENCY).build().also { photo = it }
                        own = listOf(finder, capture)
                        camera = p.bindToLifecycle(this@CameraActivity, selector, finder, capture)
                        zoom = 1f
                        flash = false
                        status = ""
                    } catch (_: Exception) { status = "Camera unavailable. Try switching lenses." }
                }, mainExecutor)
            }
            onDispose {
                disposed = true
                if (own.isNotEmpty()) provider?.unbind(*own.toTypedArray())
                camera = null
                photo = null
                video = null
                countdown = 0
            }
        }
        LaunchedEffect(status) { if (camera != null) { delay(2000); status = "" } }
        LaunchedEffect(countdown) {
            if (countdown > 0) {
                delay(1000)
                countdown--
                if (countdown == 0) photo?.let(::capture)
            }
        }
        val white = Color.White
        val yellow = Color(0xFFFFD448)
        val grey = Color(0xFF222326)
        BoxWithConstraints(Modifier.fillMaxSize().background(Color.Black).systemBarsPadding()) {
            val short = maxHeight < 510.dp
            Column(Modifier.fillMaxSize(), horizontalAlignment = Alignment.CenterHorizontally) {
                Row(Modifier.fillMaxWidth().padding(horizontal = 16.dp).height(48.dp), Arrangement.SpaceBetween, Alignment.CenterVertically) {
                    if (movie) RoundButton(if (sound && !Privacy.micBlocked) Icons.Mic else Icons.Mute, grey, white, 42.dp) {
                        if (!locked && !Privacy.micBlocked) {
                            if (sound) sound = false else audio.launch(Manifest.permission.RECORD_AUDIO)
                        }
                    } else RoundButton(Icons.Bolt, grey, if (flash) yellow else white, 42.dp) {
                        if (camera?.cameraInfo?.hasFlashUnit() == true) {
                            flash = !flash
                            photo?.flashMode = if (flash) ImageCapture.FLASH_MODE_ON else ImageCapture.FLASH_MODE_OFF
                        } else status = "Flash unavailable"
                    }
                    T(if (recording != null) "%02d:%02d".format(duration / 60, duration % 60) else if (front) "Front" else "Rear",
                        Nexi.type.label, if (recording != null) Color.Red else white)
                    if (!movie) T(if (timer == 0) "Timer off" else "$timer s", Nexi.type.label, white,
                        Modifier.pressable { timer = when (timer) { 0 -> 3; 3 -> 10; else -> 0 } }.padding(12.dp))
                    else T(if (sound && !Privacy.micBlocked) "Mic on" else "Mic off", Nexi.type.label)
                }
                Box(Modifier.fillMaxWidth().weight(1f), Alignment.Center) {
                    if (!granted || blocked) {
                        if (blocked) T("Camera is off in Privacy")
                        else PillButton("Allow camera", white, Color.Black) { grant.launch(Manifest.permission.CAMERA) }
                    } else {
                        AndroidView({ preview }, Modifier.fillMaxSize().pointerInput(camera) {
                            detectTapGestures { p ->
                                val point = preview.meteringPointFactory.createPoint(p.x, p.y)
                                camera?.cameraControl?.startFocusAndMetering(FocusMeteringAction.Builder(point).build())
                            }
                        })
                        if (countdown > 0) T(countdown.toString(), Nexi.type.display)
                        if (status.isNotEmpty()) T(status, Nexi.type.label, white, Modifier.align(Alignment.TopCenter)
                            .padding(top = 10.dp).clip(CircleShape).background(Color.Black.copy(.6f)).padding(12.dp))
                        val limits = camera?.cameraInfo?.zoomState?.value
                        Row(Modifier.align(Alignment.BottomCenter).padding(bottom = 12.dp).clip(CircleShape)
                            .background(Color.Black.copy(.5f)), Arrangement.spacedBy(4.dp)) {
                            listOf(.6f, 1f, 2f, 3f).filter { limits != null && it in limits.minZoomRatio..limits.maxZoomRatio }.forEach { ratio ->
                                T("${ratio.toString().removeSuffix(".0")}×", Nexi.type.label, if (zoom == ratio) yellow else white,
                                    Modifier.pressable { camera?.cameraControl?.setZoomRatio(ratio); zoom = ratio }.padding(14.dp))
                            }
                        }
                    }
                }
                Row(Modifier.height(if (short) 38.dp else 58.dp), Arrangement.spacedBy(24.dp), Alignment.CenterVertically) {
                    listOf("Video", "Photo").forEach { name ->
                        T(name, Nexi.type.label, if (movie == (name == "Video")) yellow else white, Modifier.pressable {
                            if (!locked) movie = name == "Video"
                        }.padding(8.dp))
                    }
                }
                Row(Modifier.widthIn(max = 360.dp).fillMaxWidth().padding(horizontal = 24.dp, vertical = if (short) 2.dp else 16.dp),
                    Arrangement.SpaceBetween, Alignment.CenterVertically) {
                    RoundButton(Icons.Image, grey, white, 48.dp) {
                        if (!locked) startActivity(Intent(this@CameraActivity, GalleryActivity::class.java))
                    }
                    Box(Modifier.size(if (short) 58.dp else 82.dp).border(3.dp, white, CircleShape).padding(7.dp)
                        .clip(if (recording != null) Squircle(14.dp) else CircleShape).background(if (movie) Color.Red else white)
                        .pressable(haptic = true) {
                            when {
                                recording != null -> recording?.stop()
                                locked || camera == null -> Unit
                                movie -> video?.let { film(it, sound) }
                                timer > 0 -> countdown = timer
                                else -> photo?.let(::capture)
                            }
                        })
                    RoundButton(Icons.Refresh, grey, white, 48.dp) { if (!locked) front = !front }
                }
            }
        }
    }
}

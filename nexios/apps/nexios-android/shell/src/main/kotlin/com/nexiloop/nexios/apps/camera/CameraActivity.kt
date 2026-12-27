package com.nexiloop.nexios.apps.camera

import android.Manifest
import android.content.ContentUris
import android.content.ContentValues
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Bundle
import android.provider.MediaStore
import android.util.Size
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.camera.core.*
import androidx.camera.core.resolutionselector.AspectRatioStrategy
import androidx.camera.core.resolutionselector.ResolutionSelector
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.camera.video.*
import androidx.camera.view.PreviewView
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.detectTransformGestures
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import com.nexiloop.nexios.apps.gallery.GalleryActivity
import com.nexiloop.nexios.sys.Privacy
import com.nexiloop.nexios.ui.*
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import kotlin.math.roundToInt
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter

class CameraActivity : ComponentActivity() {
    private var recording by mutableStateOf<Recording?>(null)
    private var status by mutableStateOf("")
    private var busy by mutableStateOf(false)
    private var duration by mutableLongStateOf(0L)
    /** Changes when a photo or video is saved, so the corner preview reloads. */
    private var saved by mutableIntStateOf(0)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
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
            override fun onImageSaved(result: ImageCapture.OutputFileResults) { busy = false; saved++ }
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
                    if (event.hasError()) status = "Couldn’t save video" else saved++
                }
            }
        } catch (_: Exception) { busy = false; status = "Couldn’t start video" }
    }

    override fun onStart() { super.onStart(); saved++ }

    private fun latest(): ImageBitmap? = runCatching {
        val files = MediaStore.Files.getContentUri("external")
        val kind = MediaStore.Files.FileColumns.MEDIA_TYPE
        contentResolver.query(files, arrayOf(MediaStore.MediaColumns._ID),
            "$kind IN (${MediaStore.Files.FileColumns.MEDIA_TYPE_IMAGE}, ${MediaStore.Files.FileColumns.MEDIA_TYPE_VIDEO}) AND ${MediaStore.MediaColumns.RELATIVE_PATH} LIKE 'DCIM/Camera%'",
            null, "${MediaStore.MediaColumns.DATE_ADDED} DESC, ${MediaStore.MediaColumns._ID} DESC")?.use {
            if (it.moveToFirst()) contentResolver.loadThumbnail(ContentUris.withAppendedId(files, it.getLong(0)), Size(160, 160), null).asImageBitmap() else null
        }
    }.getOrNull()

    /** Glass over a live picture: a light film and a bright rim. Blurring every camera frame would cost battery. */
    private fun Modifier.film(corner: Dp): Modifier {
        val shape = RoundedCornerShape(corner)
        return if (!GlassStyle.on) clip(shape).background(GlassStyle.Solid)
        else clip(shape).background(Brush.verticalGradient(listOf(Color(0x8F3A414D), Color(0x99262B34))))
            .border(.8.dp, Brush.linearGradient(listOf(Color.White.copy(.5f), Color.White.copy(.1f), Color.White.copy(.28f))), shape)
    }

    @Composable
    private fun CameraScreen() {
        var granted by remember { mutableStateOf(checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) }
        val grant = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted = it }
        val preview = remember { PreviewView(this).apply { implementationMode = PreviewView.ImplementationMode.COMPATIBLE } }
        var front by rememberSaveable { mutableStateOf(false) }
        var movie by rememberSaveable { mutableStateOf(false) }
        var sound by rememberSaveable { mutableStateOf(checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) }
        val audio = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { sound = it }
        var flash by rememberSaveable { mutableIntStateOf(ImageCapture.FLASH_MODE_OFF) }
        var timer by rememberSaveable { mutableIntStateOf(0) }
        var tall by rememberSaveable { mutableStateOf(false) }
        var grid by rememberSaveable { mutableStateOf(false) }
        var options by remember { mutableStateOf(false) }
        var exposing by remember { mutableStateOf(false) }
        var exposure by remember { mutableFloatStateOf(.5f) }
        var countdown by remember { mutableIntStateOf(0) }
        var camera by remember { mutableStateOf<Camera?>(null) }
        var photo by remember { mutableStateOf<ImageCapture?>(null) }
        var video by remember { mutableStateOf<VideoCapture<Recorder>?>(null) }
        var zoom by remember { mutableFloatStateOf(1f) }
        val thumb by produceState<ImageBitmap?>(null, saved) { value = withContext(Dispatchers.IO) { latest() } }
        val blocked = Privacy.cameraBlocked
        val locked = busy || countdown > 0
        val ratio = if (tall || movie) AspectRatio.RATIO_16_9 else AspectRatio.RATIO_4_3
        DisposableEffect(granted, blocked, front, movie, ratio) {
            var disposed = false
            var provider: ProcessCameraProvider? = null
            var own = emptyList<UseCase>()
            if (granted && !blocked) {
                val future = ProcessCameraProvider.getInstance(this@CameraActivity)
                future.addListener({
                    if (!disposed) try {
                        val p = future.get()
                        provider = p
                        val shape = ResolutionSelector.Builder().setAspectRatioStrategy(AspectRatioStrategy(ratio, AspectRatioStrategy.FALLBACK_RULE_AUTO)).build()
                        val finder = Preview.Builder().setResolutionSelector(shape).build().also { it.surfaceProvider = preview.surfaceProvider }
                        val selector = if (front) CameraSelector.DEFAULT_FRONT_CAMERA else CameraSelector.DEFAULT_BACK_CAMERA
                        val capture = if (movie) {
                            VideoCapture.withOutput(Recorder.Builder().setAspectRatio(ratio).build()).also { video = it }
                        } else ImageCapture.Builder().setResolutionSelector(shape).setCaptureMode(ImageCapture.CAPTURE_MODE_MINIMIZE_LATENCY).build().also { photo = it }
                        own = listOf(finder, capture)
                        camera = p.bindToLifecycle(this@CameraActivity, selector, finder, capture)
                        zoom = 1f
                        exposure = .5f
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
        LaunchedEffect(camera, flash, movie) {
            photo?.flashMode = flash
            if (camera?.cameraInfo?.hasFlashUnit() == true) camera?.cameraControl?.enableTorch(movie && flash != ImageCapture.FLASH_MODE_OFF)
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
        val mic = sound && !Privacy.micBlocked
        val flashOn = flash != ImageCapture.FLASH_MODE_OFF
        val flashName = when (flash) { ImageCapture.FLASH_MODE_AUTO -> "Auto"; ImageCapture.FLASH_MODE_ON -> "On"; else -> "Off" }
        val nextFlash = {
            if (camera?.cameraInfo?.hasFlashUnit() != true) status = "This lens has no flash"
            else flash = when {
                movie -> if (flashOn) ImageCapture.FLASH_MODE_OFF else ImageCapture.FLASH_MODE_ON
                flash == ImageCapture.FLASH_MODE_OFF -> ImageCapture.FLASH_MODE_AUTO
                flash == ImageCapture.FLASH_MODE_AUTO -> ImageCapture.FLASH_MODE_ON
                else -> ImageCapture.FLASH_MODE_OFF
            }
        }
        val nextTimer = { if (!locked) timer = when (timer) { 0 -> 3; 3 -> 10; else -> 0 } }
        val nextRatio = { if (!locked && !movie) tall = !tall }
        val nextMic = {
            if (locked || Privacy.micBlocked) status = if (locked) "Stop recording first" else "Microphone is off in Privacy"
            else if (sound) sound = false else audio.launch(Manifest.permission.RECORD_AUDIO)
        }
        val shoot = {
            options = false
            when {
                recording != null -> recording?.stop()
                locked || camera == null -> Unit
                movie -> video?.let { film(it, sound) }
                timer > 0 -> countdown = timer
                else -> photo?.let(::capture)
            }
            Unit
        }

        val bar = @Composable {
            Row(Modifier.widthIn(max = 420.dp).fillMaxWidth().padding(horizontal = 16.dp).height(48.dp).film(24.dp).padding(horizontal = 8.dp), Arrangement.SpaceBetween, Alignment.CenterVertically) {
                if (recording != null) {
                    Row(Modifier.fillMaxWidth(), Arrangement.Center, Alignment.CenterVertically) {
                        Box(Modifier.size(9.dp).clip(CircleShape).background(Color(0xFFFF453A)))
                        T("%02d:%02d".format(duration / 60, duration % 60), Nexi.type.headline, white, Modifier.padding(start = 8.dp))
                    }
                } else {
                    Tap(Icons.Bolt, if (flashOn) yellow else white, "Flash", nextFlash)
                    if (movie) Tap(if (mic) Icons.Mic else Icons.Mute, white, "Microphone", nextMic)
                    else T(if (tall) "16:9" else "4:3", Nexi.type.headline, white, Modifier.pressable(onClick = nextRatio).padding(10.dp))
                    if (!movie) Tap(Icons.Timer, if (timer > 0) yellow else white, "Timer", nextTimer)
                    Tap(Icons.More, if (options) yellow else white, "More options") { options = !options; exposing = false }
                }
            }
        }
        val panel = @Composable {
            Column(Modifier.widthIn(max = 420.dp).fillMaxWidth().padding(horizontal = 16.dp).padding(top = 10.dp).film(28.dp).background(Color.Black.copy(.2f)).padding(vertical = 14.dp)) {
                Row { Choice(Icons.Bolt, "Flash", flashName, flashOn, nextFlash)
                    Choice(Icons.Timer, "Timer", if (timer == 0) "Off" else "$timer s", timer > 0) { if (!movie) nextTimer() else status = "The timer works in Photo" }
                    Choice(Icons.Window, "Shape", if (tall || movie) "16:9" else "4:3", false) { if (movie) status = "Video is always 16:9" else nextRatio() } }
                Row(Modifier.padding(top = 14.dp)) { Choice(Icons.Grid, "Grid", if (grid) "On" else "Off", grid) { grid = !grid }
                    Choice(Icons.Sun, "Exposure", "%+.1f".format((exposure - .5f) * 2 * (camera?.cameraInfo?.exposureState?.let { it.exposureCompensationRange.upper * it.exposureCompensationStep.toFloat() } ?: 0f)), exposing) {
                        if (camera?.cameraInfo?.exposureState?.isExposureCompensationSupported == true) exposing = !exposing else status = "This lens sets exposure itself" }
                    Choice(if (mic) Icons.Mic else Icons.Mute, "Video sound", if (mic) "On" else "Off", mic, nextMic) }
                if (exposing) NexiSlider(exposure, { v ->
                    exposure = v
                    camera?.cameraInfo?.exposureState?.exposureCompensationRange?.let { camera?.cameraControl?.setExposureCompensationIndex(((v - .5f) * 2 * it.upper).roundToInt().coerceIn(it.lower, it.upper)) }
                }, Modifier.fillMaxWidth().padding(horizontal = 18.dp).padding(top = 14.dp), height = 40.dp)
            }
        }
        val zooms = @Composable {
            val limits = camera?.cameraInfo?.zoomState?.value
            val steps = listOf(.6f, 1f, 2f, 3f).filter { limits != null && it in limits.minZoomRatio..limits.maxZoomRatio }
            if (steps.size > 1) Row(Modifier.film(23.dp).padding(3.dp), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                steps.forEach { step ->
                    val on = zoom == step
                    Box(Modifier.size(40.dp).clip(CircleShape).background(if (on) white.copy(.24f) else Color.Transparent)
                        .pressable(haptic = true) { camera?.cameraControl?.setZoomRatio(step); zoom = step }, Alignment.Center) {
                        T(step.toString().removeSuffix(".0") + if (on) "×" else "", Nexi.type.label, if (on) yellow else white)
                    }
                }
            }
        }
        val modes = @Composable {
            Row(Modifier.height(42.dp).alpha(if (recording != null) 0f else 1f).film(21.dp).padding(horizontal = 10.dp), Arrangement.spacedBy(6.dp), Alignment.CenterVertically) {
                listOf("Video", "Photo").forEach { name ->
                    val on = movie == (name == "Video")
                    T(name, if (on) Nexi.type.headline else Nexi.type.body, if (on) yellow else white.copy(.85f), Modifier.pressable { if (!locked) movie = name == "Video" }.padding(8.dp))
                }
            }
        }
        val gallery = @Composable {
            Box(Modifier.size(54.dp).clip(Squircle(15.dp)).background(white.copy(.14f)).pressable { if (!locked) startActivity(Intent(this, GalleryActivity::class.java)) }, Alignment.Center) {
                thumb?.let { Image(it, "Open Photos", Modifier.fillMaxSize(), contentScale = ContentScale.Crop) } ?: Icon(Icons.Image, white, 22.dp)
            }
        }
        val shutter = @Composable {
            Box(Modifier.size(80.dp).border(3.5.dp, white, CircleShape).padding(8.dp).pressable(scaleTo = .88f, haptic = true, onClick = shoot), Alignment.Center) {
                Box(Modifier.size(if (recording != null) 30.dp else 64.dp).clip(if (recording != null) Squircle(8.dp) else CircleShape).background(if (movie) Color(0xFFFF453A) else white))
            }
        }
        val flip = @Composable { RoundButton(Icons.Refresh, white.copy(.14f), white, 54.dp) { if (!locked) front = !front } }

        BoxWithConstraints(Modifier.fillMaxSize().background(Color.Black)) {
            val wide = maxWidth > maxHeight
            if (granted && !blocked) {
                val frame = (if (ratio == AspectRatio.RATIO_4_3) 3f / 4 else 9f / 16).let { if (wide) 1 / it else it }
                Box(if (wide) Modifier.align(Alignment.CenterStart).fillMaxHeight().aspectRatio(frame, true)
                    else if (ratio == AspectRatio.RATIO_4_3) Modifier.statusBarsPadding().padding(top = 68.dp).fillMaxWidth().aspectRatio(frame)
                    else Modifier.statusBarsPadding().fillMaxWidth().aspectRatio(frame)) {
                    AndroidView({ preview }, Modifier.fillMaxSize().pointerInput(camera) {
                        detectTapGestures { p ->
                            options = false
                            val point = preview.meteringPointFactory.createPoint(p.x, p.y)
                            camera?.cameraControl?.startFocusAndMetering(FocusMeteringAction.Builder(point).build())
                        }
                    }.pointerInput(camera) {
                        detectTransformGestures { _, _, z, _ ->
                            camera?.cameraInfo?.zoomState?.value?.let { zoom = (zoom * z).coerceIn(it.minZoomRatio, it.maxZoomRatio); camera?.cameraControl?.setZoomRatio(zoom) }
                        }
                    })
                    if (grid) Canvas(Modifier.fillMaxSize()) {
                        for (i in 1..2) {
                            drawLine(white.copy(.4f), Offset(size.width * i / 3, 0f), Offset(size.width * i / 3, size.height), 1.dp.toPx())
                            drawLine(white.copy(.4f), Offset(0f, size.height * i / 3), Offset(size.width, size.height * i / 3), 1.dp.toPx())
                        }
                    }
                    if (!wide && ratio == AspectRatio.RATIO_4_3) Box(Modifier.align(Alignment.BottomCenter).padding(bottom = 14.dp)) { zooms() }
                }
            } else Box(Modifier.align(Alignment.Center)) {
                if (blocked) T("Camera is off in Privacy", color = white)
                else PillButton("Allow camera", white, Color.Black) { grant.launch(Manifest.permission.CAMERA) }
            }
            if (countdown > 0) T(countdown.toString(), Nexi.type.display.copy(fontSize = 96.sp, lineHeight = 100.sp), white, Modifier.align(Alignment.Center))
            Column(Modifier.align(if (wide) Alignment.TopStart else Alignment.TopCenter).systemBarsPadding().padding(top = 8.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                bar()
                if (options && recording == null) panel()
                if (status.isNotEmpty()) T(status, Nexi.type.label, white, Modifier.padding(top = 12.dp).film(20.dp).padding(horizontal = 16.dp, vertical = 10.dp))
            }
            if (wide) Column(Modifier.align(Alignment.CenterEnd).systemBarsPadding().fillMaxHeight().padding(end = 24.dp), Arrangement.SpaceEvenly, Alignment.CenterHorizontally) {
                flip(); zooms(); shutter(); modes(); gallery()
            } else Column(Modifier.align(Alignment.BottomCenter).fillMaxWidth()
                .then(if (ratio != AspectRatio.RATIO_4_3) Modifier.background(Brush.verticalGradient(listOf(Color.Transparent, Color.Black.copy(.55f), Color.Black))) else Modifier)
                .navigationBarsPadding().padding(bottom = 22.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                if (ratio != AspectRatio.RATIO_4_3) zooms()
                modes()
                Row(Modifier.widthIn(max = 420.dp).fillMaxWidth().padding(horizontal = 36.dp).padding(top = 10.dp), Arrangement.SpaceBetween, Alignment.CenterVertically) { gallery(); shutter(); flip() }
            }
        }
    }

    @Composable
    private fun Tap(icon: NexiIcon, color: Color, label: String, click: () -> Unit) =
        Box(Modifier.size(44.dp).semantics { contentDescription = label }.pressable(haptic = true, onClick = click), Alignment.Center) { Icon(icon, color, 22.dp) }

    @Composable
    private fun RowScope.Choice(icon: NexiIcon, label: String, value: String, on: Boolean, click: () -> Unit) {
        val color = if (on) Color(0xFFFFD448) else Color.White
        Column(Modifier.weight(1f).pressable(haptic = true, onClick = click).padding(4.dp), horizontalAlignment = Alignment.CenterHorizontally) {
            Icon(icon, color, 22.dp)
            T(label, Nexi.type.label, Color.White, Modifier.padding(top = 6.dp), maxLines = 1)
            T(value, Nexi.type.caption, color.copy(.8f), maxLines = 1)
        }
    }
}

package com.nexiloop.nexios.recents

import com.nexiloop.nexios.ui.liquid
import android.os.Bundle
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.animation.core.Animatable
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.Orientation
import androidx.compose.foundation.gestures.draggable
import androidx.compose.foundation.gestures.rememberDraggableState
import androidx.compose.foundation.gestures.snapping.rememberSnapFlingBehavior
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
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
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.unit.dp
import com.nexiloop.nexios.sys.Tasks
import com.nexiloop.nexios.sys.Windows
import com.nexiloop.nexios.ui.Empty
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Images
import com.nexiloop.nexios.ui.Motion
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** Recent apps: a row of live cards. Tap one to return to it, flick it up to close it. */
class RecentsActivity : ComponentActivity() {
    private val tasks = mutableStateListOf<Tasks.Entry>()
    private var splitFirst by mutableStateOf<Tasks.Entry?>(null)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.setDecorFitsSystemWindows(false)
        window.addFlags(WindowManager.LayoutParams.FLAG_BLUR_BEHIND)
        window.attributes = window.attributes.apply { blurBehindRadius = (34 * resources.displayMetrics.density).toInt() }
        setContent {
            androidx.activity.compose.BackHandler { leave() }
            NexiTheme(dark = true) {
                com.nexiloop.nexios.ui.Frost(1f)
                Recents(tasks, splitFirst, onOpen = ::open, onClose = ::close, onClear = ::clear, onLeave = ::leave, onFloat = ::float, onSplit = { splitFirst = it })
            }
        }
    }

    override fun onStart() {
        super.onStart()
        splitFirst = null
        tasks.clear()
        tasks.addAll(Tasks.recent(this))
    }

    override fun onStop() {
        super.onStop()
        if (!isChangingConfigurations) finish()
    }


    private fun open(t: Tasks.Entry) {
        val first = splitFirst
        when {
            first != null && first.id != t.id -> Windows.split(first.id, t.id)
            first != null -> { splitFirst = null; return }
            else -> Tasks.resume(this, t.id)
        }
        finish()
        overridePendingTransition(0, 0)
    }

    private fun close(t: Tasks.Entry) {
        Tasks.close(t.id)
        tasks.remove(t)
        if (tasks.isEmpty()) leave()
    }

    private fun clear() {
        tasks.forEach { Tasks.close(it.id) }
        tasks.clear()
        leave()
    }

    private fun float(t: Tasks.Entry) {
        Tasks.home(this)
        Windows.float(t.id)
        finish()
        overridePendingTransition(0, 0)
    }

    private fun leave() {
        Tasks.home(this)
        finish()
        overridePendingTransition(0, 0)
    }
}

@Composable
private fun Recents(
    tasks: List<Tasks.Entry>,
    splitFirst: Tasks.Entry?,
    onOpen: (Tasks.Entry) -> Unit,
    onClose: (Tasks.Entry) -> Unit,
    onClear: () -> Unit,
    onLeave: () -> Unit,
    onFloat: (Tasks.Entry) -> Unit,
    onSplit: (Tasks.Entry?) -> Unit,
) {
    val enter = remember { Animatable(0f) }
    LaunchedEffect(Unit) { enter.animateTo(1f, Motion.smooth()) }
    BoxWithConstraints(
        Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.34f)).pressable(scaleTo = 1f, onClick = onLeave)
            .statusBarsPadding().navigationBarsPadding(),
    ) {
        if (tasks.isEmpty()) {
            Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                Empty(Icons.Layers, "No recent apps", "Apps you open show up here")
            }
            return@BoxWithConstraints
        }
        val wide = maxWidth > maxHeight
        val cardH = minOf(maxHeight - 142.dp, maxHeight * if (wide) .69f else .67f)
        val cardW = cardH * (maxWidth / maxHeight)
        val side = (maxWidth - cardW) / 2
        val list = rememberLazyListState()
        Column(
            Modifier.fillMaxSize().graphicsLayer {
                alpha = enter.value
                val s = 1.06f - 0.06f * enter.value
                scaleX = s; scaleY = s
            },
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.Center,
        ) {
            // Newest on the right, the way the cards were stacked as apps were opened.
            LazyRow(
                state = list,
                reverseLayout = true,
                contentPadding = PaddingValues(horizontal = side),
                horizontalArrangement = Arrangement.spacedBy(18.dp),
                flingBehavior = rememberSnapFlingBehavior(list),
            ) {
                items(tasks, key = { it.id }) { t ->
                    Card(t, cardW, cardH, Modifier.animateItem().graphicsLayer {
                        val layout = list.layoutInfo
                        val card = layout.visibleItemsInfo.firstOrNull { it.key == t.id }
                        val mid = (layout.viewportStartOffset + layout.viewportEndOffset) / 2
                        val delta = card?.let { kotlin.math.abs(it.offset + it.size / 2 - mid).toFloat() / it.size } ?: 0f
                        scaleX = 1f - .06f * delta.coerceAtMost(1f)
                        scaleY = scaleX
                    }, picked = splitFirst?.id == t.id, { onOpen(t) }, { onClose(t) })
                }
            }
            Spacer(Modifier.height(26.dp))
            val centred by remember {
                androidx.compose.runtime.derivedStateOf {
                    val info = list.layoutInfo
                    val mid = (info.viewportStartOffset + info.viewportEndOffset) / 2
                    info.visibleItemsInfo.minByOrNull { kotlin.math.abs(it.offset + it.size / 2 - mid) }?.key
                }
            }
            if (splitFirst != null) Action(null, "Pick the second app  ·  Cancel") { onSplit(null) }
            else Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                val now = tasks.firstOrNull { it.id == centred }
                Action(Icons.Split, "Split") { now?.let(onSplit) }
                Action(Icons.Window, "Window") { now?.let(onFloat) }
                Action(Icons.Close, "Close all", onClear)
            }
        }
    }
}

@Composable
private fun Action(icon: com.nexiloop.nexios.ui.NexiIcon?, text: String, onClick: () -> Unit) {
    Row(
        Modifier.height(48.dp).liquid(24.dp).pressable(haptic = true, onClick = onClick).padding(horizontal = 18.dp),
        horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically,
    ) {
        if (icon != null) com.nexiloop.nexios.ui.Icon(icon, Color.White, 18.dp)
        T(text, Nexi.type.label, Color.White)
    }
}

@Composable
private fun Card(
    t: Tasks.Entry,
    w: androidx.compose.ui.unit.Dp,
    h: androidx.compose.ui.unit.Dp,
    modifier: Modifier,
    picked: Boolean,
    onOpen: () -> Unit,
    onClose: () -> Unit,
) {
    var shot by remember(t.id) { mutableStateOf<ImageBitmap?>(null) }
    var icon by remember(t.id) { mutableStateOf<ImageBitmap?>(null) }
    LaunchedEffect(t.id) {
        withContext(Dispatchers.Default) {
            icon = Images.app(t.pkg, t.cls)
            shot = Tasks.snapshot(t.id)?.asImageBitmap()
        }
    }
    val scope = rememberCoroutineScope()
    val hPx = with(androidx.compose.ui.platform.LocalDensity.current) { h.toPx() }
    val lift = remember { Animatable(0f) }
    val drag = rememberDraggableState { d -> scope.launch { lift.snapTo((lift.value + d).coerceAtMost(40f)) } }
    Column(
        modifier.width(w)
            .graphicsLayer {
                translationY = lift.value
                alpha = (1f + lift.value / (hPx * 0.7f)).coerceIn(0f, 1f)
            }
            .draggable(drag, Orientation.Vertical, onDragStopped = { v ->
                if (lift.value < -hPx * 0.22f || v < -1400f) {
                    lift.animateTo(-hPx * 1.2f, Motion.snappy(), initialVelocity = v)
                    onClose()
                } else {
                    lift.animateTo(0f, Motion.bouncy(), initialVelocity = v)
                }
            }),
    ) {
        Row(Modifier.padding(start = 6.dp, bottom = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.size(30.dp).clip(RoundedCornerShape(9.dp)).background(Nexi.colors.glass)) {
                icon?.let { Image(it, null, Modifier.fillMaxSize()) }
            }
            Spacer(Modifier.width(10.dp))
            T(t.label, Nexi.type.label, maxLines = 1, modifier = Modifier.weight(1f))
        }
        Box(
            Modifier.width(w).height(h)
                .then(if (picked) Modifier.border(3.dp, Nexi.colors.accent, RoundedCornerShape(30.dp)) else Modifier)
                .clip(RoundedCornerShape(30.dp)).background(Nexi.colors.surface)
                .pressable(scaleTo = 0.97f, onClick = onOpen),
            contentAlignment = Alignment.Center,
        ) {
            val s = shot
            if (s != null) Image(s, t.label, Modifier.fillMaxSize(), contentScale = ContentScale.Crop, alignment = Alignment.TopCenter)
            else icon?.let { Image(it, null, Modifier.size(64.dp)) }
        }
    }
}


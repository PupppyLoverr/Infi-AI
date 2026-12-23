package com.nexiloop.nexios.home

import androidx.compose.animation.core.tween
import com.nexiloop.nexios.ui.liquid
import android.content.Intent
import android.graphics.Rect
import android.os.Bundle
import android.text.format.DateFormat
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.animation.core.AnimationState
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.animateTo
import androidx.compose.animation.core.animateIntOffsetAsState
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.ui.input.pointer.PointerEventPass
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.IntSize
import kotlinx.coroutines.delay
import androidx.compose.foundation.Image
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.rememberLazyGridState
import androidx.compose.ui.graphics.Brush
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.Orientation
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.draggable
import androidx.compose.foundation.gestures.rememberDraggableState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.pager.HorizontalPager
import androidx.compose.foundation.pager.rememberPagerState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.Shadow
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.layout.boundsInWindow
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.Velocity
import androidx.compose.ui.input.nestedscroll.nestedScroll
import androidx.compose.ui.input.nestedscroll.NestedScrollSource
import androidx.compose.ui.input.nestedscroll.NestedScrollConnection
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp
import com.nexiloop.nexios.sys.PanelState
import com.nexiloop.nexios.sys.ShellService
import com.nexiloop.nexios.sys.Sys
import com.nexiloop.nexios.ui.Icon
import com.nexiloop.nexios.ui.Icons
import com.nexiloop.nexios.ui.Images
import com.nexiloop.nexios.ui.Motion
import com.nexiloop.nexios.ui.Nexi
import com.nexiloop.nexios.ui.NexiIcon
import com.nexiloop.nexios.ui.NexiTheme
import com.nexiloop.nexios.ui.Prefs
import com.nexiloop.nexios.ui.Squircle
import com.nexiloop.nexios.ui.T
import com.nexiloop.nexios.ui.pressable
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import kotlin.math.roundToInt

/** Open amount of the app drawer and the gestures that drive it. */
private class DrawerState {
    var progress by mutableFloatStateOf(0f)
    var travel = 1600f
    var query by mutableStateOf("")
    var focusSearch by mutableStateOf(false)

    private var from = 0f
    private var lastDy = 0f

    fun grab() { from = progress; lastDy = 0f }

    /**
     * Where a released drag should end. A slow frame can lose the release speed, so a short drag
     * also counts in the direction the finger was last moving.
     */
    fun opens(velocity: Float): Boolean = when {
        kotlin.math.abs(velocity) > 500f -> velocity < 0
        kotlin.math.abs(progress - from) > 0.05f -> lastDy < 0
        else -> from > 0.5f
    }

    fun dragBy(dy: Float) {
        lastDy = dy
        progress = (progress - dy / travel).coerceIn(0f, 1f)
    }

    suspend fun settle(open: Boolean, velocity: Float = 0f) {
        if (!open) { query = ""; focusSearch = false }
        AnimationState(progress, -velocity / travel).animateTo(if (open) 1f else 0f, Motion.smooth()) {
            progress = value.coerceIn(0f, 1f)
        }
    }
}

class HomeActivity : ComponentActivity() {
    private val drawer = DrawerState()
    private var homeSignal by mutableStateOf(0)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        try {
            startService(Intent(this, ShellService::class.java))
        } catch (_: IllegalStateException) {
        }
        Sys.start(this)
        Apps.start(this)
        window.addFlags(WindowManager.LayoutParams.FLAG_BLUR_BEHIND)
        window.setDecorFitsSystemWindows(false)
        Apps.host = java.lang.ref.WeakReference(window.decorView)
        setContent {
            NexiTheme(dark = true) {
                Home(drawer, homeSignal) { radius ->
                    window.attributes = window.attributes.apply { blurBehindRadius = radius }
                }
            }
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        // Home pressed while already home: return to the first page with everything closed.
        if (hasWindowFocus()) homeSignal++
    }
}

private class MenuItem(val icon: NexiIcon, val text: String, val danger: Boolean = false, val run: () -> Unit)

private class Menu(val anchor: Rect, val items: List<MenuItem>)

private fun appMenu(app: AppEntry, anchor: Rect): Menu {
    val docked = app.key in Apps.dock
    val hidden = app.key in Apps.hidden
    return Menu(
        anchor,
        listOfNotNull(
            MenuItem(Icons.Info, "App info") { Apps.info(app) },
            MenuItem(Icons.Pin, if (docked) "Remove from dock" else "Add to dock") { Apps.setDocked(app.key, !docked) },
            if (!docked) MenuItem(Icons.Eye, if (hidden) "Show on home" else "Hide from home") { Apps.setHidden(app.key, !hidden) }
            else MenuItem(Icons.Share, "Open") { Apps.launch(app, anchor) },
            if (!Apps.isSystem(app)) MenuItem(Icons.Trash, "Uninstall", danger = true) { Apps.uninstall(app) } else null,
        ),
    )
}

/** A home item held under the finger after a long press, and where it is hovering. */
private class DragState {
    var cell by mutableStateOf<Cell?>(null)
    var moved by mutableStateOf(false)
    var pos by mutableStateOf(Offset.Zero)
    var target by mutableStateOf<String?>(null)
    var hover by mutableStateOf<Triple<Int, Int, Int>?>(null)
    var edge by mutableIntStateOf(0)
    var grab = Offset.Zero
    var size = IntSize.Zero
    var start = Offset.Zero
    var fromFolder: Int? = null
    var finger = Offset.Zero
    var down = false

    /** Called by an item when it is long-pressed; the gesture in progress then carries it. */
    fun arm(c: Cell, bounds: Rect, folder: Int? = null) {
        if (!down) return
        cell = c; moved = false; fromFolder = folder
        start = finger; pos = finger
        grab = finger - Offset(bounds.left.toFloat(), bounds.top.toFloat())
        size = IntSize(bounds.width(), bounds.height())
    }

    fun clear() {
        cell = null; moved = false; target = null; hover = null; edge = 0; fromFolder = null
    }
}

@Composable
private fun Home(drawer: DrawerState, homeSignal: Int, setBlur: (Int) -> Unit) {
    val scope = rememberCoroutineScope()
    val density = LocalDensity.current
    val context = LocalContext.current
    var menu by remember { mutableStateOf<Menu?>(null) }
    var sheet by remember { mutableStateOf(false) }
    var widgetSheet by remember { mutableStateOf(false) }
    var openFolder by remember { mutableStateOf<Int?>(null) }
    var renaming by remember { mutableStateOf(false) }
    val drag = remember { DragState() }
    val wide = LocalConfiguration.current.screenWidthDp >= 600
    val cols = if (wide) (LocalConfiguration.current.screenWidthDp / 140).coerceIn(6, 10) else Prefs.int("columns", 4).coerceIn(4, 5)
    // A phone on its side has no room for the date and search rows; the grid and dock get the height.
    val short = LocalConfiguration.current.screenHeightDp < 480
    var grid by remember { mutableStateOf(androidx.compose.ui.geometry.Rect.Zero) }
    var dockBox by remember { mutableStateOf(androidx.compose.ui.geometry.Rect.Zero) }
    var cellW by remember { mutableFloatStateOf(1f) }
    var cellH by remember { mutableFloatStateOf(1f) }
    val pager = rememberPagerState { Layout.pages.size.coerceAtLeast(1) }

    LaunchedEffect(Unit) {
        snapshotFlow { if (openFolder != null || sheet || widgetSheet) 10 else (drawer.progress * 10).roundToInt() }.distinctUntilChanged().collect {
            setBlur((it / 10f * 44 * density.density).toInt())
        }
    }
    LaunchedEffect(homeSignal) {
        if (homeSignal > 0) {
            menu = null; sheet = false; widgetSheet = false; openFolder = null
            drawer.settle(false)
            pager.animateScrollToPage(0)
        }
    }
    BackHandler(drawer.progress > 0f || menu != null || sheet || widgetSheet || openFolder != null) {
        if (menu != null) menu = null
        else if (widgetSheet) widgetSheet = false
        else if (sheet) sheet = false
        else if (openFolder != null) openFolder = null
        else scope.launch { drawer.settle(false) }
    }

    // A dragged item settles into the slot it has hovered over for a moment.
    LaunchedEffect(drag.hover) {
        val h = drag.hover ?: return@LaunchedEffect
        delay(170)
        val c = drag.cell ?: return@LaunchedEffect
        val list = Layout.pages.getOrNull(h.first) ?: return@LaunchedEffect
        val occupant = Layout.at(h.first, h.second, h.third)
        if (occupant?.id != c.id) Layout.move(c.id, h.first, if (occupant == null) list.size else list.indexOf(occupant))
        drag.hover = null
    }
    // Holding an item at a screen edge turns the page, adding one past the last.
    LaunchedEffect(drag.edge) {
        val dir = drag.edge
        if (dir == 0) return@LaunchedEffect
        while (true) {
            delay(550)
            val next = pager.currentPage + dir
            if (dir > 0 && next >= Layout.pages.size) Layout.addPage()
            if (next in Layout.pages.indices) pager.animateScrollToPage(next)
        }
    }

    fun dragMove(pos: Offset) {
        val c = drag.cell ?: return
        val edgePx = 22 * density.density
        if (c is AppCell && dockBox.contains(pos)) {
            drag.target = null; drag.hover = null; drag.edge = 0
            val docked = c.key in Apps.dock
            val count = Apps.dock.size + if (docked) 0 else 1
            if (docked || Apps.dock.size < Apps.DOCK_MAX) {
                val i = ((pos.x - dockBox.left) / (dockBox.width / count)).toInt().coerceIn(0, count - 1)
                if (Apps.dock.indexOf(c.key) != i) Apps.dockAt(c.key, i)
            }
        } else if (grid.contains(pos)) {
            val page = pager.currentPage
            val col = ((pos.x - grid.left - 14 * density.density) / cellW).toInt().coerceIn(0, cols - 1)
            val shift = if (short || page != 0) 0 else Layout.topGap(page)
            val row = ((pos.y - grid.top) / cellH).toInt() - shift
            if (row < 0) { drag.target = null; drag.hover = null; return }
            if (c is AppCell && c.key in Apps.dock) { Layout.insert(c, page); Apps.undock(c.key) }
            val occupant = Layout.at(page, col, row)
            val spot = Triple(page, col, row)
            if (occupant == null) {
                drag.target = null
                val list = Layout.pages.getOrNull(page).orEmpty()
                drag.hover = if (list.lastOrNull()?.id == c.id) null else spot
            } else if (occupant.id == c.id) {
                drag.target = null; drag.hover = null
            } else {
                val centre = Offset(grid.left + 14 * density.density + (col + 0.5f) * cellW, grid.top + (row + shift) * cellH + 36 * density.density)
                if (c is AppCell && occupant !is WidgetCell && (pos - centre).getDistance() < cellW * 0.3f) {
                    drag.target = occupant.id; drag.hover = null
                } else {
                    drag.target = null; drag.hover = spot
                }
            }
            drag.edge = if (pos.x < edgePx) -1 else if (pos.x > grid.right - edgePx) 1 else 0
        } else {
            drag.target = null; drag.hover = null; drag.edge = 0
        }
    }

    // A page turned under a held item: it now hovers over the new page.
    LaunchedEffect(pager.settledPage) { if (drag.moved) dragMove(drag.pos) }

    fun drop() {
        val c = drag.cell
        val target = drag.target
        if (drag.moved) {
            if (target != null && c is AppCell) Layout.merge(target, c.key) else Layout.finish()
        }
        drag.clear()
    }

    var pull by remember { mutableFloatStateOf(0f) }
    var searching by remember { mutableStateOf(false) }
    LaunchedEffect(homeSignal) { searching = false }
    val vertical = rememberDraggableState { dy ->
        // Up opens the drawer; down from a closed drawer pulls the notification panel.
        if (drawer.progress > 0f || dy < 0f && pull <= 0f) drawer.dragBy(dy) else {
            pull += dy
            if (pull > 24 * density.density) { PanelState.open(PanelState.NOTIFICATIONS); pull = Float.NEGATIVE_INFINITY }
        }
    }
    Box(
        Modifier
            .fillMaxSize()
            .background(Brush.verticalGradient(listOf(Color(0x17481730), Color.Transparent, Color(0x140A1028), Color(0x26230018))))
            .pointerInput(cols, short) {
                // Watches every gesture ahead of the items; once an item arms a drag, this owns the finger.
                awaitEachGesture {
                    val first = awaitFirstDown(requireUnconsumed = false, pass = PointerEventPass.Initial)
                    drag.down = true
                    drag.finger = first.position
                    while (true) {
                        val e = awaitPointerEvent(PointerEventPass.Initial)
                        val ch = e.changes.firstOrNull { it.id == first.id } ?: break
                        drag.finger = ch.position
                        if (drag.cell != null) {
                            if (!drag.moved && (ch.position - drag.start).getDistance() > viewConfiguration.touchSlop) {
                                drag.moved = true
                                menu = null
                                val c = drag.cell
                                val fid = drag.fromFolder
                                if (fid != null && c is AppCell) { Layout.takeOut(fid, c.key, pager.currentPage); openFolder = null }
                            }
                            if (drag.moved) { drag.pos = ch.position; dragMove(ch.position) }
                            e.changes.forEach { it.consume() }
                        }
                        if (!ch.pressed) break
                    }
                    drag.down = false
                    if (drag.cell != null) drop()
                }
            }
            .draggable(vertical, Orientation.Vertical, enabled = openFolder == null, onDragStarted = { pull = 0f; drawer.grab() }, onDragStopped = { v ->
                pull = 0f
                if (drawer.progress > 0f) drawer.settle(drawer.opens(v), v)
            })
            .pointerInput(Unit) { detectTapGestures(onLongPress = { sheet = true }) },
    ) {
        val p = drawer.progress
        val folderOpen by animateFloatAsState(if (openFolder != null) 1f else 0f, Motion.smooth(), label = "folder")
        com.nexiloop.nexios.ui.Frost(maxOf(p, folderOpen))
        Column(
            Modifier
                .fillMaxSize()
                .graphicsLayer {
                    alpha = (1f - p * 1.6f).coerceIn(0f, 1f) * (1f - folderOpen)
                    val s = 1f - 0.08f * p - 0.05f * folderOpen
                    scaleX = s; scaleY = s
                }
                .statusBarsPadding()
                .navigationBarsPadding(),
        ) {
            BoxWithConstraints(Modifier.weight(1f).fillMaxWidth()) {
                val rows = ((maxHeight - 48.dp) / 100.dp).toInt().coerceAtLeast(2)
                val cw = (maxWidth - 28.dp) / cols
                val chh = (maxHeight - 48.dp) / rows
                val apps = Apps.homeApps()
                LaunchedEffect(cols, rows, apps) { Layout.sync(apps, cols, rows) }
                with(density) { cellW = cw.toPx(); cellH = chh.toPx() }
                Column {
                    HorizontalPager(
                        pager,
                        Modifier.weight(1f).onGloballyPositioned { grid = it.boundsInWindow() },
                        beyondViewportPageCount = 0,
                        userScrollEnabled = drag.cell == null,
                    ) { page ->
                        val cells = Layout.pages.getOrNull(page).orEmpty()
                        val slots = remember(cells, cols, rows) { Layout.pack(cells, cols, rows).first }
                        val gap = if (short || page != 0) 0 else Layout.topGap(page, cols, rows)
                        Box(Modifier.fillMaxSize().padding(horizontal = 14.dp)) {
                            if (gap >= 2 && chh * rows >= 420.dp) {
                                Glance(Modifier.align(Alignment.TopCenter).padding(start = 8.dp, end = 8.dp, top = 10.dp).widthIn(max = 520.dp))
                            }
                            cells.forEach { cell ->
                                key(cell.id) {
                                    val s = slots[cell.id]
                                    if (s != null) {
                                        val at by animateIntOffsetAsState(
                                            with(density) { IntOffset((cw * s.col).roundToPx(), (chh * (s.row + gap)).roundToPx()) },
                                            Motion.smooth(), label = "slot",
                                        )
                                        val carried = drag.moved && drag.cell?.id == cell.id
                                        Box(
                                            Modifier.offset { at }
                                                .size(cw * cell.w.coerceAtMost(cols), chh * cell.h.coerceAtMost(rows))
                                                .graphicsLayer { alpha = if (carried) 0f else 1f },
                                        ) {
                                            when (cell) {
                                                is AppCell -> Apps.byKey(cell.key)?.let { app ->
                                                    AppIcon(app, Modifier.fillMaxSize(), lit = drag.target == cell.id) { r ->
                                                        drag.arm(cell, r); menu = appMenu(app, r)
                                                    }
                                                }
                                                is FolderCell -> FolderTile(
                                                    cell, Modifier.fillMaxSize(), lit = drag.target == cell.id,
                                                    onClick = { renaming = false; openFolder = cell.fid },
                                                    onMenu = { r ->
                                                        drag.arm(cell, r)
                                                        menu = Menu(
                                                            r,
                                                            listOf(
                                                                MenuItem(Icons.Edit, "Rename") { renaming = true; openFolder = cell.fid },
                                                                MenuItem(Icons.Grid, "Ungroup") { Layout.dissolve(cell.fid) },
                                                            ),
                                                        )
                                                    },
                                                )
                                                is WidgetCell -> {
                                                    var b by remember { mutableStateOf(Rect()) }
                                                    WidgetFace(
                                                        cell.kind,
                                                        Modifier.fillMaxSize().padding(horizontal = 7.dp, vertical = 6.dp)
                                                            .onGloballyPositioned {
                                                                val w = it.boundsInWindow()
                                                                b = Rect(w.left.toInt(), w.top.toInt(), w.right.toInt(), w.bottom.toInt())
                                                            }
                                                            .pressable(scaleTo = 0.97f, onLongClick = {
                                                                drag.arm(cell, b)
                                                                menu = Menu(b, listOf(MenuItem(Icons.Trash, "Remove widget", danger = true) { Layout.remove(cell.id) }))
                                                            }) { openWidget(context, cell.kind) },
                                                    )
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    // The search pill turns into page dots while the pages move.
                    Box(Modifier.fillMaxWidth().height(48.dp), Alignment.Center) {
                        val moving by animateFloatAsState(if (pager.isScrollInProgress) 1f else 0f, tween(if (pager.isScrollInProgress) 90 else 260), label = "dots")
                        if (moving < 1f) SearchPill(Modifier.graphicsLayer { alpha = 1f - moving }) { searching = true }
                        if (moving > 0f) Row(Modifier.graphicsLayer { alpha = moving }) {
                            repeat(Layout.pages.size) { i ->
                                val on by animateFloatAsState(if (pager.currentPage == i) 1f else 0f, Motion.snappy(), label = "dot")
                                Box(Modifier.padding(horizontal = 3.dp).size((6 + on).dp).clip(CircleShape).background(Color.White.copy(alpha = 0.35f + 0.6f * on)))
                            }
                        }
                    }
                }
            }
            Dock(
                cols,
                Modifier.align(Alignment.CenterHorizontally).widthIn(max = 520.dp).onGloballyPositioned { dockBox = it.boundsInWindow() },
                carried = (drag.cell as? AppCell)?.key?.takeIf { drag.moved },
            ) { app, r -> drag.arm(AppCell(app.key), r); menu = appMenu(app, r) }
        }

        if (p > 0f) Drawer(drawer, cols, onMenu = { app, r -> menu = appMenu(app, r) }, onClose = { scope.launch { drawer.settle(false) } })
        openFolder?.let { fid ->
            val f = Layout.folder(fid)
            if (f == null) openFolder = null
            else FolderView(f, cols, renaming, onDismiss = { openFolder = null }) { app, r -> drag.arm(AppCell(app.key), r, fid) }
        }
        if (searching) SearchSheet({ searching = false }) { app, m -> IconGlyph(app, m) }
        menu?.let { m -> PopMenu(m, onDismiss = { menu = null }) }
        if (sheet) HomeSheet(onWidgets = { sheet = false; widgetSheet = true }) { sheet = false }
        if (widgetSheet) NexiTheme { WidgetSheet(onDismiss = { widgetSheet = false }) { kind ->
            widgetSheet = false
            val page = Layout.addWidget(kind, pager.currentPage)
            scope.launch { pager.animateScrollToPage(page) }
        } }

        // The item being carried, drawn above everything.
        val c = drag.cell
        if (c != null && drag.moved) {
            Box(
                Modifier
                    .offset { IntOffset((drag.pos.x - drag.grab.x).roundToInt(), (drag.pos.y - drag.grab.y).roundToInt()) }
                    .size(with(density) { drag.size.width.toDp() }, with(density) { drag.size.height.toDp() })
                    .graphicsLayer { scaleX = 1.12f; scaleY = 1.12f; alpha = 0.94f },
            ) {
                when (c) {
                    is AppCell -> Apps.byKey(c.key)?.let { IconGlyph(it, Modifier.fillMaxSize()) }
                    is FolderCell -> FolderGlyph(c, Modifier.fillMaxSize())
                    is WidgetCell -> WidgetFace(c.kind, Modifier.fillMaxSize())
                }
            }
        }
    }
}

@Composable
private fun Glance(modifier: Modifier) {
    val now = Sys.now
    val context = LocalContext.current
    val time = DateFormat.format(if (DateFormat.is24HourFormat(context)) "HH:mm" else "h:mm", now).toString()
    val temp = com.nexiloop.nexios.apps.weather.currentTemperature(now)
    val next = remember(now / 60_000) { NextUp.find(context, now) }
    val dim = Color.White.copy(alpha = .86f)
    Column(modifier.fillMaxWidth().liquid(32.dp).padding(horizontal = 19.dp, vertical = 15.dp)) {
        Row(verticalAlignment = Alignment.Top) {
            Column(Modifier.weight(1f).pressable { openWidget(context, WidgetKind.Clock) }) {
                T(DateFormat.format("EEEE d MMMM", now).toString(), Nexi.type.label.copy(fontSize = 14.sp, fontWeight = FontWeight(580)), Color.White, maxLines = 1)
                T(time, Nexi.type.display.copy(fontFamily = com.nexiloop.nexios.ui.Arc, fontWeight = FontWeight.Normal, fontSize = 70.sp, lineHeight = 76.sp, letterSpacing = 0.em), Color.White, maxLines = 1)
            }
            Column(Modifier.pressable {
                context.startActivity(Intent(context, com.nexiloop.nexios.apps.weather.WeatherActivity::class.java))
            }, horizontalAlignment = Alignment.End) {
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
                    Icon(Icons.Cloud, Color.White, 24.dp)
                    if (temp.isNotBlank()) T(temp, Nexi.type.title.copy(fontSize = 27.sp, fontWeight = FontWeight(520)), Color.White)
                }
                T(if (temp.isBlank()) "Set up weather" else "Weather", Nexi.type.caption.copy(fontSize = 12.5.sp), dim, Modifier.padding(top = 3.dp))
            }
        }
        Box(Modifier.padding(top = 9.dp, bottom = 10.dp).fillMaxWidth().height(.7.dp).background(Color.White.copy(alpha = .26f)))
        Row(Modifier.fillMaxWidth().pressable(scaleTo = .98f) { openWidget(context, next?.widget ?: WidgetKind.Calendar) }, verticalAlignment = Alignment.CenterVertically) {
            Box(Modifier.size(34.dp).clip(CircleShape).background(Color.White.copy(alpha = .18f)), Alignment.Center) { Icon(next?.icon ?: Icons.Calendar, Color.White, 18.dp) }
            Column(Modifier.weight(1f).padding(horizontal = 11.dp)) {
                T(next?.title ?: "Nothing coming up", Nexi.type.body.copy(fontSize = 15.sp, fontWeight = FontWeight(620)), Color.White, maxLines = 1)
                T(next?.detail ?: "Your next event or alarm shows here", Nexi.type.caption.copy(fontSize = 12.5.sp), dim, maxLines = 1)
            }
            if (next != null) T(next.wait, Nexi.type.label.copy(fontWeight = FontWeight(640)), Color.White)
        }
    }
}

@Composable
private fun rememberAppIcon(app: AppEntry): ImageBitmap? {
    var bmp by remember(app.key) { mutableStateOf<ImageBitmap?>(null) }
    val date = if (app.activity.contains("Calendar") || app.pkg == "com.android.calendar") DateFormat.format("d", Sys.now).toString() else ""
    LaunchedEffect(app.key, date) { bmp = withContext(Dispatchers.Default) { Images.app(app.pkg, app.component.className) } }
    return bmp
}

@Composable
private fun IconGlyph(app: AppEntry, modifier: Modifier = Modifier) {
    val bmp = rememberAppIcon(app)
    val shape = when (Prefs.int("icon_shape", 0)) {
        1 -> CircleShape
        2 -> RoundedCornerShape(16)
        else -> Squircle(14.dp, .42f)
    }
    Box(modifier.clip(shape).background(Color.White.copy(alpha = 0.10f))) {
        if (bmp != null) Image(bmp, app.label, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
    }
}

@Composable
private fun FolderGlyph(folder: FolderCell, modifier: Modifier = Modifier) {
    Column(
        modifier.liquid(16.dp).background(Color.White.copy(alpha = 0.16f)).padding(7.dp),
        verticalArrangement = Arrangement.spacedBy(3.dp),
    ) {
        folder.keys.take(9).chunked(3).forEach { row ->
            Row(Modifier.weight(1f).fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(3.dp)) {
                row.forEach { k ->
                    val bmp = Apps.byKey(k)?.let { rememberAppIcon(it) }
                    Box(Modifier.weight(1f).fillMaxSize().clip(RoundedCornerShape(30))) {
                        if (bmp != null) Image(bmp, null, Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
                    }
                }
                repeat(3 - row.size) { Spacer(Modifier.weight(1f)) }
            }
        }
        repeat(3 - (folder.keys.take(9).size + 2) / 3) { Spacer(Modifier.weight(1f)) }
    }
}

private val LabelStyle
    @Composable get() = Nexi.type.caption.copy(fontSize = 12.sp, fontWeight = FontWeight(580), shadow = Shadow(Color.Black.copy(alpha = 0.75f), Offset(0f, 2f), 10f))

/** Icon with a label underneath. [lit] marks it as the place a dragged app would drop into. */
@Composable
private fun Tile(
    label: String?,
    modifier: Modifier,
    lit: Boolean,
    onClick: (Rect) -> Unit,
    onMenu: (Rect) -> Unit,
    glyph: @Composable (Modifier) -> Unit,
) {
    var bounds by remember { mutableStateOf(Rect()) }
    val glow by animateFloatAsState(if (lit) 1f else 0f, Motion.snappy(), label = "lit")
    Column(
        modifier.pressable(scaleTo = 0.88f, onLongClick = { onMenu(bounds) }) { onClick(bounds) },
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        val iconSize = (Prefs.int("icon_size", 58).coerceIn(46, 64) - when { LocalConfiguration.current.screenWidthDp >= 600 && LocalConfiguration.current.screenHeightDp >= 480 -> -10; Prefs.int("columns", 4) == 5 -> 4; else -> 0 }).dp
        Box(Modifier.padding(top = 6.dp).size(iconSize), contentAlignment = Alignment.Center) {
            if (glow > 0f) Box(
                Modifier.size(60.dp).graphicsLayer { scaleX = 1f + 0.3f * glow; scaleY = 1f + 0.3f * glow; alpha = glow }
                    .clip(Squircle(18.dp)).background(Color.White.copy(alpha = 0.3f)),
            )
            glyph(
                Modifier.fillMaxSize().onGloballyPositioned {
                    val b = it.boundsInWindow()
                    bounds = Rect(b.left.toInt(), b.top.toInt(), b.right.toInt(), b.bottom.toInt())
                },
            )
        }
        if (label != null) T(label, LabelStyle, Color.White, Modifier.padding(top = 7.dp, start = 4.dp, end = 4.dp), maxLines = 1, align = TextAlign.Center)
    }
}

@Composable
private fun AppIcon(app: AppEntry, modifier: Modifier = Modifier, label: Boolean = true, lit: Boolean = false, onMenu: (Rect) -> Unit) =
    Tile(app.label.takeIf { label }, modifier, lit, { Apps.launch(app, it) }, onMenu) { IconGlyph(app, it) }

@Composable
private fun FolderTile(folder: FolderCell, modifier: Modifier, lit: Boolean, onClick: () -> Unit, onMenu: (Rect) -> Unit) =
    Tile(folder.name, modifier, lit, { onClick() }, onMenu) { FolderGlyph(folder, it) }

/** An open folder: its name, which can be edited in place, over a card of its apps. */
@Composable
private fun FolderView(folder: FolderCell, cols: Int, rename: Boolean, onDismiss: () -> Unit, onHold: (AppEntry, Rect) -> Unit) {
    val appear = remember { mutableFloatStateOf(0f) }
    LaunchedEffect(Unit) { AnimationState(0f).animateTo(1f, Motion.smooth()) { appear.floatValue = value } }
    var name by remember(folder.fid) { mutableStateOf(folder.name) }
    val focus = remember { FocusRequester() }
    val focusManager = LocalFocusManager.current
    LaunchedEffect(rename) { if (rename) focus.requestFocus() }
    val commit = { name.trim().ifEmpty { "Folder" }.let { if (it != folder.name) Layout.rename(folder.fid, it) } }
    Box(
        Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.34f * appear.floatValue))
            .pointerInput(Unit) { detectTapGestures { commit(); onDismiss() } }
            .imePadding(),
        contentAlignment = Alignment.Center,
    ) {
        Column(
            Modifier.widthIn(max = 480.dp).padding(horizontal = 30.dp).statusBarsPadding().graphicsLayer {
                val s = 0.82f + 0.18f * appear.floatValue
                scaleX = s; scaleY = s; alpha = appear.floatValue
            },
        ) {
            BasicTextField(
                name, { name = it.take(24) },
                Modifier.padding(bottom = 34.dp).fillMaxWidth().focusRequester(focus),
                textStyle = Nexi.type.title.copy(fontSize = 31.sp, textAlign = TextAlign.Center, color = Color.White),
                singleLine = true,
                cursorBrush = SolidColor(Color.White),
                keyboardOptions = KeyboardOptions(imeAction = ImeAction.Done),
                keyboardActions = KeyboardActions(onDone = { commit(); focusManager.clearFocus() }),
            )
            val per = if (cols > 5) 4 else 3
            Column(
                Modifier.fillMaxWidth().clip(Squircle(38.dp)).background(Color(0x45FFFFFF)).verticalScroll(rememberScrollState())
                    .pointerInput(Unit) { detectTapGestures { } }
                    .padding(horizontal = 12.dp, vertical = 16.dp),
            ) {
                folder.keys.mapNotNull { Apps.byKey(it) }.chunked(per).forEach { row ->
                    Row(Modifier.fillMaxWidth().height(104.dp)) {
                        row.forEach { app ->
                            Tile(app.label, Modifier.weight(1f), false, { commit(); onDismiss(); Apps.launch(app, it) }, { onHold(app, it) }) { IconGlyph(app, it) }
                        }
                        repeat(per - row.size) { Spacer(Modifier.weight(1f)) }
                    }
                }
            }
        }
    }
}

@Composable
private fun SearchPill(modifier: Modifier, onClick: () -> Unit) {
    val ai = com.nexiloop.nexios.apps.ai.Ai.on
    Row(
        modifier.height(34.dp).liquid(17.dp).pressable(scaleTo = 0.95f, onClick = onClick).padding(horizontal = 14.dp),
        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(7.dp),
    ) {
        Icon(if (ai) Icons.Sparkle else Icons.Search, Color.White, 15.dp)
        T(if (ai) "Search or ask" else "Search", Nexi.type.label.copy(fontSize = 13.sp, fontWeight = FontWeight(600)), Color.White)
    }
}

@Composable
private fun Dock(cols: Int, modifier: Modifier, carried: String?, onMenu: (AppEntry, Rect) -> Unit) {
    val items = Apps.dock.mapNotNull { Apps.byKey(it) }
    Row(
        modifier
            .padding(start = 14.dp, end = 14.dp, bottom = 10.dp)
            .fillMaxWidth()
            .height(88.dp)
            .liquid(34.dp)
            .padding(horizontal = 6.dp),
        horizontalArrangement = Arrangement.SpaceEvenly,
        verticalAlignment = Alignment.CenterVertically,
    ) {
        items.take(if (cols > 4) 6 else Apps.DOCK_MAX).forEach { app ->
            key(app.key) {
                AppIcon(
                    app,
                    Modifier.weight(1f).graphicsLayer { alpha = if (carried == app.key) 0f else 1f },
                    label = false,
                    onMenu = { onMenu(app, it) },
                )
            }
        }
    }
}

@Composable
private fun Drawer(drawer: DrawerState, cols: Int, onMenu: (AppEntry, Rect) -> Unit, onClose: () -> Unit) {
    val p = drawer.progress
    val focus = remember { FocusRequester() }
    val focusManager = LocalFocusManager.current
    var view by remember { mutableIntStateOf(Prefs.int("drawer_view", 0)) }
    val grouped = view == 1
    val state = rememberLazyGridState()
    val scope = rememberCoroutineScope()
    val matches = remember(drawer.query, Apps.all.toList()) {
        Apps.all.filter { it.label.contains(drawer.query.trim(), true) }
    }
    val list = if (view == 2 && drawer.query.isBlank()) Apps.recent().ifEmpty { matches } else matches
    LaunchedEffect(grouped, drawer.query) { state.scrollToItem(0) }
    // Pulling the list down past its top drags the drawer closed.
    val pullClosed = remember {
        object : NestedScrollConnection {
            override fun onPreScroll(available: Offset, source: NestedScrollSource): Offset {
                if (source != NestedScrollSource.UserInput || drawer.progress >= 1f) return Offset.Zero
                drawer.dragBy(available.y)
                return Offset(0f, available.y)
            }
            override fun onPostScroll(consumed: Offset, available: Offset, source: NestedScrollSource): Offset {
                if (source != NestedScrollSource.UserInput || available.y <= 0f) return Offset.Zero
                if (drawer.progress >= 1f) drawer.grab()
                drawer.dragBy(available.y)
                return Offset(0f, available.y)
            }
            override suspend fun onPreFling(available: Velocity): Velocity {
                if (drawer.progress >= 1f) return Velocity.Zero
                drawer.settle(drawer.opens(available.y), available.y)
                return available
            }
        }
    }
    LaunchedEffect(drawer.focusSearch, p >= 1f) { if (drawer.focusSearch && p >= 1f) focus.requestFocus() }
    LaunchedEffect(p > 0.5f) { if (p <= 0.5f) focusManager.clearFocus() }
    Column(
        Modifier
            .fillMaxSize()
            .nestedScroll(pullClosed)
            .onGloballyPositioned { drawer.travel = it.size.height * 0.7f }
            .graphicsLayer {
                alpha = ((p - 0.25f) / 0.75f).coerceIn(0f, 1f)
                translationY = (1f - p) * 120.dp.toPx()
            }
            .background(Color(0xFF100D1D).copy(alpha = 0.23f * p))
            .statusBarsPadding()
            .navigationBarsPadding()
            .imePadding(),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Column(Modifier.fillMaxWidth().padding(start = 22.dp, end = 22.dp, top = 14.dp, bottom = 14.dp)) {
            T("App Library", Nexi.type.title.copy(fontSize = 30.sp, lineHeight = 36.sp, fontWeight = FontWeight(660), letterSpacing = (-0.03).em), Color.White)
            Row(Modifier.padding(top = 12.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                listOf("A–Z", "Categories", "Recent").forEachIndexed { index, text ->
                    val active = view == index
                    Box(Modifier.height(36.dp).then(if (active) Modifier.clip(CircleShape).background(Color.White) else Modifier.liquid(18.dp))
                        .pressable(haptic = true) { view = index; Prefs.set("drawer_view", index) }.padding(horizontal = 16.dp), Alignment.Center) {
                        T(text, Nexi.type.label, if (active) Color(0xFF14202E) else Color.White)
                    }
                }
            }
        }
        Row(Modifier.weight(1f).fillMaxWidth()) {
            if (list.isEmpty()) {
                T("No apps match “${drawer.query.trim()}”", Nexi.type.body, Color.White, Modifier.fillMaxWidth().padding(top = 42.dp), align = TextAlign.Center)
            } else {
                LazyVerticalGrid(
                    GridCells.Fixed(cols), Modifier.weight(1f), state = state,
                    contentPadding = PaddingValues(start = 12.dp, end = 4.dp, top = 6.dp, bottom = 26.dp),
                ) {
                    val groups = if (grouped) list.groupBy { it.category }.toSortedMap() else mapOf("" to list)
                    groups.forEach { (name, apps) ->
                        if (grouped) item(span = { GridItemSpan(maxLineSpan) }) {
                            T(name, Nexi.type.headline, Color.White, Modifier.padding(start = 14.dp, bottom = 12.dp))
                        }
                        items(apps, key = { it.key }) { app ->
                            AppIcon(app, Modifier.height(102.dp), onMenu = { onMenu(app, it) })
                        }
                    }
                }
                if (view == 0 && drawer.query.isBlank() && LocalConfiguration.current.screenHeightDp >= 560) {
                    Column(Modifier.width(25.dp).fillMaxHeight().padding(vertical = 10.dp),
                        verticalArrangement = Arrangement.SpaceEvenly, horizontalAlignment = Alignment.CenterHorizontally) {
                        for (letter in 'A'..'Z') {
                            val index = list.indexOfFirst { it.label.startsWith(letter, true) }
                            T(letter.toString(), Nexi.type.caption.copy(fontSize = 10.sp, lineHeight = 11.sp),
                                Color.White.copy(alpha = if (index >= 0) .98f else .48f),
                                Modifier.fillMaxWidth().pressable(enabled = index >= 0) {
                                    scope.launch { state.scrollToItem(index) }
                                }, align = TextAlign.Center)
                        }
                    }
                }
            }
        }
        Row(
            Modifier.widthIn(max = 540.dp).padding(start = 18.dp, end = 18.dp, top = 10.dp, bottom = 16.dp).fillMaxWidth().height(48.dp)
                .liquid(25.dp).padding(horizontal = 18.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Icon(Icons.Search, Color.White.copy(alpha = 0.9f), 19.dp)
            Spacer(Modifier.width(10.dp))
            Box(Modifier.weight(1f)) {
                if (drawer.query.isEmpty()) T("Search apps", Nexi.type.body, Color.White.copy(alpha = 0.6f))
                BasicTextField(
                    drawer.query, { drawer.query = it },
                    Modifier.fillMaxWidth().focusRequester(focus),
                    textStyle = Nexi.type.body.copy(color = Color.White),
                    singleLine = true,
                    cursorBrush = SolidColor(Nexi.colors.accent),
                    keyboardOptions = KeyboardOptions(imeAction = ImeAction.Go),
                    keyboardActions = KeyboardActions(onGo = { list.firstOrNull()?.let { Apps.launch(it, null) } }),
                )
            }
            if (drawer.query.isNotEmpty()) {
                Box(Modifier.size(28.dp).pressable { drawer.query = "" }, contentAlignment = Alignment.Center) {
                    Icon(Icons.Close, Color.White.copy(alpha = 0.8f), 16.dp)
                }
            } else Icon(Icons.ChevronDown, Color.White, 22.dp, Modifier.pressable(onClick = onClose))
        }
    }
}

@Composable
private fun MenuRow(icon: NexiIcon, text: String, tint: Color = Color.White, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().height(48.dp).pressable(scaleTo = 0.97f, onClick = onClick).padding(horizontal = 16.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Icon(icon, tint, 19.dp)
        Spacer(Modifier.width(12.dp))
        T(text, Nexi.type.body.copy(fontWeight = FontWeight(520)), tint)
    }
}

@Composable
private fun PopMenu(menu: Menu, onDismiss: () -> Unit) {
    val density = LocalDensity.current
    val cfg = LocalConfiguration.current
    val grow by animateFloatAsState(1f, Motion.bouncy(), label = "menu")
    val appear = remember { mutableFloatStateOf(0f) }
    LaunchedEffect(Unit) { AnimationState(0f).animateTo(1f, Motion.snappy()) { appear.floatValue = value } }
    Box(
        Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.32f * appear.floatValue))
            .pointerInput(Unit) { detectTapGestures { onDismiss() } },
    ) {
        val w = 216.dp
        val hPx = with(density) { (menu.items.size * 48 + 12).dp.toPx() }
        val wPx = with(density) { w.toPx() }
        val screenW = with(density) { cfg.screenWidthDp.dp.toPx() }
        val x = (menu.anchor.centerX() - wPx / 2).coerceIn(with(density) { 12.dp.toPx() }, screenW - wPx - with(density) { 12.dp.toPx() })
        val above = menu.anchor.top - hPx - with(density) { 10.dp.toPx() }
        val y = if (above > with(density) { 48.dp.toPx() }) above else menu.anchor.bottom + with(density) { 30.dp.toPx() }
        Column(
            Modifier
                .offset { IntOffset(x.roundToInt(), y.roundToInt()) }
                .width(w)
                .graphicsLayer {
                    val s = 0.86f + 0.14f * appear.floatValue * grow
                    scaleX = s; scaleY = s; alpha = appear.floatValue
                }
                .liquid(24.dp)
                .padding(vertical = 6.dp),
        ) {
            menu.items.forEach { item ->
                MenuRow(item.icon, item.text, if (item.danger) Nexi.colors.danger else Color.White) { onDismiss(); item.run() }
            }
        }
    }
}

@Composable
private fun HomeSheet(onWidgets: () -> Unit, onDismiss: () -> Unit) {
    val appear = remember { mutableFloatStateOf(0f) }
    LaunchedEffect(Unit) { AnimationState(0f).animateTo(1f, Motion.smooth()) { appear.floatValue = value } }
    val current = Prefs.int("wallpaper", Apps.DEFAULT_WALLPAPER)
    Box(
        Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.3f * appear.floatValue))
            .pointerInput(Unit) { detectTapGestures { onDismiss() } },
        contentAlignment = Alignment.BottomCenter,
    ) {
        Column(
            Modifier
                .navigationBarsPadding()
                .padding(12.dp)
                .fillMaxWidth()
                .graphicsLayer { translationY = (1f - appear.floatValue) * 320.dp.toPx(); alpha = appear.floatValue }
                .liquid(34.dp)
                .pointerInput(Unit) { detectTapGestures { } }
                .padding(vertical = 18.dp),
        ) {
            T("Wallpaper", Nexi.type.headline, Color.White, Modifier.padding(horizontal = 22.dp))
            Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = 18.dp, vertical = 14.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                Apps.wallpapers.forEachIndexed { i, (name, res) ->
                    Column(Modifier.width(68.dp).pressable { Apps.applyWallpaper(i) }, horizontalAlignment = Alignment.CenterHorizontally) {
                        Box(
                            Modifier.fillMaxWidth().height(112.dp).clip(RoundedCornerShape(16.dp))
                                .background(if (i == current) Nexi.colors.accent else Color.White.copy(alpha = 0.12f)).padding(2.5.dp),
                        ) {
                            Image(painterResource(res), name, Modifier.fillMaxSize().clip(RoundedCornerShape(14.dp)), contentScale = ContentScale.Crop)
                        }
                        T(name, Nexi.type.caption, Color.White.copy(alpha = if (i == current) 1f else 0.7f), Modifier.padding(top = 6.dp))
                    }
                }
            }
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceEvenly) {
                val cols = Prefs.int("columns", 4)
                val shape = Prefs.int("icon_shape", 0)
                listOf(
                    MenuItem(Icons.Grid, "Widgets", run = onWidgets),
                    MenuItem(Icons.Apps, "Icons") { Prefs.set("icon_shape", (shape + 1) % 3) },
                    MenuItem(Icons.Layers, "$cols columns") { Prefs.set("columns", if (cols == 4) 5 else 4) },
                    MenuItem(Icons.Check, "Done", run = onDismiss),
                ).forEach { action ->
                    Column(Modifier.weight(1f).pressable(onClick = action.run).padding(vertical = 10.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                        Icon(action.icon, Color.White, 24.dp)
                        T(action.text, Nexi.type.caption, Color.White, Modifier.padding(top = 9.dp))
                    }
                }
            }
        }
    }
}

/** Picker of every NexiOS widget, each drawn live at its real size. */
@Composable
private fun WidgetSheet(onDismiss: () -> Unit, onPick: (WidgetKind) -> Unit) {
    val appear = remember { mutableFloatStateOf(0f) }
    LaunchedEffect(Unit) { AnimationState(0f).animateTo(1f, Motion.smooth()) { appear.floatValue = value } }
    Box(
        Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.4f * appear.floatValue))
            .pointerInput(Unit) { detectTapGestures { onDismiss() } },
        contentAlignment = Alignment.BottomCenter,
    ) {
        Column(
            Modifier
                .statusBarsPadding()
                .navigationBarsPadding()
                .padding(start = 12.dp, end = 12.dp, bottom = 12.dp, top = 60.dp)
                .fillMaxWidth()
                .graphicsLayer { translationY = (1f - appear.floatValue) * 600.dp.toPx(); alpha = appear.floatValue }
                .clip(Squircle(34.dp))
                .background(Nexi.colors.bg)
                .pointerInput(Unit) { detectTapGestures { } }
                .padding(top = 20.dp),
        ) {
            var filter by remember { mutableStateOf("") }
            T("Widgets", Nexi.type.title, modifier = Modifier.padding(horizontal = 22.dp))
            BasicTextField(filter, { filter = it }, Modifier.padding(16.dp).fillMaxWidth().clip(CircleShape).background(Nexi.colors.glassHigh).padding(14.dp),
                singleLine = true, textStyle = Nexi.type.body.copy(color = Nexi.colors.text), decorationBox = { text ->
                    Box { if (filter.isEmpty()) T("Search widgets", color = Nexi.colors.textDim); text() }
                })
            val matches = WidgetKind.entries.filter { it.title.contains(filter.trim(), true) }
            val small = matches.filter { it.w <= 2 }
            val big = matches.filter { it.w > 2 }
            Column(
                Modifier.verticalScroll(rememberScrollState()).padding(horizontal = 16.dp, vertical = 16.dp),
                verticalArrangement = Arrangement.spacedBy(16.dp),
            ) {
                small.chunked(2).forEach { row ->
                    Row(horizontalArrangement = Arrangement.spacedBy(14.dp)) {
                        row.forEach { k -> WidgetChoice(k, Modifier.weight(1f), onPick) }
                        repeat(2 - row.size) { Spacer(Modifier.weight(1f)) }
                    }
                }
                big.forEach { k -> WidgetChoice(k, Modifier.fillMaxWidth(), onPick) }
            }
        }
    }
}

@Composable
private fun WidgetChoice(kind: WidgetKind, modifier: Modifier, onPick: (WidgetKind) -> Unit) {
    Column(modifier.pressable(scaleTo = 0.95f, haptic = true) { onPick(kind) }, horizontalAlignment = Alignment.CenterHorizontally) {
        Box(Modifier.fillMaxWidth().height(158.dp)) {
            WidgetFace(kind, Modifier.fillMaxSize())
            // Previews are for looking at; touches go to the tile.
            Box(Modifier.fillMaxSize().pointerInput(Unit) { awaitPointerEventScope { while (true) awaitPointerEvent(PointerEventPass.Initial) } })
        }
        T(kind.title, Nexi.type.body.copy(fontWeight = FontWeight(600)), modifier = Modifier.padding(top = 8.dp))
        T(kind.blurb, Nexi.type.caption, Nexi.colors.textDim, align = TextAlign.Center)
    }
}

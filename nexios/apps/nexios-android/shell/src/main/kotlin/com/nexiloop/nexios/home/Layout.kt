package com.nexiloop.nexios.home

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nexiloop.nexios.ui.Prefs
import org.json.JSONArray
import org.json.JSONObject

/** One thing placed on a home page. */
sealed interface Cell {
    val id: String
    val w: Int get() = 1
    val h: Int get() = 1
}

data class AppCell(val key: String) : Cell {
    override val id get() = "a:$key"
}

data class FolderCell(val fid: Int, val name: String, val keys: List<String>) : Cell {
    override val id get() = "f:$fid"
}

data class WidgetCell(val wid: Int, val kind: WidgetKind) : Cell {
    override val id get() = "w:$wid"
    override val w get() = kind.w
    override val h get() = kind.h
}

enum class WidgetKind(val title: String, val blurb: String, val w: Int, val h: Int) {
    Weather("Weather", "Now, and today's high and low", 2, 2),
    Today("Calendar", "The next two things in your day", 2, 2),
    Clock("Clock", "The time at a glance", 2, 2),
    Calendar("Month", "Today and this month", 4, 2),
    Battery("Battery", "Charge level and state", 2, 2),
    Music("Music", "What's playing, with controls", 4, 2),
    Notes("Notes", "Your pinned or latest note", 2, 2),
    Storage("Storage", "Space used on this phone", 2, 2),
}

/** Top-left grid position of a placed cell. */
data class Slot(val col: Int, val row: Int)

/**
 * The home pages. Each page is an ordered list; positions come from packing that order into the
 * grid, so reordering is a list move and everything else reflows.
 */
object Layout {
    var pages by mutableStateOf<List<List<Cell>>>(emptyList())
        private set
    var cols = 4
        private set
    var rows = 6
        private set
    /** The arrangement the user made. [pages] is this reflowed to the current grid, so turning the screen never rearranges it. */
    private var base: List<List<Cell>> = emptyList()
    private var nextId = 1
    private var loaded = false

    private fun load() {
        if (loaded) return
        loaded = true
        val raw = Prefs.string("layout", "")
        if (raw.isEmpty()) return
        try {
            val o = JSONObject(raw)
            nextId = o.optInt("next", 1)
            val ps = o.getJSONArray("pages")
            base = List(ps.length()) { i ->
                val p = ps.getJSONArray(i)
                (0 until p.length()).mapNotNull { j ->
                    val c = p.getJSONObject(j)
                    when (c.optString("t")) {
                        "a" -> AppCell(c.getString("k"))
                        "f" -> c.getJSONArray("k").let { k -> FolderCell(c.getInt("id"), c.optString("n", "Folder"), List(k.length()) { k.getString(it) }) }
                        "w" -> WidgetKind.entries.firstOrNull { it.name == c.optString("w") }?.let { WidgetCell(c.getInt("id"), it) }
                        else -> null
                    }
                }
            }
        } catch (_: Exception) {
            base = emptyList()
        }
    }

    fun save() {
        val ps = JSONArray()
        base.forEach { p ->
            val a = JSONArray()
            p.forEach { c ->
                a.put(
                    when (c) {
                        is AppCell -> JSONObject().put("t", "a").put("k", c.key)
                        is FolderCell -> JSONObject().put("t", "f").put("id", c.fid).put("n", c.name).put("k", JSONArray(c.keys))
                        is WidgetCell -> JSONObject().put("t", "w").put("id", c.wid).put("w", c.kind.name)
                    },
                )
            }
            ps.put(a)
        }
        Prefs.set("layout", JSONObject().put("next", nextId).put("pages", ps).toString())
    }

    /** Packs [page] into the grid in order. Returns where each cell lands and the cells that did not fit. */
    fun pack(page: List<Cell>, cols: Int = this.cols, rows: Int = this.rows): Pair<Map<String, Slot>, List<Cell>> {
        val used = Array(rows) { BooleanArray(cols) }
        val placed = LinkedHashMap<String, Slot>()
        val over = ArrayList<Cell>()
        for (c in page) {
            val w = c.w.coerceAtMost(cols)
            val h = c.h.coerceAtMost(rows)
            var slot: Slot? = null
            search@ for (r in 0..rows - h) for (col in 0..cols - w) {
                var free = true
                check@ for (y in r until r + h) for (x in col until col + w) if (used[y][x]) { free = false; break@check }
                if (free) { slot = Slot(col, r); break@search }
            }
            if (slot == null) over += c else {
                for (y in slot.row until slot.row + h) for (x in slot.col until slot.col + w) used[y][x] = true
                placed[c.id] = slot
            }
        }
        return placed to over
    }

    /** The cell covering grid position ([col], [row]) on [page], if any. */
    fun at(page: Int, col: Int, row: Int): Cell? {
        val p = pages.getOrNull(page) ?: return null
        val slots = pack(p).first
        return p.firstOrNull { c ->
            val s = slots[c.id] ?: return@firstOrNull false
            col in s.col until s.col + c.w.coerceAtMost(cols) && row in s.row until s.row + c.h.coerceAtMost(rows)
        }
    }

    /** Pushes anything that no longer fits onto the following page and, when [prune], drops empty pages. */
    private fun settle(input: List<List<Cell>>, prune: Boolean): List<List<Cell>> {
        val out = input.map { it.toMutableList() }.toMutableList()
        var i = 0
        while (i < out.size) {
            val over = pack(out[i]).second
            if (over.isNotEmpty()) {
                out[i].removeAll(over.toSet())
                if (i + 1 == out.size) out += mutableListOf<Cell>()
                out[i + 1].addAll(0, over)
            }
            i++
        }
        val kept = if (prune) out.filter { it.isNotEmpty() } else out
        return kept.ifEmpty { listOf(emptyList()) }
    }

    private fun commit(next: List<List<Cell>>, prune: Boolean = true) {
        pages = settle(next, prune)
        base = pages
        save()
    }

    /** Called when the grid size is known or the set of home apps changes. */
    fun sync(apps: List<AppEntry>, cols: Int = this.cols, rows: Int = this.rows) {
        load()
        this.cols = cols
        this.rows = rows
        if (base.isEmpty() && apps.any { it.activity == "FilesActivity" }) {
            val available = apps.filter { it.pkg == "com.nexiloop.nexios" }.associateBy { it.activity }
            fun keys(vararg names: String) = names.mapNotNull { available["${it}Activity"]?.key }
            val first = keys("Camera", "Gallery", "Clock", "Settings", "Notes", "Files", "Calendar", "Ai", "Link", "Recorder", "Calc").map { AppCell(it) }
            val tools = keys("Weather", "Contacts", "Space", "Browser", "Music", "Phone", "Messages")
            val folder = FolderCell(nextId++, "Tools", tools)
            base = listOf(listOf(WidgetCell(nextId++, WidgetKind.Weather), WidgetCell(nextId++, WidgetKind.Today)) + first + folder, listOf(WidgetCell(nextId++, WidgetKind.Music), WidgetCell(nextId++, WidgetKind.Calendar)))
            save()
        }
        val live = apps.map { it.key }.toSet()
        val seen = HashSet<String>()
        val next = base.map { p ->
            p.mapNotNull { c ->
                when (c) {
                    is AppCell -> c.takeIf { it.key in live && seen.add(it.key) }
                    is WidgetCell -> c
                    is FolderCell -> {
                        val keys = c.keys.filter { it in live && seen.add(it) }
                        when (keys.size) {
                            0 -> null
                            1 -> AppCell(keys[0])
                            else -> c.copy(keys = keys)
                        }
                    }
                }
            }.toMutableList()
        }.toMutableList()
        if (next.isEmpty()) next += mutableListOf<Cell>()
        // New apps go after everything else, in the order given.
        next.last().addAll(apps.filter { it.key !in seen }.map { AppCell(it.key) })
        val kept = next.filter { it.isNotEmpty() }
        if (kept != base) { base = kept; save() }
        val settled = settle(next, prune = true)
        if (settled != pages) pages = settled
    }

    fun find(id: String): Pair<Int, Int>? {
        pages.forEachIndexed { p, list -> list.indexOfFirst { it.id == id }.let { if (it >= 0) return p to it } }
        return null
    }

    /** Moves the cell [id] so it sits at [index] of [page]. Empty pages survive until [finish]. */
    fun move(id: String, page: Int, index: Int) {
        val (fp, fi) = find(id) ?: return
        val next = pages.map { it.toMutableList() }.toMutableList()
        val cell = next[fp].removeAt(fi)
        while (next.size <= page) next += mutableListOf<Cell>()
        next[page].add(index.coerceIn(0, next[page].size), cell)
        pages = settle(next, prune = false)
        base = pages
    }

    fun insert(cell: Cell, page: Int, index: Int = Int.MAX_VALUE) {
        val next = pages.map { it.toMutableList() }.toMutableList()
        while (next.size <= page) next += mutableListOf<Cell>()
        next[page].add(index.coerceIn(0, next[page].size), cell)
        pages = settle(next, prune = false)
        base = pages
    }

    /** Adds an empty page at the end so a dragged item can be carried onto it. */
    fun addPage() {
        if (pages.lastOrNull()?.isEmpty() != true) pages = pages + listOf(emptyList())
    }

    /** Ends an edit: drops empty pages and saves. */
    fun finish() = commit(pages)

    /** Drops app [key] onto the cell [target]: two apps become a folder, a folder gains the app. */
    fun merge(target: String, key: String) {
        val next = pages.map { p -> p.filterNot { it is AppCell && it.key == key }.toMutableList() }
        for (p in next) {
            val i = p.indexOfFirst { it.id == target }
            if (i < 0) continue
            when (val t = p[i]) {
                is AppCell -> p[i] = FolderCell(nextId++, "Folder", listOf(t.key, key))
                is FolderCell -> p[i] = t.copy(keys = t.keys + key)
                is WidgetCell -> p.add(i + 1, AppCell(key))
            }
        }
        commit(next)
    }

    fun folder(fid: Int): FolderCell? = pages.firstNotNullOfOrNull { p -> p.firstOrNull { it is FolderCell && it.fid == fid } as FolderCell? }

    fun rename(fid: Int, name: String) =
        commit(pages.map { p -> p.map { if (it is FolderCell && it.fid == fid) it.copy(name = name) else it } })

    /** Takes [key] out of its folder and puts it on [page]; a folder left with one app becomes that app. */
    fun takeOut(fid: Int, key: String, page: Int) {
        val next = pages.map { p ->
            p.map { c ->
                if (c is FolderCell && c.fid == fid) (c.keys - key).let { k -> if (k.size == 1) AppCell(k[0]) else c.copy(keys = k) } else c
            }.toMutableList()
        }.toMutableList()
        while (next.size <= page) next += mutableListOf<Cell>()
        next[page].add(AppCell(key))
        pages = settle(next, prune = false)
        base = pages
        save()
    }

    /** Replaces the folder with its apps, in place. */
    fun dissolve(fid: Int) =
        commit(pages.map { p -> p.flatMap { c -> if (c is FolderCell && c.fid == fid) c.keys.map { AppCell(it) } else listOf(c) } })

    /** Adds a widget to [page], or to the first later page with room for it. */
    fun addWidget(kind: WidgetKind, page: Int): Int {
        val cell = WidgetCell(nextId++, kind)
        val next = pages.map { it.toMutableList() }.toMutableList()
        var at = page.coerceIn(0, next.lastIndex)
        while (at < next.size && pack(next[at] + cell).second.isNotEmpty()) at++
        if (at == next.size) next += mutableListOf<Cell>()
        next[at].add(cell)
        commit(next)
        return find(cell.id)?.first ?: 0
    }

    fun remove(id: String) = commit(pages.map { p -> p.filterNot { it.id == id } })
}

import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Quickshell.Hyprland
import Quickshell.Services.SystemTray
import Quickshell.Widgets

// The dock: pinned apps, running apps, a divider, Downloads and Trash.
// Uses three separate Loader-backed, anchor-immutable PanelWindows:
//   - macOS / Minimal: floating bottom pill (anchors.bottom: true)
//   - Taskbar: full-width bottom bar (anchors { bottom; left; right })
//   - Unity: left-edge vertical rail (anchors { left; top; bottom })
// Inactive loaders destroy and unmap their wlr-layer-surface cleanly so
// switching layouts never leaves a stale vertical glass pillar or phantom buffer.
Scope {
    id: dockScope
    property var screenModel
    property var shell
    readonly property bool isUnity: Theme.layoutStyle === "unity"
    readonly property bool isTaskbar: Theme.layoutStyle === "taskbar"
    readonly property bool isMinimal: Theme.layoutStyle === "minimal"

    readonly property var pinned: ["solyra-files", "firefox", "solyra-term", "org.gnome.TextEditor", "mpv", "solyra-settings"]
    readonly property var bundled: ({ "solyra-files": "Finder", "solyra-term": "Terminal", "solyra-settings": "Settings" })
    readonly property int cell: 46
    readonly property int gap: 6

    // Recently used apps that are not pinned (macOS's recent-apps section):
    // remembered as they come to the front, newest first, three kept.
    property var recent: []
    Connections {
        target: ToplevelManager
        function onActiveToplevelChanged() {
            const w = ToplevelManager.activeToplevel
            if (!w || !w.appId || dockScope.pinned.indexOf(w.appId) >= 0) return
            dockScope.recent = [w.appId].concat(dockScope.recent.filter(x => x !== w.appId)).slice(0, 3)
        }
    }
    Connections {
        target: Theme
        function onLayoutStyleChanged() {
            dockScope.pointerMx = -1
            dockScope.forcedMx = -1
        }
    }

    property real pointerMx: -1
    property real forcedMx: -1
    readonly property real mx: forcedMx >= 0 ? forcedMx : pointerMx
    readonly property bool activeHover: !isUnity && !isTaskbar && mx >= 0 && Theme.dockMagnify && !Theme.reduceMotion
    readonly property bool hidden: (Theme.dockAutohide || isMinimal) && !isTaskbar && pointerMx < 0 && forcedMx < 0
    signal downloadsStackToggled()

    // Bring a minimised window back to the focused desktop and focus it.
    function restore(address) {
        const clean = String(address || "").replace(/^0x/i, "")
        if (!/^[0-9a-fA-F]{1,16}$/.test(clean)) return
        const ws = Hyprland.focusedWorkspace ? Hyprland.focusedWorkspace.id : 1
        Hyprland.dispatch("hl.dsp.window.move({ workspace = " + ws + ", window = 'address:0x" + clean + "' })")
        Hyprland.dispatch("hl.dsp.focus({ window = 'address:0x" + clean + "' })")
    }

    // An item's resting centre along the dock (dividers are narrower than
    // icons), for the magnification curve.
    function centreOf(i) {
        let pos = 8
        for (let k = 0; k < i; k++) pos += (items[k].kind === "sep" ? 9 : cell) + gap
        return pos + (items[i] && items[i].kind === "sep" ? 4.5 : cell / 2)
    }

    function entryFor(id) { return DesktopEntries.byId(id) || DesktopEntries.heuristicLookup(id) }
    function windowsOf(appId) {
        return ToplevelManager.toplevels.values.filter(w =>
            w.appId && (w.appId === appId
                || w.appId.toLowerCase().indexOf(appId.toLowerCase()) >= 0
                || appId.toLowerCase().indexOf(w.appId.toLowerCase()) >= 0))
    }

    // Items, in macOS 26/27's three sections: pinned apps | recent and running
    // apps (and apps running in the background) | minimised windows,
    // Downloads and Trash.
    readonly property var items: {
        const out = []
        const seen = {}
        // Desktop entries load asynchronously: touch the list so this
        // binding re-runs once they arrive.
        const _apps = DesktopEntries.applications.values.length
        for (const id of pinned) {
            const e = entryFor(id)
            // Keep our own apps even before (or without) a desktop entry.
            if (!e && !(id in bundled)) continue
            out.push({ kind: "app", id: id, entry: e, appId: id })
            seen[id] = true
        }
        const middle = []
        for (const w of ToplevelManager.toplevels.values) {
            if (!w.appId || seen[w.appId]) continue
            let dup = false
            for (const k in seen) if (windowsOf(k).indexOf(w) >= 0) dup = true
            if (dup) continue
            seen[w.appId] = true
            middle.push({ kind: "app", id: w.appId, entry: entryFor(w.appId), appId: w.appId })
        }
        for (const id of recent) {
            if (seen[id]) continue
            const e = entryFor(id)
            if (!e) continue
            seen[id] = true
            middle.push({ kind: "app", id: id, entry: e, appId: id })
        }
        for (const t of SystemTray.items.values) {
            const id = (t.id || "").toLowerCase()
            if (!id || seen[id] || windowsOf(id).length) continue
            seen[id] = true
            middle.push({ kind: "bg", id: id, entry: entryFor(id), appId: id, tray: t })
        }
        if (middle.length) { out.push({ kind: "sep" }); for (const x of middle) out.push(x) }
        out.push({ kind: "sep" })
        for (const t of Hyprland.toplevels.values) {
            if (!t.workspace || t.workspace.name !== "special:minimized") continue
            const appId = t.wayland ? t.wayland.appId : ""
            out.push({ kind: "min", id: "min-" + t.address, appId: appId, entry: entryFor(appId), title: t.title, address: t.address })
        }
        out.push({ kind: "downloads", id: "downloads" })
        out.push({ kind: "trash", id: "trash" })
        return out
    }

    // 1. Floating macOS / Minimal bottom pill dock — anchors never mutate.
    Loader {
        id: macosLoader
        active: !dockScope.isUnity && !dockScope.isTaskbar
        sourceComponent: PanelWindow {
            id: macosWin
            screen: dockScope.screenModel
            anchors.bottom: true
            implicitWidth: dockScope.activeHover ? macosCard.width + 148 : macosCard.width
            implicitHeight: dockScope.activeHover ? 140 : (dockScope.hidden ? 8 : macosCard.height + 4)
            exclusiveZone: (Theme.dockAutohide || dockScope.isMinimal) ? 0 : macosCard.height + 4
            color: "transparent"
            WlrLayershell.namespace: "solyra-dock"

            Glass {
                id: macosCard
                kind: "dock"
                r: 20
                shadow: false
                x: Math.round((parent.width - width) / 2)
                anchors.bottom: parent.bottom
                anchors.bottomMargin: dockScope.hidden ? -(height + 12) : 4
                Behavior on anchors.bottomMargin { enabled: !Theme.reduceMotion; NumberAnimation { duration: Theme.ms(220); easing.type: Easing.OutCubic } }
                height: 62
                width: macosRow.width + 16
                Behavior on width {
                    enabled: !Theme.reduceMotion
                    SpringAnimation { spring: 4.8; damping: 0.48; epsilon: 0.3 }
                }
                HoverHandler {
                    onPointChanged: dockScope.pointerMx = point.position.x
                    onHoveredChanged: if (!hovered) dockScope.pointerMx = -1
                }

                Row {
                    id: macosRow
                    x: 8
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 6
                    spacing: dockScope.gap
                    Repeater {
                        model: dockScope.items
                        DockItem {
                            required property var modelData
                            required property int index
                            item: modelData
                            dock: dockScope
                            centre: dockScope.centreOf(index)
                            cardHeight: macosCard.height
                            rowY: macosRow.y
                        }
                    }
                }
            }
        }
    }

    // 2. Full-width unified bottom Taskbar — anchors { bottom; left; right }
    //    never mutate, guaranteeing unclipped right cluster (Spotlight, CC, Clock).
    Loader {
        id: taskbarLoader
        active: dockScope.isTaskbar
        sourceComponent: PanelWindow {
            id: taskbarWin
            screen: dockScope.screenModel
            anchors { bottom: true; left: true; right: true }
            implicitHeight: 52
            exclusiveZone: 52
            color: "transparent"
            WlrLayershell.namespace: "solyra-dock"

            Glass {
                id: taskbarCard
                kind: "dock"
                r: 0
                shadow: false
                anchors.fill: parent

                Row {
                    id: taskbarRow
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 3
                    spacing: dockScope.gap
                    Repeater {
                        model: dockScope.items
                        DockItem {
                            required property var modelData
                            required property int index
                            item: modelData
                            dock: dockScope
                            centre: dockScope.centreOf(index)
                            cardHeight: taskbarCard.height
                            rowY: taskbarRow.y
                        }
                    }
                }

                Row {
                    anchors.right: parent.right
                    anchors.rightMargin: 16
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    Rectangle {
                        width: 30; height: 30; radius: 8
                        color: tbSearchHov.hovered ? Qt.rgba(1, 1, 1, 0.16) : "transparent"
                        Icon { anchors.centerIn: parent; name: "search"; size: 15; color: Theme.ink; opacity: 0.92 }
                        HoverHandler { id: tbSearchHov }
                        TapHandler { onTapped: if (dockScope.shell) dockScope.shell.spotlight("") }
                    }
                    Rectangle {
                        width: 30; height: 30; radius: 8
                        color: tbCcHov.hovered ? Qt.rgba(1, 1, 1, 0.16) : "transparent"
                        Icon { anchors.centerIn: parent; name: "sliders"; size: 15; color: Theme.ink; opacity: 0.92 }
                        HoverHandler { id: tbCcHov }
                        TapHandler { onTapped: if (dockScope.shell) dockScope.shell.control() }
                    }
                    Rectangle {
                        width: tbClock.implicitWidth + 16; height: 30; radius: 8
                        color: tbClockHov.hovered ? Qt.rgba(1, 1, 1, 0.16) : "transparent"
                        Text {
                            id: tbClock
                            anchors.centerIn: parent
                            text: Qt.formatDateTime(taskbarClock.date, "h:mm AP")
                            color: Theme.ink; font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wTitle
                            SystemClock { id: taskbarClock; precision: SystemClock.Minutes }
                        }
                        HoverHandler { id: tbClockHov }
                        TapHandler { onTapped: if (dockScope.shell) dockScope.shell.notificationCenter() }
                    }
                }
            }
        }
    }

    // 3. Left-edge vertical Unity dock — separate Loader destroys the
    //    wlr-layer-surface cleanly when switching back to macOS or Taskbar.
    Loader {
        id: unityLoader
        active: dockScope.isUnity
        sourceComponent: PanelWindow {
            id: unityWin
            screen: dockScope.screenModel
            anchors { left: true; top: true; bottom: true }
            implicitWidth: dockScope.hidden ? 8 : unityCard.width + 12
            exclusiveZone: Theme.dockAutohide ? 0 : unityCard.width + 12
            color: "transparent"
            WlrLayershell.namespace: "solyra-dock"

            Glass {
                id: unityCard
                kind: "dock"
                r: 20
                shadow: false
                x: dockScope.hidden ? -(width + 12) : 6
                anchors.verticalCenter: parent.verticalCenter
                Behavior on x { enabled: !Theme.reduceMotion; NumberAnimation { duration: Theme.ms(220); easing.type: Easing.OutCubic } }
                width: 62
                height: Math.min(parent.height - 80, unityRow.height + 16)
                HoverHandler {
                    onPointChanged: dockScope.pointerMx = point.position.y
                    onHoveredChanged: if (!hovered) dockScope.pointerMx = -1
                }

                Column {
                    id: unityRow
                    x: 8
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: dockScope.gap
                    Repeater {
                        model: dockScope.items
                        DockItem {
                            required property var modelData
                            required property int index
                            item: modelData
                            dock: dockScope
                            centre: dockScope.centreOf(index)
                            cardHeight: unityCard.height
                            rowY: unityRow.y
                        }
                    }
                }
            }
        }
    }
}

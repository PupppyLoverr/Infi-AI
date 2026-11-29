import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Quickshell.Hyprland
import Quickshell.Services.SystemTray
import Quickshell.Widgets

// Anchor-immutable multi-layout Dock:
// Uses separate Loaders for macOS/minimal (bottom-only), Unity (left-only),
// and Taskbar (bottom+left+right) so no PanelWindow ever mutates its
// WlrLayershell anchors at runtime (eliminates the full-height glass pillar
// and anchor conflict warnings).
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

    property var recent: []
    Connections {
        target: ToplevelManager
        function onActiveToplevelChanged() {
            const w = ToplevelManager.activeToplevel
            if (!w || !w.appId || dockScope.pinned.indexOf(w.appId) >= 0) return
            dockScope.recent = [w.appId].concat(dockScope.recent.filter(x => x !== w.appId)).slice(0, 3)
        }
    }

    property real pointerMx: -1
    property real forcedMx: -1
    readonly property real mx: forcedMx >= 0 ? forcedMx : pointerMx
    readonly property bool hidden: (Theme.dockAutohide || isMinimal) && pointerMx < 0 && forcedMx < 0
    signal downloadsStackToggled()

    function restore(address) {
        const clean = String(address || "").replace(/^0x/i, "")
        if (!/^[0-9a-fA-F]{1,16}$/.test(clean)) return
        const ws = Hyprland.focusedWorkspace ? Hyprland.focusedWorkspace.id : 1
        Hyprland.dispatch("hl.dsp.window.move({ workspace = " + ws + ", window = 'address:0x" + clean + "' })")
        Hyprland.dispatch("hl.dsp.focus({ window = 'address:0x" + clean + "' })")
    }

    function centreOf(i) {
        let x = 8
        for (let k = 0; k < i; k++) x += (items[k].kind === "sep" ? 9 : cell) + gap
        return x + (items[i] && items[i].kind === "sep" ? 4.5 : cell / 2)
    }

    function entryFor(id) { return DesktopEntries.byId(id) || DesktopEntries.heuristicLookup(id) }
    function windowsOf(appId) {
        return ToplevelManager.toplevels.values.filter(w =>
            w.appId && (w.appId === appId
                || w.appId.toLowerCase().indexOf(appId.toLowerCase()) >= 0
                || appId.toLowerCase().indexOf(w.appId.toLowerCase()) >= 0))
    }

    readonly property var items: {
        const out = []
        const seen = {}
        const _apps = DesktopEntries.applications.values.length
        for (const id of pinned) {
            const e = entryFor(id)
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

    // 1. macOS / Minimal Dock (anchor-immutable: bottom only)
    Loader {
        active: !dockScope.isUnity && !dockScope.isTaskbar
        sourceComponent: PanelWindow {
            id: macWin
            screen: dockScope.screenModel
            anchors { bottom: true }
            readonly property bool activeHover: dockScope.mx >= 0 && Theme.dockMagnify && !Theme.reduceMotion
            implicitWidth: activeHover ? macCard.width + 148 : macCard.width
            implicitHeight: activeHover ? 140 : (dockScope.hidden ? 8 : macCard.height + 4)
            exclusiveZone: (Theme.dockAutohide || dockScope.isMinimal) ? 0 : macCard.height + 4
            color: "transparent"
            WlrLayershell.namespace: "solyra-dock-" + Theme.materialFor("dock")

            property alias dockCard: macCard
            property alias dockRow: macRow

            Glass {
                id: macCard
                kind: "dock"
                r: 20
                shadow: false
                anchors.bottom: parent.bottom
                anchors.bottomMargin: dockScope.hidden ? -(height + 12) : 4
                anchors.horizontalCenter: parent.horizontalCenter
                Behavior on anchors.bottomMargin { enabled: !Theme.reduceMotion; NumberAnimation { duration: Theme.ms(220); easing.type: Easing.OutCubic } }
                height: 62
                width: macRow.width + 16
                Behavior on width {
                    enabled: !Theme.reduceMotion
                    SpringAnimation { spring: 4.8; damping: 0.48; epsilon: 0.3 }
                }
                HoverHandler {
                    onPointChanged: dockScope.pointerMx = point.position.x
                    onHoveredChanged: if (!hovered) dockScope.pointerMx = -1
                }

                Row {
                    id: macRow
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
                            hostCard: macCard
                            hostRow: macRow
                            centre: dockScope.centreOf(index)
                        }
                    }
                }
            }
        }
    }

    // 2. Unity Vertical Dock (anchor-immutable: left + top + bottom)
    Loader {
        active: dockScope.isUnity
        sourceComponent: PanelWindow {
            id: unityWin
            screen: dockScope.screenModel
            anchors { left: true; top: true; bottom: true }
            implicitWidth: dockScope.hidden ? 8 : unityCard.width + 12
            exclusiveZone: Theme.dockAutohide ? 0 : unityCard.width + 12
            color: "transparent"
            WlrLayershell.namespace: "solyra-dock-unity-" + Theme.materialFor("dock")

            Glass {
                id: unityCard
                kind: "dock"
                r: 20
                shadow: false
                anchors.left: parent.left
                anchors.leftMargin: dockScope.hidden ? -(width + 12) : 6
                anchors.verticalCenter: parent.verticalCenter
                width: 62
                height: Math.min(parent.height - 80, unityCol.height + 16)
                HoverHandler {
                    onPointChanged: dockScope.pointerMx = point.position.y
                    onHoveredChanged: if (!hovered) dockScope.pointerMx = -1
                }

                Column {
                    id: unityCol
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: dockScope.gap
                    Repeater {
                        model: dockScope.items
                        DockItem {
                            required property var modelData
                            required property int index
                            item: modelData
                            dock: dockScope
                            hostCard: unityCard
                            hostRow: unityCol
                            centre: dockScope.centreOf(index)
                        }
                    }
                }
            }
        }
    }

    // 3. Taskbar Panel (anchor-immutable: bottom + left + right)
    Loader {
        active: dockScope.isTaskbar
        sourceComponent: PanelWindow {
            id: tbWin
            screen: dockScope.screenModel
            anchors { bottom: true; left: true; right: true }
            implicitHeight: 52
            exclusiveZone: 52
            color: "transparent"
            WlrLayershell.namespace: "solyra-dock-taskbar-" + Theme.materialFor("dock")

            Glass {
                id: tbCard
                kind: "dock"
                r: 0
                shadow: false
                anchors.fill: parent

                HoverHandler {
                    onPointChanged: dockScope.pointerMx = point.position.x
                    onHoveredChanged: if (!hovered) dockScope.pointerMx = -1
                }

                Row {
                    id: tbRow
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
                            hostCard: tbCard
                            hostRow: tbRow
                            centre: dockScope.centreOf(index)
                        }
                    }
                }

                Row {
                    anchors.right: parent.right
                    anchors.rightMargin: 16
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 12

                    Rectangle {
                        width: 28; height: 28; radius: 8
                        color: tbSearchHov.hovered ? Qt.rgba(1, 1, 1, 0.14) : "transparent"
                        Icon { anchors.centerIn: parent; name: "search"; size: 15; opacity: 0.92 }
                        HoverHandler { id: tbSearchHov }
                        TapHandler { onTapped: if (dockScope.shell) dockScope.shell.spotlight("") }
                    }
                    Rectangle {
                        width: 28; height: 28; radius: 8
                        color: tbCcHov.hovered ? Qt.rgba(1, 1, 1, 0.14) : "transparent"
                        Icon { anchors.centerIn: parent; name: "toggles"; size: 15; opacity: 0.92 }
                        HoverHandler { id: tbCcHov }
                        TapHandler { onTapped: if (dockScope.shell) dockScope.shell.control() }
                    }
                    Rectangle {
                        width: tbClockText.implicitWidth + 14; height: 28; radius: 8
                        color: tbClockHov.hovered ? Qt.rgba(1, 1, 1, 0.14) : "transparent"
                        Text {
                            id: tbClockText
                            anchors.centerIn: parent
                            text: Qt.formatDateTime(tbClock.date, "h:mm AP")
                            color: "white"
                            font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wTitle
                            font.features: { "tnum": 1 }
                            SystemClock { id: tbClock; precision: SystemClock.Minutes }
                        }
                        HoverHandler { id: tbClockHov }
                        TapHandler { onTapped: if (dockScope.shell) dockScope.shell.notificationCenter() }
                    }
                }
            }
        }
    }
}

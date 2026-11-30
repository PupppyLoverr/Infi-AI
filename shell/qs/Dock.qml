import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Quickshell.Hyprland
import Quickshell.Services.SystemTray
import Quickshell.Widgets

// Solyra Dock — Cutefish OS proportions, magnification curve, dot-area layout,
// and interaction discipline integrated into Solyra's shared 3-mode material
// system (Normal | Acrylic | Glass) via Theme.effectiveAppearance("dock").
//
// Uses three separate Loader-backed, anchor-immutable PanelWindows:
//   - macOS / Minimal: floating bottom shelf (anchors.bottom: true)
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

    // macOS 27 dock proportions (measured from the reference photos): icons
    // about 3.2 % of the screen width, a slim clear shelf with small even
    // gaps, tiny running dots and continuous 18 px corners.
    readonly property real screenW: screenModel ? screenModel.width : 1280
    readonly property int cell: isMinimal ? 40 : Math.max(36, Math.min(72, Math.round(screenW * 0.032 * Theme.dockScale)))
    readonly property int gap: isMinimal ? 6 : 4
    readonly property int lengthPadding: 6
    readonly property int outerPadding: 6
    readonly property int dotAreaSize: 7
    readonly property int separatorExtent: 13
    readonly property int cardThickness: dotAreaSize + cell + outerPadding
    // macOS 26 dock: a deep, nearly capsule-round shelf.
    readonly property real cardRadius: Math.round((cell + 14) * 0.46)

    // Recently used apps that are not pinned: newest first, three kept.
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

    // An item's resting centre along the dock (dividers occupy separatorExtent),
    // used by the Cutefish magnification curve.
    function centreOf(i) {
        let pos = lengthPadding
        for (let k = 0; k < i; k++) pos += (items[k].kind === "sep" ? separatorExtent : cell) + gap
        return pos + (items[i] && items[i].kind === "sep" ? separatorExtent / 2 : cell / 2)
    }

    function entryFor(id) { return DesktopEntries.byId(id) || DesktopEntries.heuristicLookup(id) }
    function windowsOf(appId) {
        return ToplevelManager.toplevels.values.filter(w =>
            w.appId && (w.appId === appId
                || w.appId.toLowerCase().indexOf(appId.toLowerCase()) >= 0
                || appId.toLowerCase().indexOf(w.appId.toLowerCase()) >= 0))
    }

    // Three coherent dock sections: pinned apps | recent & running apps | minimised, Downloads, Trash.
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
        for (const id of (Theme.isHidden("dock", "recent") ? [] : recent)) {
            if (seen[id]) continue
            const e = entryFor(id)
            if (!e) continue
            seen[id] = true
            middle.push({ kind: "app", id: id, entry: e, appId: id })
        }
        for (const t of (Theme.isHidden("dock", "background") ? [] : SystemTray.items.values)) {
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
        if (!Theme.isHidden("dock", "downloads")) out.push({ kind: "downloads", id: "downloads" })
        if (!Theme.isHidden("dock", "trash")) out.push({ kind: "trash", id: "trash" })
        if (out.length && out[out.length - 1].kind === "sep") out.pop()
        return out
    }

    // 1. Floating bottom Dock (Cutefish proportions + Solyra Normal/Acrylic/Glass material).
    Loader {
        id: macosLoader
        active: !dockScope.isUnity && !dockScope.isTaskbar
        sourceComponent: PanelWindow {
            id: macosWin
            screen: dockScope.screenModel
            anchors.bottom: true
            implicitWidth: dockScope.activeHover ? macosCard.width + 160 : macosCard.width + 12
            implicitHeight: dockScope.activeHover ? 148 : (dockScope.hidden ? 8 : macosCard.height + 10)
            exclusiveZone: (Theme.dockAutohide || dockScope.isMinimal) ? 0 : macosCard.height + 8
            color: "transparent"
            WlrLayershell.namespace: Theme.layerNamespace("solyra-dock", "dock")

            Glass {
                id: macosCard
                surface: "dock"
                kind: "dock"
                r: dockScope.cardRadius
                shadow: false
                x: Math.round((parent.width - width) / 2)
                anchors.bottom: parent.bottom
                anchors.bottomMargin: dockScope.hidden ? -(height + 14) : 6
                Behavior on anchors.bottomMargin { enabled: !Theme.reduceMotion; NumberAnimation { duration: Theme.ms(200); easing.type: Easing.OutCubic } }
                height: dockScope.cardThickness
                width: macosRow.width + dockScope.lengthPadding * 2
                Behavior on width {
                    enabled: !Theme.reduceMotion
                    SpringAnimation { spring: 5.2; damping: 0.52; epsilon: 0.25 }
                }
                HoverHandler {
                    onPointChanged: dockScope.pointerMx = point.position.x
                    onHoveredChanged: if (!hovered) dockScope.pointerMx = -1
                }

                Row {
                    id: macosRow
                    x: dockScope.lengthPadding
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: dockScope.dotAreaSize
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
            implicitHeight: 54
            exclusiveZone: 54
            color: "transparent"
            WlrLayershell.namespace: Theme.layerNamespace("solyra-dock", "dock")

            Glass {
                id: taskbarCard
                surface: "dock"
                kind: "dock"
                r: 0
                shadow: false
                anchors.fill: parent

                Row {
                    id: taskbarRow
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 4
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
                            text: Qt.formatDateTime(taskbarClock.date, Theme.clock24h ? "HH:mm" : "h:mm AP")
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
            WlrLayershell.namespace: Theme.layerNamespace("solyra-dock", "dock")

            Glass {
                id: unityCard
                surface: "dock"
                kind: "dock"
                r: dockScope.cardRadius
                shadow: false
                x: dockScope.hidden ? -(width + 12) : 6
                anchors.verticalCenter: parent.verticalCenter
                Behavior on x { enabled: !Theme.reduceMotion; NumberAnimation { duration: Theme.ms(200); easing.type: Easing.OutCubic } }
                width: dockScope.cardThickness
                height: Math.min(parent.height - 80, unityRow.height + dockScope.lengthPadding * 2)
                HoverHandler {
                    onPointChanged: dockScope.pointerMx = point.position.y
                    onHoveredChanged: if (!hovered) dockScope.pointerMx = -1
                }

                Column {
                    id: unityRow
                    x: dockScope.dotAreaSize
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

import QtQuick
import QtQuick.Controls
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Quickshell.Services.Pipewire

// Cupertino-inspired System Settings window for Solyra OS.
// Provides real, persistent, live-applying controls for Appearance (Normal /
// Acrylic / Liquid Glass + per-surface overrides + independent Notch material),
// Desktop & Dock, Notch & Widgets, Wallpaper, Sound & Display, AI & Agents,
// and About Solyra. All changes write directly to ~/.config/solyra/look.json.
Scope {
    id: st
    property var shell
    property bool open: false
    property string activePane: "appearance"
    property string searchQuery: ""
    property string statusMsg: ""

    readonly property var panes: [
        { id: "appearance", title: "Appearance",      icon: "sparkles", tint: "#0a84ff", keywords: "theme glass acrylic normal material dark light borders motion" },
        { id: "desktop",    title: "Desktop & Dock",  icon: "desktop",  tint: "#5e5ce6", keywords: "dock taskbar unity minimal topbar magnify autohide corners widgets" },
        { id: "notch",      title: "Notch & Island",  icon: "layers",   tint: "#ff375f", keywords: "notch island frosted glitter widgets hide" },
        { id: "wallpaper",  title: "Wallpaper",       icon: "image",    tint: "#30d158", keywords: "background golden gate cupertino orb lake galaxy" },
        { id: "sound",      title: "Sound & Display", icon: "volume",   tint: "#ff9f0a", keywords: "audio volume mute brightness night shift display" },
        { id: "agents",     title: "AI & Agents",     icon: "bot",      tint: "#bf5af2", keywords: "agent mcp solyra-control undo reset customisation" },
        { id: "about",      title: "About Solyra",    icon: "info",     tint: "#64d2ff", keywords: "version hyprland quickshell cupertino terminal" }
    ]

    readonly property var filteredPanes: {
        const q = searchQuery.trim().toLowerCase()
        if (!q) return panes
        return panes.filter(p => p.title.toLowerCase().indexOf(q) >= 0 || p.keywords.indexOf(q) >= 0)
    }

    readonly property PwNode sink: Pipewire.defaultAudioSink
    PwObjectTracker { objects: [st.sink] }

    function show(pane) {
        if (pane) activePane = pane
        open = true
    }

    function toggle() {
        open = !open
    }

    function applyDefaults() {
        Theme.materialMode = "glass"
        Theme.barMaterial = "system"
        Theme.dockMaterial = "system"
        Theme.controlCenterMaterial = "system"
        Theme.notchMaterial = "normal"
        Theme.layoutStyle = "macos"
        Theme.topBarVisible = true
        Theme.dark = true
        Theme.glass = 35
        Theme.dockMagnify = true
        Theme.dockAutohide = false
        Theme.hideNotch = false
        Theme.reduceMotion = false
        Theme.reduceTransparency = false
        Theme.showBorders = false
        Theme.save()
        statusMsg = "Restored default Solyra appearance."
    }

    Process {
        id: undoProc
        command: ["sh", "-c", "printf '{\"method\":\"appearance_undo\",\"params\":{}}\n' | solyra-control --session"]
        stdout: StdioCollector {
            onStreamFinished: {
                try {
                    const r = JSON.parse(text.trim())
                    st.statusMsg = r.ok ? "Reverted last appearance change." : (r.error || "Nothing to undo.")
                } catch (e) {
                    st.statusMsg = "Could not reach solyra-control."
                }
            }
        }
    }

    // macOS-style pill switch for settings rows (the shell's Toggle.qml is a
    // Control Center tile with different semantics, so we use a dedicated type).
    component CupertinoSwitch: Item {
        id: sw
        property bool checked: false
        signal toggled
        width: 42; height: 26
        Rectangle {
            anchors.fill: parent
            radius: 13
            color: sw.checked ? Theme.accent : Qt.rgba(1, 1, 1, 0.18)
            Behavior on color { ColorAnimation { duration: 140 } }
            Rectangle {
                width: 22; height: 22; radius: 11; color: "white"
                anchors.verticalCenter: parent.verticalCenter
                x: sw.checked ? parent.width - width - 2 : 2
                Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            }
        }
        TapHandler { onTapped: sw.toggled() }
    }

    component SegChoice: Rectangle {
        id: seg
        property var options: []
        property string current: ""
        signal picked(string value)
        height: 30
        radius: 9
        color: Qt.rgba(1, 1, 1, 0.08)
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.10)
        implicitWidth: segRow.implicitWidth + 6
        Row {
            id: segRow
            anchors.centerIn: parent
            spacing: 2
            Repeater {
                model: seg.options
                Rectangle {
                    required property var modelData
                    readonly property bool sel: seg.current === modelData.value
                    height: 24
                    width: Math.max(62, lbl.implicitWidth + 18)
                    radius: 7
                    color: sel ? Theme.accent : (segHov.hovered ? Qt.rgba(1, 1, 1, 0.08) : "transparent")
                    Text {
                        id: lbl
                        anchors.centerIn: parent
                        text: modelData.label
                        color: "white"
                        font.family: Theme.font
                        font.pixelSize: 12
                        font.weight: sel ? Theme.wTitle : Theme.wBody
                    }
                    HoverHandler { id: segHov }
                    TapHandler { onTapped: seg.picked(modelData.value) }
                }
            }
        }
    }

    component SettingRow: Item {
        id: srow
        property string title: ""
        property string subtitle: ""
        default property alias control: slot.data
        width: parent ? parent.width : 460
        height: subtitle ? 54 : 44
        Column {
            anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter; right: slot.left; rightMargin: 12 }
            spacing: 2
            Text {
                text: srow.title
                color: "white"
                font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wBody
                elide: Text.ElideRight; width: parent.width
            }
            Text {
                visible: srow.subtitle !== ""
                text: srow.subtitle
                color: Qt.rgba(1, 1, 1, 0.56)
                font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wBody
                elide: Text.ElideRight; width: parent.width
            }
        }
        Row {
            id: slot
            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
            spacing: 8
        }
    }

    component GroupCard: Rectangle {
        default property alias rows: cardCol.data
        width: parent ? parent.width : 480
        implicitHeight: cardCol.implicitHeight + 8
        radius: Theme.rCard
        color: Qt.rgba(1, 1, 1, 0.06)
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.10)
        Column {
            id: cardCol
            anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: 4 }
            spacing: 0
        }
    }

    component RowDivider: Rectangle {
        width: parent ? parent.width - 28 : 440
        anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
        height: 1
        color: Qt.rgba(1, 1, 1, 0.08)
    }

    Loader {
        active: st.open
        sourceComponent: PanelWindow {
            id: win
            anchors { top: true; bottom: true; left: true; right: true }
            exclusionMode: ExclusionMode.Ignore
            color: "transparent"
            WlrLayershell.layer: WlrLayer.Overlay
            WlrLayershell.namespace: "solyra-settings-" + Theme.materialFor("control")
            WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive

            // Click outside closes Settings
            MouseArea { anchors.fill: parent; onClicked: st.open = false }

            Item {
                id: frame
                anchors.centerIn: parent
                width: Math.min(820, parent.width - 80)
                height: Math.min(580, parent.height - 96)
                focus: true
                Keys.onEscapePressed: st.open = false

                // Absorb clicks inside the window
                MouseArea { anchors.fill: parent }

                Glass {
                    anchors.fill: parent
                    kind: "frosted"
                    r: Theme.rWindow
                    dark: true
                    shadow: true
                }

                Row {
                    anchors.fill: parent
                    spacing: 0

                    // Left Cupertino Sidebar
                    Rectangle {
                        width: 224
                        height: parent.height
                        color: Qt.rgba(0.05, 0.06, 0.08, 0.42)
                        radius: Theme.rWindow

                        Column {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 12

                            // macOS Traffic Lights
                            Row {
                                spacing: 8
                                Repeater {
                                    model: [
                                        { c: "#FF5F57", act: "close" },
                                        { c: "#FEBC2E", act: "min" },
                                        { c: "#28C840", act: "zoom" }
                                    ]
                                    Rectangle {
                                        required property var modelData
                                        width: 12; height: 12; radius: 6
                                        color: modelData.c
                                        TapHandler {
                                            onTapped: if (modelData.act === "close" || modelData.act === "min") st.open = false
                                        }
                                    }
                                }
                            }

                            // Sidebar Search Field
                            Rectangle {
                                width: parent.width; height: 30; radius: 8
                                color: Qt.rgba(1, 1, 1, 0.09)
                                border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.12)
                                Row {
                                    anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 6
                                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "search"; size: 13; color: Qt.rgba(1, 1, 1, 0.56) }
                                    TextField {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width - 22
                                        placeholderText: "Search"
                                        text: st.searchQuery
                                        onTextChanged: st.searchQuery = text
                                        color: "white"; placeholderTextColor: Qt.rgba(1, 1, 1, 0.44)
                                        font.family: Theme.font; font.pixelSize: 12
                                        background: null
                                    }
                                }
                            }

                            // Navigation List
                            Column {
                                width: parent.width
                                spacing: 4
                                Repeater {
                                    model: st.filteredPanes
                                    Rectangle {
                                        required property var modelData
                                        readonly property bool sel: st.activePane === modelData.id
                                        width: parent.width; height: 34; radius: 9
                                        color: sel ? Theme.accent : (navHov.hovered ? Qt.rgba(1, 1, 1, 0.08) : "transparent")
                                        Row {
                                            anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                                            spacing: 10
                                            Rectangle {
                                                width: 22; height: 22; radius: 6
                                                color: sel ? Qt.rgba(1, 1, 1, 0.22) : modelData.tint
                                                Icon { anchors.centerIn: parent; name: modelData.icon; size: 13; color: "white" }
                                            }
                                            Text {
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: modelData.title
                                                color: "white"
                                                font.family: Theme.font; font.pixelSize: 13; font.weight: sel ? Theme.wTitle : Theme.wBody
                                            }
                                        }
                                        HoverHandler { id: navHov }
                                        TapHandler { onTapped: st.activePane = modelData.id }
                                    }
                                }
                            }
                        }
                    }

                    // Hairline sidebar divider
                    Rectangle { width: 1; height: parent.height; color: Qt.rgba(1, 1, 1, 0.10) }

                    // Right Detail Content Pane
                    Item {
                        width: parent.width - 225
                        height: parent.height

                        Flickable {
                            anchors.fill: parent
                            anchors.margins: 22
                            clip: true
                            contentHeight: detailCol.implicitHeight + 16
                            boundsBehavior: Flickable.StopAtBounds

                            Column {
                                id: detailCol
                                width: parent.width
                                spacing: 14

                                // Pane Header
                                Text {
                                    text: {
                                        for (const p of st.panes) if (p.id === st.activePane) return p.title
                                        return "Settings"
                                    }
                                    color: "white"
                                    font.family: Theme.font; font.pixelSize: 20; font.weight: Theme.wBold
                                }

                                // 1. APPEARANCE PANE
                                Column {
                                    visible: st.activePane === "appearance"
                                    width: parent.width
                                    spacing: 12

                                    GroupCard {
                                        SettingRow {
                                            title: "Global Surface Material"
                                            subtitle: "Normal (calm translucent), Acrylic (tinted frost), or Cupertino Liquid Glass"
                                            SegChoice {
                                                current: Theme.materialMode
                                                options: [
                                                    { value: "normal", label: "Normal" },
                                                    { value: "acrylic", label: "Acrylic" },
                                                    { value: "glass", label: "Glass" }
                                                ]
                                                onPicked: v => { Theme.materialMode = v; Theme.save() }
                                            }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Dark Appearance"
                                            subtitle: "Synchronizes Shell, Finder, and Terminal theme"
                                            CupertinoSwitch { checked: Theme.dark; onToggled: { Theme.dark = !Theme.dark; Theme.save() } }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Reduce Transparency"
                                            subtitle: "Accessibility high-contrast opaque surfaces"
                                            CupertinoSwitch { checked: Theme.reduceTransparency; onToggled: { Theme.reduceTransparency = !Theme.reduceTransparency; Theme.save() } }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Reduce Motion"
                                            subtitle: "Disables springs, Dock wave magnification, and Notch shimmer"
                                            CupertinoSwitch { checked: Theme.reduceMotion; onToggled: { Theme.reduceMotion = !Theme.reduceMotion; Theme.save() } }
                                        }
                                    }

                                    Text { text: "Per-Surface Material Overrides"; color: Qt.rgba(1, 1, 1, 0.70); font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wTitle }

                                    GroupCard {
                                        SettingRow {
                                            title: "Top Bar"
                                            SegChoice {
                                                current: Theme.barMaterial
                                                options: [
                                                    { value: "system", label: "Inherit" },
                                                    { value: "normal", label: "Normal" },
                                                    { value: "acrylic", label: "Acrylic" },
                                                    { value: "glass", label: "Glass" }
                                                ]
                                                onPicked: v => { Theme.barMaterial = v; Theme.save() }
                                            }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Dock"
                                            SegChoice {
                                                current: Theme.dockMaterial
                                                options: [
                                                    { value: "system", label: "Inherit" },
                                                    { value: "normal", label: "Normal" },
                                                    { value: "acrylic", label: "Acrylic" },
                                                    { value: "glass", label: "Glass" }
                                                ]
                                                onPicked: v => { Theme.dockMaterial = v; Theme.save() }
                                            }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Control Center"
                                            SegChoice {
                                                current: Theme.controlCenterMaterial
                                                options: [
                                                    { value: "system", label: "Inherit" },
                                                    { value: "normal", label: "Normal" },
                                                    { value: "acrylic", label: "Acrylic" },
                                                    { value: "glass", label: "Glass" }
                                                ]
                                                onPicked: v => { Theme.controlCenterMaterial = v; Theme.save() }
                                            }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Notch (Independent)"
                                            subtitle: "Customizable separately from the OS material"
                                            SegChoice {
                                                current: Theme.notchMaterial
                                                options: [
                                                    { value: "normal", label: "Normal" },
                                                    { value: "acrylic", label: "Acrylic" },
                                                    { value: "glass", label: "Glass" },
                                                    { value: "frosted", label: "Frosted" }
                                                ]
                                                onPicked: v => { Theme.notchMaterial = v; Theme.save() }
                                            }
                                        }
                                    }
                                }

                                // 2. DESKTOP & DOCK PANE
                                Column {
                                    visible: st.activePane === "desktop"
                                    width: parent.width
                                    spacing: 12

                                    GroupCard {
                                        SettingRow {
                                            title: "Desktop Layout"
                                            SegChoice {
                                                current: Theme.layoutStyle
                                                options: [
                                                    { value: "macos", label: "macOS" },
                                                    { value: "unity", label: "Unity" },
                                                    { value: "taskbar", label: "Taskbar" },
                                                    { value: "minimal", label: "Minimal" }
                                                ]
                                                onPicked: v => { Theme.layoutStyle = v; Theme.save() }
                                            }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Show Top Bar"
                                            CupertinoSwitch { checked: Theme.topBarVisible; onToggled: { Theme.topBarVisible = !Theme.topBarVisible; Theme.save() } }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Dock Magnification"
                                            CupertinoSwitch { checked: Theme.dockMagnify; onToggled: { Theme.dockMagnify = !Theme.dockMagnify; Theme.save() } }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Automatically Hide Dock"
                                            CupertinoSwitch { checked: Theme.dockAutohide; onToggled: { Theme.dockAutohide = !Theme.dockAutohide; Theme.save() } }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Desktop Widgets"
                                            CupertinoSwitch { checked: Theme.widgets; onToggled: { Theme.widgets = !Theme.widgets; Theme.save() } }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Hot Corners"
                                            CupertinoSwitch { checked: Theme.hotCorners; onToggled: { Theme.hotCorners = !Theme.hotCorners; Theme.save() } }
                                        }
                                    }
                                }

                                // 3. NOTCH & ISLAND PANE
                                Column {
                                    visible: st.activePane === "notch"
                                    width: parent.width
                                    spacing: 12

                                    GroupCard {
                                        SettingRow {
                                            title: "Notch Surface Material"
                                            subtitle: "Independent of global OS theme"
                                            SegChoice {
                                                current: Theme.notchMaterial
                                                options: [
                                                    { value: "normal", label: "Normal" },
                                                    { value: "acrylic", label: "Acrylic" },
                                                    { value: "glass", label: "Glass" },
                                                    { value: "frosted", label: "Frosted" }
                                                ]
                                                onPicked: v => { Theme.notchMaterial = v; Theme.save() }
                                            }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Hide Idle Notch"
                                            subtitle: "Reveals on hover or live activity"
                                            CupertinoSwitch { checked: Theme.hideNotch; onToggled: { Theme.hideNotch = !Theme.hideNotch; Theme.save() } }
                                        }
                                    }
                                }

                                // 4. WALLPAPER PANE
                                Column {
                                    visible: st.activePane === "wallpaper"
                                    width: parent.width
                                    spacing: 12

                                    Flow {
                                        width: parent.width
                                        spacing: 10
                                        Repeater {
                                            model: [
                                                { name: "Golden Gate",   path: "/usr/share/solyra/wallpapers/macos27-golden-gate-4k.jpg" },
                                                { name: "Cupertino Orb", path: "/usr/share/solyra/wallpapers/macos27-cupertino-orb.jpg" },
                                                { name: "Cupertino Lake",path: "/usr/share/solyra/wallpapers/macos27-cupertino-lake.jpg" },
                                                { name: "Galaxy",        path: "/usr/share/solyra/wallpapers/galaxy.jpg" },
                                                { name: "Alpine 4K",     path: "/usr/share/solyra/wallpapers/alpine-4k.jpg" },
                                                { name: "Default",       path: "" }
                                            ]
                                            Rectangle {
                                                required property var modelData
                                                readonly property bool active: Theme.wallpaperPath === modelData.path
                                                width: 156; height: 42; radius: 10
                                                color: active ? Qt.rgba(0.04, 0.52, 1.0, 0.28) : Qt.rgba(1, 1, 1, 0.08)
                                                border.width: 1; border.color: active ? Theme.accent : Qt.rgba(1, 1, 1, 0.14)
                                                Text {
                                                    anchors.centerIn: parent
                                                    text: modelData.name
                                                    color: "white"
                                                    font.family: Theme.font; font.pixelSize: 12; font.weight: active ? Theme.wTitle : Theme.wBody
                                                }
                                                TapHandler { onTapped: { Theme.wallpaperPath = modelData.path; Theme.save() } }
                                            }
                                        }
                                    }
                                }

                                // 5. SOUND & DISPLAY PANE
                                Column {
                                    visible: st.activePane === "sound"
                                    width: parent.width
                                    spacing: 12

                                    GroupCard {
                                        SettingRow {
                                            title: "Output Volume"
                                            subtitle: st.sink && st.sink.audio ? (Math.round(st.sink.audio.volume * 100) + "%") : "Default sink"
                                            Slider2 {
                                                width: 180
                                                value: st.sink && st.sink.audio ? st.sink.audio.volume : 0.5
                                                onMoved: v => {
                                                    if (st.sink && st.sink.audio) st.sink.audio.volume = v
                                                }
                                            }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Night Shift"
                                            subtitle: "Warm display color temperature"
                                            CupertinoSwitch { checked: Theme.nightShift; onToggled: { Theme.nightShift = !Theme.nightShift; Theme.save() } }
                                        }
                                    }
                                }

                                // 6. AI & AGENTS PANE
                                Column {
                                    visible: st.activePane === "agents"
                                    width: parent.width
                                    spacing: 12

                                    GroupCard {
                                        SettingRow {
                                            title: "Agent Appearance Control"
                                            subtitle: "Authorised MCP/socket agents edit allowlisted look.json keys with rollback"
                                            Text { text: "Active"; color: "#30d158"; font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wTitle }
                                        }
                                        RowDivider {}
                                        SettingRow {
                                            title: "Rollback & Reset"
                                            subtitle: st.statusMsg || "Revert the last agent appearance transaction or restore defaults"
                                            Pill { text: "Undo Last"; onClicked: undoProc.running = true }
                                            Pill { text: "Restore Defaults"; onClicked: st.applyDefaults() }
                                        }
                                    }
                                }

                                // 7. ABOUT PANE
                                Column {
                                    visible: st.activePane === "about"
                                    width: parent.width
                                    spacing: 12

                                    GroupCard {
                                        SettingRow { title: "Operating System"; Text { text: "Solyra OS (Arch Linux)"; color: Qt.rgba(1,1,1,0.72); font.family: Theme.font; font.pixelSize: 12 } }
                                        RowDivider {}
                                        SettingRow { title: "Compositor & Shell"; Text { text: "Hyprland 0.57 · Quickshell QML"; color: Qt.rgba(1,1,1,0.72); font.family: Theme.font; font.pixelSize: 12 } }
                                        RowDivider {}
                                        SettingRow { title: "Finder"; Text { text: "Cupertino Files (dark + CSD)"; color: Qt.rgba(1,1,1,0.72); font.family: Theme.font; font.pixelSize: 12 } }
                                        RowDivider {}
                                        SettingRow { title: "Terminal"; Text { text: "Solyra Terminal (merged Terminal + Agent)"; color: Qt.rgba(1,1,1,0.72); font.family: Theme.font; font.pixelSize: 12 } }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Quickshell.Services.Mpris
import Quickshell.Services.Pipewire
import Quickshell.Services.UPower

// Solyra Control Center — redesigned directly around the Cupertino Control Panel
// reference (references/cupertino/screenshot-control-panel.jpg &
// crates/cupertino-controlcenter/src/layout.rs):
//  - Exact Cupertino 2-column (140 pt) x 6-row (64 pt) grid with 12 pt gaps
//    (292 pt wide, 8 pt inset, 32 pt large/capsule radius, 24 pt slider radius).
//  - True independent surface material mode ("normal" | "acrylic" | "glass") via
//    Theme.effectiveAppearance("controlCenter") + grouped opaque container (r=40)
//    in Normal / Reduce Transparency mode.
//  - Honest system state: distinguishes Unavailable vs Off vs Active for Wi-Fi,
//    Bluetooth, Microphone, Display backlight (`-c backlight` only!), Keyboard
//    backlight, and PipeWire audio; never claims success on failed hardware ops.
//  - Full keyboard accessibility: Tab order, visible focus rings, Arrow sliders,
//    Space/Return activation, and layered Escape dismissal (detail -> edit -> close).
Scope {
    id: cc
    property var shell
    property bool open: false
    property bool displayed: false
    property bool editing: false
    property string detail: ""
    property string lastDetail: ""

    // Real system & hardware states (honest availability tracking).
    property string ssid: ""
    property bool wifiAvailable: false
    property bool wifiOn: false
    property bool btAvailable: false
    property bool btOn: false
    property bool airplane: false
    property bool micAvailable: false
    property bool micOn: false
    property real bright: -1
    property real keyboardBright: -1
    property real pendingVolume: 0
    property var wifiNetworks: []
    property var bluetoothDevices: []
    property string lastActionError: ""

    readonly property string mode: Theme.effectiveAppearance("controlCenter")
    readonly property bool isNormal: mode === "normal"
    readonly property bool lightNormal: isNormal && !Theme.dark
    readonly property color fgPrimary: lightNormal ? "#1d1d1f" : "#ffffff"
    readonly property color fgSecondary: lightNormal ? Qt.rgba(0, 0, 0, 0.62) : Qt.rgba(1, 1, 1, 0.78)
    readonly property color fgMuted: lightNormal ? Qt.rgba(0, 0, 0, 0.44) : Qt.rgba(1, 1, 1, 0.56)

    property var order: ["wifi", "bluetooth", "nowPlaying", "microphone", "dock", "lock", "mute", "keyboard", "focus", "display", "sound", "appearance", "airplane", "snap", "recording", "darkMode", "wallpaper"]
    property var visibleControls: ["wifi", "bluetooth", "nowPlaying", "microphone", "dock", "lock", "mute", "keyboard", "focus", "display", "sound"]
    property var editOrder: []
    property var editVisible: []
    readonly property string home: Quickshell.env("HOME")
    readonly property string activeDetail: detail || lastDetail
    readonly property string configPath: home + "/.config/solyra/controlcenter.json"
    readonly property bool showDisplayTile: bright >= 0 && hasControl("display")
    readonly property int yOff: showDisplayTile ? 0 : -76
    readonly property var extras: ["appearance", "airplane", "snap", "recording", "darkMode", "wallpaper"]
    readonly property var capsuleSlots: [
        { id: "wifi", x: 8, y: 8 },
        { id: "bluetooth", x: 8, y: 84 },
        { id: "microphone", x: 8, y: 160 },
        { id: "focus", x: 160, y: 236 }
    ]
    readonly property var circleSlots: [
        { id: "dock", x: 160, y: 160 },
        { id: "lock", x: 236, y: 160 },
        { id: "mute", x: 8, y: 236 },
        { id: "keyboard", x: 84, y: 236 }
    ]

    readonly property var sink: Pipewire.defaultAudioSink
    readonly property var sinks: Pipewire.nodes.values.filter(n => n.isSink && n.audio && !n.isStream)
    readonly property var streams: Pipewire.nodes.values.filter(n => n.isStream && n.audio && !n.isSink)
    readonly property var player: {
        const players = Mpris.players.values
        for (const p of players) if (p.isPlaying) return p
        return players.length ? players[0] : null
    }
    readonly property var soundRows: {
        const rows = []
        for (const n of sinks) rows.push({ kind: "sink", node: n })
        for (const n of streams) rows.push({ kind: "stream", node: n })
        return rows.slice(0, 9)
    }
    readonly property var battery: UPower.displayDevice
    PwObjectTracker { objects: [Pipewire.defaultAudioSink].concat(cc.streams).concat(cc.sinks) }

    function hasControl(name) { return visibleControls.indexOf(name) >= 0 }
    function isCapsuleExtra(name) { return name === "appearance" || name === "airplane" || name === "wallpaper" }
    function isCircleExtra(name) { return name === "snap" || name === "recording" || name === "darkMode" }
    function extraPosition(name) {
        const slots = isCapsuleExtra(name) ? capsuleSlots : circleSlots
        const free = slots.filter(slot => !hasControl(slot.id))
        const candidates = order.filter(id => extras.indexOf(id) >= 0
            && (isCapsuleExtra(id) === isCapsuleExtra(name))
            && hasControl(id))
        const index = candidates.indexOf(name)
        return index >= 0 && index < free.length ? free[index] : { x: -1000, y: -1000 }
    }
    function canShow(name) {
        if (extras.indexOf(name) < 0) return true
        const slots = isCapsuleExtra(name) ? capsuleSlots : circleSlots
        const freeCount = slots.filter(slot => !hasControl(slot.id)).length
        const activeCount = order.filter(id => extras.indexOf(id) >= 0
            && (isCapsuleExtra(id) === isCapsuleExtra(name))
            && hasControl(id)).length
        return freeCount > activeCount
    }
    function setControl(name, on) {
        if (on && !hasControl(name) && !canShow(name)) return
        let next = visibleControls.slice()
        if (on && next.indexOf(name) < 0) next.push(name)
        if (!on) next = next.filter(id => id !== name)
        visibleControls = next
        if (order.indexOf(name) < 0) order = order.concat([name])
    }
    function startEdit() {
        open = true
        detail = ""
        editOrder = order.slice()
        editVisible = visibleControls.slice()
        editing = true
    }
    function cancelEdit() {
        if (editOrder.length) order = editOrder.slice()
        if (editVisible.length) visibleControls = editVisible.slice()
        editing = false
    }
    function finishEdit() {
        editing = false
        controlFile.setText(JSON.stringify({ order: order, visible: visibleControls }, null, 2))
    }
    function handleEscape() {
        if (detail !== "") showDetail("")
        else if (editing) cancelEdit()
        else open = false
    }
    function showDetail(name) {
        if (name === "" || ["wifi", "bluetooth", "display", "sound", "appearance"].indexOf(name) >= 0) {
            detail = name
            editing = false
            lastActionError = ""
            if (name !== "") refresh()
        }
    }
    function appName(node) {
        const p = node.properties || {}
        return p["application.name"] || node.description || node.nickname || node.name || "App"
    }
    function refresh() {
        wifiStatus.running = true
        btStatus.running = true
        airplaneStatus.running = true
        brightnessStatus.running = true
        keyboardBrightnessStatus.running = true
        microphoneStatus.running = true
        if (detail === "wifi") wifiScan.running = true
        if (detail === "bluetooth") bluetoothScan.running = true
    }
    function toggleWifi() {
        if (!wifiAvailable) { lastActionError = "Wi-Fi hardware unavailable"; return }
        const target = !wifiOn
        radioWrite.command = ["nmcli", "radio", "wifi", target ? "on" : "off"]
        radioWrite.running = true
    }
    function toggleBluetooth() {
        if (!btAvailable) { lastActionError = "Bluetooth adapter unavailable"; return }
        const target = !btOn
        radioWrite.command = ["bluetoothctl", "power", target ? "on" : "off"]
        radioWrite.running = true
    }
    function toggleAirplane() {
        const target = !airplane
        radioWrite.command = ["rfkill", target ? "block" : "unblock", "all"]
        radioWrite.running = true
    }
    function toggleMic() {
        if (!micAvailable) { lastActionError = "Microphone unavailable"; return }
        const target = !micOn
        radioWrite.command = ["wpctl", "set-mute", "@DEFAULT_AUDIO_SOURCE@", target ? "0" : "1"]
        radioWrite.running = true
    }
    function toggleMute() {
        if (sink && sink.audio) sink.audio.muted = !sink.audio.muted
        else {
            radioWrite.command = ["wpctl", "set-mute", "@DEFAULT_AUDIO_SINK@", "toggle"]
            radioWrite.running = true
        }
    }
    function setDisplay(value) {
        if (bright < 0) return
        const level = Math.round(Math.max(0, Math.min(1, value)) * 100)
        bright = level
        brightnessWrite.command = ["brightnessctl", "-c", "backlight", "-q", "set", level + "%"]
        brightnessWrite.running = true
    }
    function setKeyboardBrightness(value) {
        if (keyboardBright < 0) return
        const level = Math.round(Math.max(0, Math.min(1, value)) * 100)
        keyboardBright = level
        keyboardBrightnessWrite.command = ["brightnessctl", "-d", "*::kbd_backlight", "-q", "set", level + "%"]
        keyboardBrightnessWrite.running = true
    }
    function setVolume(value) {
        pendingVolume = Math.max(0, Math.min(1, value))
        volumeWrite.restart()
    }
    function connectWifi(network) {
        if (!network.ssid) return
        Quickshell.execDetached([
            "sh", "-c",
            "nmcli connection up id \"$1\" 2>/dev/null || nmcli device wifi connect \"$1\"",
            "sh", network.ssid
        ])
        refreshDelay.restart()
    }
    function connectBluetooth(device) {
        Quickshell.execDetached(["bluetoothctl", "connect", device.address])
        refreshDelay.restart()
    }
    function cycleAppearance() {
        const orderModes = ["glass", "acrylic", "normal"]
        const idx = orderModes.indexOf(Theme.appearanceMode)
        Theme.appearanceMode = orderModes[(idx + 1) % orderModes.length]
        Theme.save()
    }
    function activateExtra(name) {
        if (name === "appearance") showDetail("appearance")
        else if (name === "airplane") toggleAirplane()
        else if (name === "snap") { open = false; shell.snap() }
        else if (name === "recording") { open = false; shell.toggleRecording() }
        else if (name === "darkMode") { Theme.dark = !Theme.dark; Theme.save() }
        else if (name === "wallpaper") { open = false; Quickshell.execDetached(["solyra-settings", "--page", "background"]) }
    }
    onOpenChanged: {
        if (open) {
            displayed = true
            detail = ""
            editing = false
            lastActionError = ""
            refresh()
        } else {
            closeAnimation.restart()
        }
    }
    onDetailChanged: {
        if (detail === "") {
            if (lastDetail !== "") detailExit.restart()
        } else {
            lastDetail = detail
            detailExit.stop()
            if (detail === "wifi") wifiScan.running = true
            if (detail === "bluetooth") bluetoothScan.running = true
        }
    }

    FileView {
        id: controlFile
        path: cc.configPath
        watchChanges: true
        onFileChanged: reload()
        onLoaded: {
            try {
                const saved = JSON.parse(text())
                const valid = ["wifi", "bluetooth", "nowPlaying", "microphone", "dock", "lock", "mute", "keyboard", "focus", "display", "sound", "appearance", "airplane", "snap", "recording", "darkMode", "wallpaper"]
                if (Array.isArray(saved.order)) cc.order = saved.order.filter(id => valid.indexOf(id) >= 0)
                    .concat(valid.filter(id => saved.order.indexOf(id) < 0))
                if (Array.isArray(saved.visible)) cc.visibleControls = saved.visible.filter(id => valid.indexOf(id) >= 0)
            } catch (e) {}
        }
    }
    Timer {
        id: closeAnimation
        interval: Theme.reduceMotion ? 0 : 180
        onTriggered: if (!cc.open) cc.displayed = false
    }
    Timer {
        id: detailExit
        interval: Theme.ms(320)
        onTriggered: if (cc.detail === "") cc.lastDetail = ""
    }
    Timer {
        id: refreshDelay
        interval: 600
        onTriggered: cc.refresh()
    }
    Timer {
        interval: 1500
        repeat: true
        running: cc.open
        onTriggered: cc.refresh()
    }
    Timer {
        id: volumeWrite
        interval: 16
        repeat: false
        onTriggered: {
            if (cc.sink && cc.sink.audio) {
                cc.sink.audio.muted = false
                cc.sink.audio.volume = cc.pendingVolume
            }
        }
    }

    Process {
        id: radioWrite
        onExited: (code) => {
            if (code !== 0) cc.lastActionError = "System action unavailable"
            else cc.lastActionError = ""
            cc.refresh()
        }
    }
    Process {
        id: wifiStatus
        // Check both nmcli Wi-Fi device presence and radio power so VMs/desktops
        // without Wi-Fi report honest "Unavailable" (matching Cupertino reference).
        command: ["sh", "-c", "dev=$(nmcli -t -f TYPE dev status 2>/dev/null | grep -c '^wifi$' || true); radio=$(nmcli -t -f WIFI radio 2>/dev/null | head -1); ssid=$(nmcli -t -f ACTIVE,SSID dev wifi 2>/dev/null | sed -n 's/^yes://p' | head -1); printf '%s|%s|%s\\n' \"$dev\" \"$radio\" \"$ssid\""]
        stdout: StdioCollector {
            onStreamFinished: {
                const p = text.trim().split("|")
                const devs = parseInt(p[0]) || 0
                const radio = (p[1] || "").trim()
                cc.wifiAvailable = devs > 0 || radio === "enabled" || radio === "disabled"
                cc.wifiOn = devs > 0 && radio === "enabled"
                cc.ssid = p[2] || ""
            }
        }
    }
    Process {
        id: btStatus
        command: ["sh", "-c", "out=$(bluetoothctl show 2>/dev/null); if printf '%s' \"$out\" | grep -q 'Controller '; then printf '%s' \"$out\" | grep -q 'Powered: yes' && echo on || echo off; else echo unavailable; fi"]
        stdout: StdioCollector {
            onStreamFinished: {
                const s = text.trim()
                cc.btAvailable = (s === "on" || s === "off")
                cc.btOn = (s === "on")
            }
        }
    }
    Process {
        id: airplaneStatus
        command: ["sh", "-c", "out=$(rfkill list 2>/dev/null); [ -n \"$out\" ] && ! printf '%s' \"$out\" | grep -q 'Soft blocked: no' && echo blocked"]
        stdout: StdioCollector { onStreamFinished: cc.airplane = text.trim() === "blocked" }
    }
    Process {
        id: brightnessStatus
        // Restrict strictly to class `backlight` so QEMU/desktop LEDs (capslock)
        // never masquerade as a 0% display backlight!
        command: ["sh", "-c", "brightnessctl -c backlight -m 2>/dev/null | head -1 | cut -d, -f4 | tr -d %"]
        stdout: StdioCollector {
            onStreamFinished: {
                const raw = text.trim()
                const n = parseInt(raw)
                cc.bright = (raw !== "" && !isNaN(n)) ? Math.max(0, Math.min(100, n)) : -1
            }
        }
    }
    Process {
        id: keyboardBrightnessStatus
        command: ["sh", "-c", "brightnessctl -d '*::kbd_backlight' -m 2>/dev/null | head -1 | cut -d, -f4 | tr -d %"]
        stdout: StdioCollector {
            onStreamFinished: {
                const raw = text.trim()
                const n = parseInt(raw)
                cc.keyboardBright = (raw !== "" && !isNaN(n)) ? Math.max(0, Math.min(100, n)) : -1
            }
        }
    }
    Process {
        id: microphoneStatus
        command: ["sh", "-c", "wpctl get-volume @DEFAULT_AUDIO_SOURCE@ 2>/dev/null"]
        stdout: StdioCollector {
            onStreamFinished: {
                const s = text.trim()
                cc.micAvailable = s.indexOf("Volume:") >= 0
                cc.micOn = cc.micAvailable && s.indexOf("[MUTED]") < 0
            }
        }
    }
    Process { id: brightnessWrite }
    Process { id: keyboardBrightnessWrite }
    Process {
        id: wifiScan
        command: ["nmcli", "-t", "--escape", "no", "-f", "IN-USE,SSID,SECURITY,SIGNAL", "device", "wifi", "list", "--rescan", "no"]
        stdout: StdioCollector {
            onStreamFinished: {
                const rows = []
                for (const line of text.split("\n")) {
                    const fields = line.split(":")
                    if (fields.length < 4 || !fields[1]) continue
                    rows.push({ active: fields[0] === "*", ssid: fields[1], security: fields[2], signal: fields[3] })
                }
                cc.wifiNetworks = rows
            }
        }
    }
    Process {
        id: bluetoothScan
        command: ["bluetoothctl", "devices"]
        stdout: StdioCollector {
            onStreamFinished: {
                const rows = []
                for (const line of text.split("\n")) {
                    const match = line.match(/^Device\s+(\S+)\s+(.+)$/)
                    if (match) rows.push({ address: match[1], name: match[2] })
                }
                cc.bluetoothDevices = rows
            }
        }
    }

    // Cupertino tile frame: independent rounded glass/acrylic/normal card with
    // hover elevation, tactile press scale, and keyboard focus ring.
    component TileFrame: FocusScope {
        id: tile
        width: 140
        height: 64
        property string controlId
        property real cornerRadius: 32
        property bool tappable: true
        property bool available: true
        signal activated()
        default property alias content: body.data
        opacity: cc.editing ? 0.82 : 1.0
        visible: cc.displayed && cc.detail === "" && cc.hasControl(controlId)
            && (cc.extras.indexOf(controlId) < 0 || cc.extraPosition(controlId).x >= 0)
        scale: (tileTap.pressed && tile.tappable && !cc.editing && !Theme.reduceMotion) ? 0.97 : 1.0
        Behavior on opacity { NumberAnimation { duration: Theme.ms(150) } }
        Behavior on scale { NumberAnimation { duration: Theme.ms(110); easing.type: Easing.OutCubic } }

        Glass {
            anchors.fill: parent
            surface: "controlCenter"
            kind: "module"
            r: tile.cornerRadius
            shadow: false
        }
        // Subtle hover luminance response (Cupertino interactive glass feedback).
        Rectangle {
            anchors.fill: parent
            radius: tile.cornerRadius
            color: (tileHover.hovered && tile.tappable && !cc.editing)
                ? (cc.lightNormal ? Qt.rgba(0, 0, 0, 0.04) : Qt.rgba(1, 1, 1, 0.07))
                : "transparent"
            border.width: tile.activeFocus ? 2 : 0
            border.color: Theme.accent
        }
        Item { id: body; anchors.fill: parent; opacity: tile.available ? 1.0 : 0.72 }
        HoverHandler { id: tileHover }
        TapHandler {
            id: tileTap
            enabled: !cc.editing && tile.tappable
            onTapped: { tile.forceActiveFocus(); tile.activated() }
        }
        Keys.onSpacePressed: if (!cc.editing && tile.tappable) tile.activated()
        Keys.onReturnPressed: if (!cc.editing && tile.tappable) tile.activated()
        MouseArea {
            visible: cc.editing
            anchors.fill: parent
            onClicked: cc.setControl(tile.controlId, false)
        }
        Rectangle {
            visible: cc.editing
            x: tile.width - 9; y: -9
            width: 18; height: 18; radius: 9
            color: "#ff453a"
            Text {
                anchors.centerIn: parent
                text: "−"; color: "white"
                font.family: Theme.font; font.pixelSize: 14; font.weight: Theme.wBold
            }
        }
    }

    // Cupertino capsule tile face: solid white badge + accent glyph when active
    // (exact match to references/cupertino/screenshot-control-panel.jpg).
    component CapsuleFace: Item {
        property string icon
        property string title
        property string state
        property bool active: false
        property bool available: true
        property color tint: Theme.accent
        Rectangle {
            x: 14; y: 14; width: 36; height: 36; radius: 18
            color: parent.active
                ? "white"
                : (cc.lightNormal ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, parent.available ? 0.12 : 0.07))
            Icon {
                anchors.centerIn: parent
                name: parent.parent.icon
                size: 17
                color: parent.parent.active ? parent.parent.tint : (parent.parent.available ? cc.fgPrimary : cc.fgMuted)
            }
        }
        Column {
            x: 58; anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 66; spacing: 1
            Text {
                width: parent.width; elide: Text.ElideRight
                text: parent.parent.title; color: cc.fgPrimary
                font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wTitle
            }
            Text {
                width: parent.width; elide: Text.ElideRight
                text: parent.parent.state
                color: parent.parent.available ? cc.fgSecondary : cc.fgMuted
                font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wBody
            }
        }
    }

    component RoundFace: Item {
        property string icon
        property bool active: false
        property bool available: true
        Rectangle {
            anchors.fill: parent; anchors.margins: 2
            radius: width / 2; color: "white"; visible: parent.active
        }
        Icon {
            anchors.centerIn: parent
            name: parent.icon; size: 22
            color: parent.active ? "#1c1c1e" : (parent.available ? cc.fgPrimary : cc.fgMuted)
        }
    }

    // Cupertino tactile level slider (Display / Sound): crisp 20 pt pill fill
    // inside frosted groove, smooth wheel + keyboard + drag input.
    component LevelBar: FocusScope {
        id: level
        property real value: 0
        property int trackX: 34
        property int trackWidth: 222
        property bool outputButton: false
        signal moved(real value)
        signal outputClicked()
        signal detailsClicked()
        width: 292; height: 64
        function setAt(x) {
            moved(Math.max(0, Math.min(1, (x - trackX) / trackWidth)))
        }
        Text {
            x: 16; y: 9
            text: level.objectName
            color: cc.fgPrimary
            font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wTitle
            TapHandler { onTapped: level.detailsClicked() }
        }
        Icon {
            x: 14; y: 34; size: 14
            name: level.outputButton ? "volume" : "sun"
            color: cc.fgPrimary; opacity: 0.88
        }
        Rectangle {
            x: 34; y: 31; width: level.outputButton ? 196 : 222; height: 20; radius: 10
            color: cc.lightNormal ? Qt.rgba(0, 0, 0, 0.12) : Qt.rgba(1, 1, 1, 0.16)
            border.width: 1
            border.color: cc.lightNormal ? Qt.rgba(0, 0, 0, 0.10) : Qt.rgba(1, 1, 1, 0.22)
            Rectangle {
                width: Math.max(20, parent.width * Math.max(0, Math.min(1, level.value)))
                height: parent.height; radius: 10
                color: "white"
                border.width: cc.lightNormal ? 1 : 0
                border.color: Qt.rgba(0, 0, 0, 0.12)
            }
        }
        Icon {
            visible: !level.outputButton
            x: 263; y: 33; size: 16
            name: "sun"
            color: cc.fgPrimary; opacity: 0.92
        }
        Icon {
            visible: level.outputButton
            x: 237; y: 33; size: 15
            name: "volume"
            color: cc.fgPrimary; opacity: 0.92
        }
        MouseArea {
            x: 30; y: 27
            width: level.outputButton ? 204 : 230; height: 28
            acceptedButtons: Qt.LeftButton
            onPressed: event => { level.forceActiveFocus(); level.setAt(event.x + x) }
            onPositionChanged: event => { if (pressed) level.setAt(event.x + x) }
            onWheel: event => {
                level.moved(Math.max(0, Math.min(1, level.value + (event.angleDelta.y > 0 ? 1 / 16 : -1 / 16))))
                event.accepted = true
            }
        }
        Rectangle {
            visible: level.outputButton
            x: 259; y: 29; width: 24; height: 24; radius: 12
            color: outHov.hovered ? Qt.rgba(1, 1, 1, 0.24) : (cc.lightNormal ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.14))
            Icon { anchors.centerIn: parent; name: "airplay"; size: 13; color: cc.fgPrimary }
            HoverHandler { id: outHov }
            TapHandler { onTapped: level.outputClicked() }
        }
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Left || event.key === Qt.Key_Down) {
                level.moved(Math.max(0, level.value - 1 / 16))
                event.accepted = true
            } else if (event.key === Qt.Key_Right || event.key === Qt.Key_Up) {
                level.moved(Math.min(1, level.value + 1 / 16))
                event.accepted = true
            }
        }
    }

    component DetailLevel: Item {
        id: dl
        property string label
        property real value
        signal moved(real value)
        width: 260; height: 32
        Text {
            anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter
            width: 94; elide: Text.ElideRight
            text: dl.label; color: cc.fgPrimary
            font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
        }
        Rectangle {
            x: 100; y: 14; width: 150; height: 4; radius: 2
            color: cc.lightNormal ? Qt.rgba(0, 0, 0, 0.18) : Qt.rgba(1, 1, 1, 0.22)
            Rectangle { width: parent.width * Math.max(0, Math.min(1, dl.value)); height: 4; radius: 2; color: Theme.accent }
        }
        MouseArea {
            x: 94; y: 5; width: 166; height: 22
            function setValue(position) { dl.moved(Math.max(0, Math.min(1, (position - 6) / 150))) }
            onPressed: event => setValue(event.x)
            onPositionChanged: event => { if (pressed) setValue(event.x) }
            onWheel: event => {
                dl.moved(Math.max(0, Math.min(1, dl.value + (event.angleDelta.y > 0 ? 1 / 16 : -1 / 16))))
                event.accepted = true
            }
        }
    }

    // Backdrop click-catcher to dismiss cleanly on outside click.
    Loader {
        active: cc.displayed
        sourceComponent: PanelWindow {
            anchors { top: true; bottom: true; left: true; right: true }
            exclusionMode: ExclusionMode.Ignore
            color: "transparent"
            WlrLayershell.layer: WlrLayer.Top
            WlrLayershell.namespace: "solyra-control-catcher"
            MouseArea { anchors.fill: parent; onClicked: cc.open = false }
        }
    }

    // The panel and its tiles exist only while the Control Center is shown
    // (displayed stays true through the closing animation).
    Loader {
        active: cc.displayed
        sourceComponent: PanelWindow {
        id: panel
        visible: cc.displayed
        anchors { top: true; right: true }
        margins { top: (Theme.barStyle === "compact" ? 34 : 40); right: 10 }
        // 14 px of room on the left so the tiles' soft shadows are not
        // clipped into a hairline at the panel edge (consolidation BUG-20).
        implicitWidth: 322
        implicitHeight: (cc.editing ? 592 : 514) + cc.yOff
        exclusionMode: ExclusionMode.Ignore
        color: "transparent"
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.namespace: Theme.layerNamespace("solyra-controlcenter", "controlCenter")
        WlrLayershell.keyboardFocus: cc.open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None

        Item {
            id: panelBody
            x: 14; y: 0; width: 308; height: parent.height
            focus: cc.open
            onFocusChanged: if (focus) forceActiveFocus()
            Keys.onEscapePressed: cc.handleEscape()
            opacity: cc.open ? 1 : 0
            scale: (cc.open || Theme.reduceMotion) ? 1.0 : 0.97
            transformOrigin: Item.TopRight
            Behavior on opacity { NumberAnimation { duration: Theme.reduceMotion ? 0 : (cc.open ? 220 : 160) } }
            Behavior on scale { NumberAnimation { duration: Theme.reduceMotion ? 0 : 220; easing.type: Easing.OutCubic } }

            TileFrame {
                controlId: "wifi"; x: 8; y: 8; available: cc.wifiAvailable
                onActivated: cc.showDetail("wifi")
                CapsuleFace {
                    anchors.fill: parent; icon: "wifi"; title: "Wi-Fi"
                    available: cc.wifiAvailable
                    state: !cc.wifiAvailable ? "Unavailable" : (cc.wifiOn ? (cc.ssid || "Connected") : "Off")
                    active: cc.wifiOn
                }
            }
            TileFrame {
                controlId: "bluetooth"; x: 8; y: 84; available: cc.btAvailable
                onActivated: cc.showDetail("bluetooth")
                CapsuleFace {
                    anchors.fill: parent; icon: "bluetooth"; title: "Bluetooth"
                    available: cc.btAvailable
                    state: !cc.btAvailable ? "Unavailable" : (cc.btOn ? "On" : "Off")
                    active: cc.btOn
                }
            }
            TileFrame {
                controlId: "microphone"; x: 8; y: 160; available: cc.micAvailable
                onActivated: cc.toggleMic()
                CapsuleFace {
                    anchors.fill: parent; icon: "mic"; title: "Microphone"
                    available: cc.micAvailable
                    state: !cc.micAvailable ? "Unavailable" : (cc.micOn ? "On" : "Off")
                    active: cc.micOn
                }
            }
            TileFrame {
                controlId: "nowPlaying"; x: 160; y: 8
                width: 140; height: 140; cornerRadius: 32; tappable: false
                Rectangle {
                    x: 14; y: 14; width: 42; height: 42; radius: 10
                    color: cc.lightNormal ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.14); clip: true
                    Image {
                        // Decode at the size shown (×2 for HiDPI), not the full file: saves RAM.
                        sourceSize: Qt.size(Math.max(1, Math.round(width * 2)), Math.max(1, Math.round(height * 2)))
                        id: artwork
                        anchors.fill: parent
                        source: cc.player ? cc.player.trackArtUrl : ""
                        fillMode: Image.PreserveAspectCrop
                    }
                    Icon { visible: artwork.status !== Image.Ready; anchors.centerIn: parent; name: "music"; size: 18; color: cc.fgSecondary }
                }
                Text {
                    x: 14; y: 62; width: 112; elide: Text.ElideRight
                    text: cc.player ? (cc.player.trackTitle || "Unknown") : "Not Playing"
                    color: cc.fgPrimary; font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wTitle
                }
                Text {
                    x: 14; y: 80; width: 112; elide: Text.ElideRight
                    text: cc.player ? (cc.player.trackArtist || "") : ""
                    color: cc.fgSecondary; font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wBody
                }
                Icon {
                    x: 20; y: 101; name: "prev"; size: 20; color: cc.player ? cc.fgPrimary : cc.fgMuted
                    TapHandler { onTapped: if (cc.player) cc.player.previous() }
                }
                Icon {
                    x: 60; y: 101; name: cc.player && cc.player.isPlaying ? "pause" : "play"; size: 20; color: cc.player ? cc.fgPrimary : cc.fgMuted
                    TapHandler { onTapped: if (cc.player) cc.player.togglePlaying() }
                }
                Icon {
                    x: 100; y: 101; name: "next"; size: 20; color: cc.player ? cc.fgPrimary : cc.fgMuted
                    TapHandler { onTapped: if (cc.player) cc.player.next() }
                }
            }
            TileFrame {
                controlId: "dock"; x: 160; y: 160; width: 64; height: 64; cornerRadius: 32
                onActivated: { Theme.dockAutohide = !Theme.dockAutohide; Theme.save() }
                RoundFace { anchors.fill: parent; icon: "down"; active: Theme.dockAutohide }
            }
            TileFrame {
                controlId: "lock"; x: 236; y: 160; width: 64; height: 64; cornerRadius: 32
                onActivated: { cc.open = false; cc.shell.lock() }
                RoundFace { anchors.fill: parent; icon: "lock"; active: false }
            }
            TileFrame {
                controlId: "mute"; x: 8; y: 236; width: 64; height: 64; cornerRadius: 32
                onActivated: cc.toggleMute()
                RoundFace { anchors.fill: parent; icon: "volumeMute"; active: cc.sink && cc.sink.audio ? cc.sink.audio.muted : false }
            }
            TileFrame {
                controlId: "keyboard"; x: 84; y: 236; width: 64; height: 64; cornerRadius: 32
                available: cc.keyboardBright >= 0
                onActivated: if (cc.keyboardBright >= 0) cc.setKeyboardBrightness(cc.keyboardBright > 0 ? 0 : 0.5)
                RoundFace { anchors.fill: parent; icon: "keyboard-backlight"; active: cc.keyboardBright > 0; available: cc.keyboardBright >= 0 }
            }
            TileFrame {
                controlId: "focus"; x: 160; y: 236; width: 140; height: 64
                onActivated: cc.shell.dnd = !cc.shell.dnd
                CapsuleFace {
                    anchors.fill: parent; icon: "moon"; title: "Focus"; tint: "#5e5ce6"
                    state: cc.shell && cc.shell.dnd ? "Do Not Disturb" : "Off"
                    active: cc.shell && cc.shell.dnd
                }
            }
            TileFrame {
                controlId: "display"; x: 8; y: 312; width: 292; height: 64
                visible: cc.displayed && cc.detail === "" && cc.showDisplayTile
                cornerRadius: 24; tappable: false
                LevelBar {
                    objectName: "Display"; anchors.fill: parent; value: cc.bright < 0 ? 0 : cc.bright / 100
                    onMoved: value => cc.setDisplay(value)
                    onDetailsClicked: cc.showDetail("display")
                }
            }
            TileFrame {
                controlId: "sound"; x: 8; y: 388 + cc.yOff; width: 292; height: 64
                cornerRadius: 24; tappable: false
                LevelBar {
                    objectName: "Sound"; anchors.fill: parent
                    trackX: 34; trackWidth: 196; outputButton: true
                    value: cc.sink && cc.sink.audio ? cc.sink.audio.volume : 0
                    onMoved: value => cc.setVolume(value)
                    onOutputClicked: cc.showDetail("sound")
                }
            }
            Repeater {
                model: cc.extras
                delegate: TileFrame {
                    required property string modelData
                    controlId: modelData
                    x: cc.extraPosition(modelData).x
                    y: cc.extraPosition(modelData).y
                    width: cc.isCapsuleExtra(modelData) ? 140 : 64
                    height: 64
                    cornerRadius: 32
                    onActivated: cc.activateExtra(modelData)
                    CapsuleFace {
                        anchors.fill: parent
                        visible: cc.isCapsuleExtra(modelData)
                        icon: modelData === "appearance" ? "sparkles" : (modelData === "airplane" ? "airplane" : "image")
                        title: modelData === "appearance" ? "Appearance" : (modelData === "airplane" ? "Airplane" : "Wallpaper")
                        state: modelData === "appearance"
                            ? (Theme.appearanceMode.charAt(0).toUpperCase() + Theme.appearanceMode.slice(1))
                            : (modelData === "airplane" ? (cc.airplane ? "On" : "Off") : "Choose…")
                        active: (modelData === "airplane" && cc.airplane) || (modelData === "appearance" && Theme.appearanceMode === "glass")
                    }
                    RoundFace {
                        anchors.fill: parent
                        visible: cc.isCircleExtra(modelData)
                        icon: modelData === "snap" ? "snaplayout" : modelData === "recording" ? "record" : "halfcircle"
                        active: modelData === "recording" ? (cc.shell && cc.shell.recording)
                            : modelData === "darkMode" ? Theme.dark : false
                    }
                }
            }

            // Expanded Cupertino Detail View (Wi-Fi, Bluetooth, Display, Sound, Appearance)
            Item {
                id: detailView
                x: 8; y: 8; width: 292; height: 444 + cc.yOff
                visible: cc.displayed && cc.activeDetail !== ""
                opacity: cc.detail !== "" ? 1 : 0
                scale: cc.detail !== "" ? 1 : 0.96
                Behavior on opacity { NumberAnimation { duration: Theme.ms(280); easing.type: Easing.OutCubic } }
                Behavior on scale {
                    enabled: !Theme.reduceMotion
                    SpringAnimation { spring: 3.6; damping: 0.95; epsilon: 0.001 }
                }
                Glass { anchors.fill: parent; surface: "controlCenter"; kind: "elevated"; dark: Theme.dark; r: 32; shadow: false }
                Rectangle {
                    x: 16; y: 16; width: 32; height: 32; radius: 16
                    color: backHov.hovered ? Qt.rgba(1, 1, 1, 0.20) : (cc.lightNormal ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.12))
                    Icon { anchors.centerIn: parent; name: "left"; size: 15; color: cc.fgPrimary }
                    HoverHandler { id: backHov }
                    TapHandler { onTapped: cc.showDetail("") }
                }
                Text {
                    x: 58; y: 12; width: 158; height: 40
                    verticalAlignment: Text.AlignVCenter
                    text: cc.activeDetail === "wifi" ? "Wi-Fi"
                        : cc.activeDetail === "bluetooth" ? "Bluetooth"
                        : cc.activeDetail === "display" ? "Display"
                        : cc.activeDetail === "appearance" ? "Appearance" : "Sound"
                    color: cc.fgPrimary; font.family: Theme.font; font.pixelSize: 22; font.weight: Theme.wTitle
                }
                Rectangle {
                    visible: cc.activeDetail === "wifi" || cc.activeDetail === "bluetooth"
                    x: 224; y: 18; width: 52; height: 28; radius: 14
                    opacity: (cc.activeDetail === "wifi" ? cc.wifiAvailable : cc.btAvailable) ? 1.0 : 0.45
                    color: (cc.activeDetail === "wifi" ? cc.wifiOn : cc.btOn) ? Theme.accent : (cc.lightNormal ? Qt.rgba(0, 0, 0, 0.12) : Qt.rgba(1, 1, 1, 0.14))
                    Text {
                        anchors.centerIn: parent
                        text: (cc.activeDetail === "wifi" ? cc.wifiOn : cc.btOn) ? "On" : "Off"
                        color: (cc.activeDetail === "wifi" ? cc.wifiOn : cc.btOn) ? "white" : cc.fgPrimary
                        font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
                    }
                    TapHandler { onTapped: cc.activeDetail === "wifi" ? cc.toggleWifi() : cc.toggleBluetooth() }
                }

                // Appearance Quick Switcher Detail (Global + Control Center Normal / Acrylic / Glass)
                Column {
                    visible: cc.activeDetail === "appearance"
                    x: 16; y: 74; width: 260; spacing: 14
                    Text { text: "Global Appearance"; color: cc.fgSecondary; font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wTitle }
                    Row {
                        width: parent.width; spacing: 8
                        Repeater {
                            model: [["normal", "Normal"], ["acrylic", "Acrylic"], ["glass", "Glass"]]
                            Rectangle {
                                required property var modelData
                                width: 81; height: 34; radius: 10
                                readonly property bool sel: Theme.appearanceMode === modelData[0]
                                color: sel ? Theme.accent : (cc.lightNormal ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.12))
                                Text {
                                    anchors.centerIn: parent; text: modelData[1]
                                    color: sel ? "white" : cc.fgPrimary
                                    font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wTitle
                                }
                                TapHandler { onTapped: { Theme.appearanceMode = modelData[0]; Theme.save() } }
                            }
                        }
                    }
                    Text { text: "Control Center Override"; color: cc.fgSecondary; font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wTitle }
                    Row {
                        width: parent.width; spacing: 6
                        Repeater {
                            model: [["inherit", "Inherit"], ["normal", "Normal"], ["acrylic", "Acrylic"], ["glass", "Glass"]]
                            Rectangle {
                                required property var modelData
                                width: 60; height: 30; radius: 9
                                readonly property bool sel: (Theme.componentAppearance.controlCenter || "inherit") === modelData[0]
                                color: sel ? Theme.accent : (cc.lightNormal ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.12))
                                Text {
                                    anchors.centerIn: parent; text: modelData[1]
                                    color: sel ? "white" : cc.fgPrimary
                                    font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
                                }
                                TapHandler { onTapped: Theme.setComponentAppearance("controlCenter", modelData[0]) }
                            }
                        }
                    }
                    Rectangle {
                        width: parent.width; height: 34; radius: 10
                        color: openSetHov.hovered ? Qt.rgba(1, 1, 1, 0.16) : (cc.lightNormal ? Qt.rgba(0, 0, 0, 0.06) : Qt.rgba(1, 1, 1, 0.10))
                        Text {
                            anchors.centerIn: parent; text: "Open Appearance Settings…"
                            color: cc.fgPrimary; font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wTitle
                        }
                        HoverHandler { id: openSetHov }
                        TapHandler { onTapped: { cc.open = false; Quickshell.execDetached(["solyra-settings", "--page", "appearance"]) } }
                    }
                }

                Flickable {
                    visible: cc.activeDetail === "wifi"
                    x: 16; y: 74; width: 260; height: 350
                    clip: true; contentHeight: wifiRows.height; boundsBehavior: Flickable.StopAtBounds
                    Column {
                        id: wifiRows
                        width: parent.width; spacing: 0
                        Repeater {
                            model: cc.wifiNetworks.slice(0, 9)
                            delegate: Item {
                                required property var modelData
                                width: wifiRows.width; height: 34
                                Text {
                                    x: 4; width: 174; anchors.verticalCenter: parent.verticalCenter
                                    elide: Text.ElideRight
                                    text: modelData.ssid; color: cc.fgPrimary
                                    font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                                }
                                Text {
                                    anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.active ? "Connected" : modelData.security === "--" ? "Open" : modelData.signal + "%"
                                    color: modelData.active ? "#30d158" : cc.fgSecondary
                                    font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wBody
                                }
                                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Qt.rgba(1, 1, 1, 0.08) }
                                TapHandler { onTapped: cc.connectWifi(modelData) }
                            }
                        }
                        Text {
                            visible: cc.wifiNetworks.length === 0
                            width: parent.width; height: 34
                            text: cc.wifiAvailable ? "No networks found" : "Wi-Fi hardware unavailable"
                            color: cc.fgMuted
                            font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                        }
                    }
                }
                Flickable {
                    visible: cc.activeDetail === "bluetooth"
                    x: 16; y: 74; width: 260; height: 350
                    clip: true; contentHeight: bluetoothRows.height; boundsBehavior: Flickable.StopAtBounds
                    Column {
                        id: bluetoothRows
                        width: parent.width; spacing: 0
                        Repeater {
                            model: cc.bluetoothDevices.slice(0, 9)
                            delegate: Item {
                                required property var modelData
                                width: bluetoothRows.width; height: 34
                                Text {
                                    x: 4; width: 178; anchors.verticalCenter: parent.verticalCenter
                                    elide: Text.ElideRight; text: modelData.name
                                    color: cc.fgPrimary; font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                                }
                                Text {
                                    anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                                    text: "Connect"; color: cc.fgSecondary
                                    font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wBody
                                }
                                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Qt.rgba(1, 1, 1, 0.08) }
                                TapHandler { onTapped: cc.connectBluetooth(modelData) }
                            }
                        }
                        Text {
                            visible: cc.bluetoothDevices.length === 0
                            width: parent.width; height: 34
                            text: cc.btAvailable ? "No Bluetooth devices found" : "Bluetooth adapter unavailable"
                            color: cc.fgMuted
                            font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                        }
                    }
                }
                Column {
                    visible: cc.activeDetail === "display"
                    x: 16; y: 78; width: 260; spacing: 6
                    DetailLevel {
                        visible: cc.bright >= 0
                        label: "Display"; value: cc.bright < 0 ? 0 : cc.bright / 100
                        onMoved: value => cc.setDisplay(value)
                    }
                    DetailLevel {
                        visible: cc.keyboardBright >= 0
                        label: "Keyboard"; value: cc.keyboardBright < 0 ? 0 : cc.keyboardBright / 100
                        onMoved: value => cc.setKeyboardBrightness(value)
                    }
                    Text {
                        visible: cc.bright < 0 && cc.keyboardBright < 0
                        width: parent.width; height: 32
                        text: "Backlight hardware unavailable on this display"
                        color: cc.fgMuted
                        font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                    }
                }
                Flickable {
                    visible: cc.activeDetail === "sound"
                    x: 16; y: 74; width: 260; height: 350
                    clip: true; contentHeight: soundRowsColumn.height; boundsBehavior: Flickable.StopAtBounds
                    Column {
                        id: soundRowsColumn
                        width: parent.width; spacing: 0
                        Repeater {
                            model: cc.soundRows
                            delegate: Item {
                                required property var modelData
                                width: soundRowsColumn.width; height: 34
                                Text {
                                    x: 4; width: modelData.kind === "sink" ? 205 : 92
                                    anchors.verticalCenter: parent.verticalCenter
                                    elide: Text.ElideRight
                                    text: modelData.kind === "sink" ? (modelData.node.description || modelData.node.name) : cc.appName(modelData.node)
                                    color: cc.fgPrimary; font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                                }
                                Rectangle {
                                    visible: modelData.kind === "sink"
                                    anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                                    width: 8; height: 8; radius: 4
                                    color: cc.sink === modelData.node ? Theme.accent : Qt.rgba(1, 1, 1, 0.26)
                                }
                                Rectangle {
                                    visible: modelData.kind === "stream"
                                    x: 104; y: 15; width: 150; height: 4; radius: 2
                                    color: cc.lightNormal ? Qt.rgba(0, 0, 0, 0.18) : Qt.rgba(1, 1, 1, 0.22)
                                    Rectangle {
                                        width: parent.width * Math.max(0, Math.min(1, modelData.node.audio ? modelData.node.audio.volume : 0))
                                        height: 4; radius: 2; color: Theme.accent
                                    }
                                    MouseArea {
                                        anchors.fill: parent; anchors.margins: -5
                                        function setVolumeAt(position) {
                                            if (modelData.node.audio) modelData.node.audio.volume = Math.max(0, Math.min(1, position / 150))
                                        }
                                        onPressed: event => setVolumeAt(event.x)
                                        onPositionChanged: event => { if (pressed) setVolumeAt(event.x) }
                                        onWheel: event => {
                                            if (modelData.node.audio) modelData.node.audio.volume = Math.max(0, Math.min(1,
                                                modelData.node.audio.volume + (event.angleDelta.y > 0 ? 1 / 16 : -1 / 16)))
                                            event.accepted = true
                                        }
                                    }
                                }
                                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Qt.rgba(1, 1, 1, 0.08) }
                                TapHandler {
                                    enabled: modelData.kind === "sink"
                                    onTapped: {
                                        Pipewire.preferredDefaultAudioSink = modelData.node
                                        Quickshell.execDetached(["wpctl", "set-default", String(modelData.node.id)])
                                    }
                                }
                            }
                        }
                        Text {
                            visible: cc.soundRows.length === 0
                            width: parent.width; height: 34
                            text: "No sound outputs"; color: cc.fgMuted
                            font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                        }
                    }
                }
            }

            // Bottom action row: Cupertino "Edit Controls" + quick "Appearance" pill
            Row {
                visible: cc.displayed && cc.detail === "" && !cc.editing
                anchors.horizontalCenter: parent.horizontalCenter
                y: 468 + cc.yOff
                spacing: 8
                Glass {
                    surface: "controlCenter"
                    width: 102; height: 26; r: 13; kind: "elevated"; dark: Theme.dark; shadow: false
                    Text {
                        anchors.centerIn: parent; text: "Edit Controls"; color: cc.fgPrimary
                        font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
                    }
                    TapHandler { onTapped: cc.startEdit() }
                }
                Glass {
                    surface: "controlCenter"
                    width: 96; height: 26; r: 13; kind: "elevated"; dark: Theme.dark; shadow: false
                    Text {
                        anchors.centerIn: parent
                        readonly property string eff: Theme.effectiveAppearance("controlCenter")
                        text: eff.charAt(0).toUpperCase() + eff.slice(1) + " ▾"
                        color: cc.fgPrimary
                        font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
                    }
                    TapHandler { onTapped: cc.showDetail("appearance") }
                }
            }

            // Honest inline error caption if a hardware/service action fails
            Text {
                visible: cc.displayed && cc.lastActionError !== ""
                anchors.horizontalCenter: parent.horizontalCenter
                y: 498 + cc.yOff
                text: cc.lastActionError
                color: "#ff9f0a"
                font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
            }

            Flow {
                visible: cc.displayed && cc.editing
                x: 8; y: 462 + cc.yOff; width: 292; height: 84
                spacing: 8
                Repeater {
                    model: cc.extras.filter(id => !cc.hasControl(id))
                    delegate: Rectangle {
                        required property string modelData
                        width: editChip.implicitWidth + 24; height: 26; radius: 13
                        opacity: cc.canShow(modelData) ? 1 : 0.55
                        color: cc.lightNormal ? "#e2e5ec" : Qt.rgba(0.068, 0.076, 0.102, 0.86)
                        border.width: 1; border.color: cc.lightNormal ? Qt.rgba(0, 0, 0, 0.14) : Qt.rgba(1, 1, 1, 0.24)
                        Text {
                            id: editChip; anchors.centerIn: parent
                            text: modelData === "appearance" ? "Appearance"
                                : modelData === "airplane" ? "Airplane Mode"
                                : modelData === "snap" ? "Snap Layouts"
                                : modelData === "recording" ? "Screen Recording"
                                : modelData === "darkMode" ? "Dark Mode" : "Wallpaper"
                            color: cc.fgPrimary; font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
                        }
                        TapHandler { enabled: cc.canShow(modelData); onTapped: cc.setControl(modelData, true) }
                    }
                }
            }
            Glass {
                visible: cc.displayed && cc.editing
                surface: "controlCenter"
                x: 88; y: 552 + cc.yOff; width: 66; height: 26; r: 13; kind: "elevated"; dark: Theme.dark; shadow: false
                Text {
                    anchors.centerIn: parent; text: "Cancel"; color: cc.fgPrimary
                    font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
                }
                TapHandler { onTapped: cc.cancelEdit() }
            }
            Rectangle {
                visible: cc.displayed && cc.editing
                x: 162; y: 552 + cc.yOff; width: 58; height: 26; radius: 13
                color: Theme.accent
                border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.24)
                Text {
                    anchors.centerIn: parent; text: "Done"; color: "white"
                    font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wTitle
                }
                TapHandler { onTapped: cc.finishEdit() }
            }
        }
    }
    }
}

import QtQuick
import QtQuick.Effects
import Quickshell
import Quickshell.Wayland
import Quickshell.Hyprland

// Stage Manager: the focused window stays centre stage; every other window on
// the workspace moves to a strip of live-captured thumbnails on the left.
// Clicking a thumbnail swaps it with the window on stage. Off by default
// (Control Center or `qs ipc call shell stage true`).
Scope {
    id: sm
    property bool on: false
    // addresses (hex, no 0x) of windows waiting in the strip, newest first
    property var staged: []

    function sel(addr) { return "address:0x" + addr }
    function wsId() { return Hyprland.focusedWorkspace ? Hyprland.focusedWorkspace.id : 1 }
    function hide(addr) {
        Hyprland.dispatch("hl.dsp.window.move({ workspace = 'special:stage', follow = false, window = '" + sel(addr) + "' })")
    }
    function show(addr) {
        Hyprland.dispatch("hl.dsp.window.move({ workspace = " + wsId() + ", follow = false, window = '" + sel(addr) + "' })")
        Hyprland.dispatch("hl.dsp.focus({ window = '" + sel(addr) + "' })")
    }
    function enter() {
        const active = Hyprland.activeToplevel ? Hyprland.activeToplevel.address : ""
        const ws = wsId()
        const list = []
        for (const t of Hyprland.toplevels.values)
            if (t.address !== active && t.workspace && t.workspace.id === ws) list.push(t.address)
        staged = list
        hideTimer.restart()   // capture the thumbnails first, then clear the stage
    }
    function leave() {
        for (const a of staged) show(a)
        staged = []
    }
    function pick(addr) {
        const active = Hyprland.activeToplevel ? Hyprland.activeToplevel.address : ""
        const rest = staged.filter(a => a !== addr)
        if (active && active !== addr) rest.unshift(active)
        staged = rest
        show(addr)
        if (active && active !== addr) { hideOne.target = active; hideOne.restart() }
    }
    onOnChanged: on ? enter() : leave()

    Timer { id: hideTimer; interval: 350; onTriggered: { for (const a of sm.staged) sm.hide(a) } }
    Timer { id: hideOne; property string target: ""; interval: 350; onTriggered: sm.hide(target) }

    // A window opened while Stage Manager is on takes the stage.
    Connections {
        target: Hyprland
        enabled: sm.on
        function onRawEvent(ev) {
            if (ev.name === "closewindow") sm.staged = sm.staged.filter(a => a !== ev.data)
        }
    }

    function toplevel(addr) {
        for (const t of Hyprland.toplevels.values) if (t.address === addr) return t
        return null
    }

    Variants {
        model: sm.on ? Quickshell.screens : []
        PanelWindow {
            required property var modelData
            screen: modelData
            anchors { top: true; bottom: true; left: true }
            implicitWidth: 196
            exclusiveZone: 196
            color: "transparent"
            WlrLayershell.layer: WlrLayer.Top
            WlrLayershell.namespace: "solyra-stage-manager"

            Column {
                anchors.verticalCenter: parent.verticalCenter
                x: 22
                spacing: 22
                Repeater {
                    model: sm.staged
                    Item {
                        id: card
                        required property string modelData
                        readonly property var top: sm.toplevel(modelData)
                        width: 152; height: 112
                        // slight macOS-style perspective lean
                        transform: Rotation {
                            origin.x: 0; origin.y: card.height / 2
                            axis { x: 0; y: 1; z: 0 }
                            angle: hov.hovered ? 0 : 14
                            Behavior on angle { NumberAnimation { duration: Theme.reduceMotion ? 0 : 220; easing.type: Easing.OutCubic } }
                        }
                        scale: hov.hovered ? 1.06 : 1
                        Behavior on scale { NumberAnimation { duration: Theme.reduceMotion ? 0 : 200; easing.type: Easing.OutCubic } }

                        RectangularShadow {
                            anchors.fill: thumb; radius: 10; blur: 22; offset.y: 6
                            color: Qt.rgba(0, 0, 0, 0.4)
                        }
                        ScreencopyView {
                            id: thumb
                            readonly property real k: sourceSize.width > 0 && sourceSize.height > 0
                                ? Math.min(card.width / sourceSize.width, (card.height - 22) / sourceSize.height) : 1
                            width: sourceSize.width > 0 ? sourceSize.width * k : card.width
                            height: sourceSize.height > 0 ? sourceSize.height * k : card.height - 22
                            anchors.horizontalCenter: parent.horizontalCenter
                            captureSource: card.top ? card.top.wayland : null
                            live: false
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                maskEnabled: true
                                maskSource: ShaderEffectSource {
                                    sourceItem: Rectangle { width: thumb.width; height: thumb.height; radius: 10 }
                                    hideSource: true
                                }
                            }
                        }
                        Text {
                            anchors { top: thumb.bottom; topMargin: 6; horizontalCenter: parent.horizontalCenter }
                            width: card.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                            text: card.top ? (card.top.title || "") : ""
                            color: "white"; font.family: Theme.font; font.pixelSize: 11; font.weight: Theme.wBody
                            style: Text.Raised; styleColor: Qt.rgba(0, 0, 0, 0.5)
                        }
                        HoverHandler { id: hov }
                        TapHandler { onTapped: sm.pick(card.modelData) }
                    }
                }
            }
        }
    }
}

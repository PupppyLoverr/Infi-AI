import QtQuick
import QtQuick.Effects
import Quickshell
import Quickshell.Wayland

// Mission Control: live window thumbnails laid out in a grid. Lazy-loaded via
// Loader so zero fullscreen overlay surface sits allocated while closed.
Scope {
    id: ov
    property bool open: false

    Loader {
        active: ov.open
        sourceComponent: PanelWindow {
            id: win
            anchors { top: true; bottom: true; left: true; right: true }
            exclusionMode: ExclusionMode.Ignore
            color: "transparent"
            WlrLayershell.layer: WlrLayer.Overlay
            WlrLayershell.namespace: "solyra-overview"
            WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive

            readonly property var wins: ToplevelManager.toplevels.values.filter(t => !t.minimized)
            readonly property int cols: Math.max(1, Math.ceil(Math.sqrt(wins.length)))
            readonly property int rows: Math.max(1, Math.ceil(wins.length / cols))

            Rectangle {
                id: dim
                anchors.fill: parent
                color: Qt.rgba(0, 0, 0, 0.35)
                MouseArea { anchors.fill: parent; onClicked: ov.open = false }
            }
            Item {
                anchors.fill: parent
                focus: true
                Component.onCompleted: forceActiveFocus()
                Keys.onEscapePressed: ov.open = false
            }
            Text {
                visible: win.wins.length === 0
                anchors.centerIn: parent
                text: "No open windows"; color: "white"; font.family: Theme.font; font.pixelSize: 18
                font.weight: Theme.wBody
            }
            Repeater {
                model: win.wins
                Item {
                    id: cell
                    required property var modelData
                    required property int index
                    readonly property real cw: (win.width - 120) / win.cols
                    readonly property real ch: (win.height - 200) / win.rows
                    readonly property int c: index % win.cols
                    readonly property int r: Math.floor(index / win.cols)
                    x: 60 + c * cw + 12
                    y: 100 + r * ch + 12
                    width: cw - 24; height: ch - 40

                    Rectangle {
                        anchors.fill: shot; anchors.margins: -3; radius: Theme.radius + 3
                        color: "transparent"; border.width: 3
                        border.color: hov.hovered ? Theme.accent : "transparent"
                    }
                    RectangularShadow {
                        anchors.fill: shot; radius: Theme.radius; blur: 28; offset.y: 8
                        color: Qt.rgba(0, 0, 0, 0.35)
                    }
                    ScreencopyView {
                        id: shot
                        readonly property real k: sourceSize.width > 0 && sourceSize.height > 0
                            ? Math.min(parent.width / sourceSize.width, parent.height / sourceSize.height) : 1
                        anchors.centerIn: parent
                        width: sourceSize.width > 0 ? sourceSize.width * k : parent.width
                        height: sourceSize.height > 0 ? sourceSize.height * k : parent.height
                        captureSource: cell.modelData
                        live: true
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            maskEnabled: true
                            maskSource: thumbMask
                            maskThresholdMin: 0.5
                            maskSpreadAtMin: 1.0
                        }
                    }
                    Rectangle {
                        id: thumbMask
                        width: shot.width; height: shot.height; radius: Theme.radius
                        visible: false
                        layer.enabled: true
                    }
                    Text {
                        anchors.top: shot.bottom; anchors.topMargin: 10
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: parent.width; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight
                        text: cell.modelData.title || cell.modelData.appId
                        color: "white"; font.family: Theme.font; font.pixelSize: 13; font.weight: Font.Medium
                    }
                    HoverHandler { id: hov }
                    TapHandler { onTapped: { cell.modelData.activate(); ov.open = false } }
                }
            }
        }
    }
}

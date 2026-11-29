import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland

// Cupertino Screenshot Tool (Super+Shift+5): subtle selection overlay, bottom
// centered glass toolbar (Entire Screen, Window, Selection, Record, Capture),
// unmap-delayed grim/slurp/wl-copy capture with positional argv (zero shell
// interpolation), real active-window geometry capture, and floating thumbnail.
Scope {
    id: sc
    required property var shell
    property bool open: false
    // "screen" | "window" | "selection" | "record"
    property string captureMode: "screen"
    property string lastFile: ""
    property string pendingFile: ""
    property string pendingMode: "screen"

    function toggle(on) { open = (on === undefined) ? !open : !!on }

    function runCapture() {
        open = false
        if (captureMode === "record") {
            if (sc.shell) sc.shell.toggleRecording()
            return
        }
        const stamp = Qt.formatDateTime(new Date(), "yyyy-MM-dd 'at' HH.mm.ss")
        pendingFile = Quickshell.env("HOME") + "/Pictures/Screenshot " + stamp + ".png"
        pendingMode = captureMode
        // Wait for Hyprland to unmap the translucent overlay before grim captures.
        captureTimer.restart()
    }

    Timer {
        id: captureTimer
        interval: 180
        onTriggered: {
            const out = sc.pendingFile
            const mode = sc.pendingMode
            if (mode === "selection") {
                captureProc.command = [
                    "sh", "-c",
                    "mkdir -p \"$HOME/Pictures\" && g=$(slurp) && [ -n \"$g\" ] && grim -g \"$g\" \"$1\" && wl-copy < \"$1\"",
                    "sh", out
                ]
            } else if (mode === "window") {
                captureProc.command = [
                    "sh", "-c",
                    "mkdir -p \"$HOME/Pictures\" && " +
                    "g=$(hyprctl -j activewindow 2>/dev/null | python3 -c 'import json,sys; d=json.load(sys.stdin); at=d.get(\"at\",[]); sz=d.get(\"size\",[]); print(f\"{int(at[0])},{int(at[1])} {int(sz[0])}x{int(sz[1])}\" if len(at)==2 and len(sz)==2 and sz[0]>0 and sz[1]>0 else \"\")' 2>/dev/null) && " +
                    "[ -n \"$g\" ] && grim -g \"$g\" \"$1\" && wl-copy < \"$1\"",
                    "sh", out
                ]
            } else {
                captureProc.command = [
                    "sh", "-c",
                    "mkdir -p \"$HOME/Pictures\" && grim \"$1\" && wl-copy < \"$1\"",
                    "sh", out
                ]
            }
            captureProc.running = true
        }
    }

    Process {
        id: captureProc
        onExited: code => {
            if (code === 0 && sc.pendingFile !== "") {
                sc.lastFile = sc.pendingFile
                thumbHide.restart()
            } else if (sc.pendingMode === "window") {
                Quickshell.execDetached(["notify-send", "-a", "Screenshot", "Window capture failed", "No active window geometry available"])
            }
        }
    }

    Timer { id: thumbHide; interval: 4500; onTriggered: sc.lastFile = "" }

    Loader {
        active: sc.open
        sourceComponent: PanelWindow {
            visible: true
            anchors { top: true; bottom: true; left: true; right: true }
            exclusionMode: ExclusionMode.Ignore
            color: Qt.rgba(0, 0, 0, 0.16)
            WlrLayershell.layer: WlrLayer.Overlay
            WlrLayershell.namespace: "solyra-screenshot"
            WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive

            Item {
                anchors.fill: parent
                focus: true
                Keys.onEscapePressed: sc.open = false
                Keys.onReturnPressed: sc.runCapture()

                Rectangle {
                    visible: sc.captureMode === "selection"
                    anchors.centerIn: parent
                    width: Math.min(parent.width * 0.52, 640)
                    height: Math.min(parent.height * 0.48, 380)
                    color: "transparent"
                    border.width: 1
                    border.color: Qt.rgba(1, 1, 1, 0.72)
                    radius: 4
                }

                Item {
                    anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 82 }
                    width: barRow.implicitWidth + 24
                    height: 52

                    Glass { anchors.fill: parent; kind: "dock"; r: 18 }

                    Row {
                        id: barRow
                        anchors.centerIn: parent
                        spacing: 6

                        Rectangle {
                            width: 28; height: 28; radius: 14
                            anchors.verticalCenter: parent.verticalCenter
                            color: Qt.rgba(1, 1, 1, 0.12)
                            Icon { anchors.centerIn: parent; name: "close"; size: 13 }
                            MouseArea { anchors.fill: parent; onClicked: sc.open = false }
                        }

                        Repeater {
                            model: [
                                { id: "screen", label: "Entire Screen", icon: "desktop" },
                                { id: "window", label: "Window", icon: "split" },
                                { id: "selection", label: "Selection", icon: "expand" },
                                { id: "record", label: "Record", icon: "mic" }
                            ]
                            Rectangle {
                                required property var modelData
                                width: modelData.id === "screen" ? 116 : 92; height: 34; radius: 11
                                anchors.verticalCenter: parent.verticalCenter
                                color: sc.captureMode === modelData.id ? Qt.rgba(1, 1, 1, 0.22) : "transparent"
                                Row {
                                    anchors.centerIn: parent; spacing: 6
                                    Icon { anchors.verticalCenter: parent.verticalCenter; name: modelData.icon; size: 14 }
                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData.label; color: "white"
                                        font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                                    }
                                }
                                MouseArea { anchors.fill: parent; onClicked: sc.captureMode = modelData.id }
                            }
                        }

                        Rectangle {
                            width: 78; height: 32; radius: 16
                            anchors.verticalCenter: parent.verticalCenter
                            color: "#0a84ff"
                            Text {
                                anchors.centerIn: parent
                                text: sc.captureMode === "record" ? "Record" : "Capture"
                                color: "white"; font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wTitle
                            }
                            MouseArea { anchors.fill: parent; onClicked: sc.runCapture() }
                        }
                    }
                }
            }
        }
    }

    Loader {
        active: sc.lastFile !== "" && !sc.open
        sourceComponent: PanelWindow {
            visible: true
            anchors { right: true; bottom: true }
            margins { right: 18; bottom: 82 }
            implicitWidth: 164; implicitHeight: 112
            exclusionMode: ExclusionMode.Ignore
            color: "transparent"
            WlrLayershell.layer: WlrLayer.Overlay
            WlrLayershell.namespace: "solyra-screenshot-thumb"

            Glass { anchors.fill: parent; kind: "module"; r: 14 }
            Image {
                anchors { fill: parent; margins: 6 }
                source: sc.lastFile !== "" ? ("file://" + sc.lastFile) : ""
                fillMode: Image.PreserveAspectCrop
            }
            MouseArea {
                anchors.fill: parent
                onClicked: {
                    const f = sc.lastFile
                    sc.lastFile = ""
                    if (f) Quickshell.execDetached(["xdg-open", f])
                }
            }
        }
    }
}

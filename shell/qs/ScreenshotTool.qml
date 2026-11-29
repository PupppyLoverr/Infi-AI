import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland

// Cupertino Screenshot Tool (Super+Shift+5): subtle selection overlay, bottom
// centered glass toolbar (Entire Screen, Window, Selection, Record, Capture),
// safe positional-arg grim/slurp/active-window capture (no silent fallthrough),
// overlay-unmap timer before capture, and floating thumbnail preview.
Scope {
    id: sc
    required property var shell
    property bool open: false
    // "screen" | "window" | "selection" | "record"
    property string captureMode: "screen"
    property string lastFile: ""
    property string pendingFile: ""
    property string pendingMode: ""

    function toggle(on) { open = (on === undefined) ? !open : !!on }

    function runCapture() {
        const mode = captureMode
        open = false
        if (mode === "record") {
            if (sc.shell) sc.shell.toggleRecording()
            return
        }
        const stamp = Qt.formatDateTime(new Date(), "yyyy-MM-dd 'at' HH.mm.ss")
        sc.pendingFile = Quickshell.env("HOME") + "/Pictures/Screenshot " + stamp + ".png"
        sc.pendingMode = mode
        // Wait briefly for the overlay layer surface to unmap before running grim.
        unmapDelay.restart()
    }

    function executeCapture(mode, outPath) {
        if (!outPath) return
        if (mode === "selection") {
            captureProc.command = [
                "sh", "-c",
                "mkdir -p \"$HOME/Pictures\" && g=$(slurp) && [ -n \"$g\" ] && grim -g \"$g\" \"$1\" && wl-copy < \"$1\" && notify-send -a Screenshot \"Screenshot saved\" \"$1\"",
                "sh", outPath
            ]
        } else if (mode === "window") {
            captureProc.command = [
                "sh", "-c",
                "mkdir -p \"$HOME/Pictures\" && " +
                "g=$(hyprctl -j activewindow 2>/dev/null | python3 -c 'import json,sys; d=json.load(sys.stdin); a=d.get(\"at\",[]); s=d.get(\"size\",[]); print(f\"{a[0]},{a[1]} {s[0]}x{s[1]}\") if len(a)==2 and len(s)==2 and s[0]>0 and s[1]>0 else sys.exit(2)' 2>/dev/null) || { notify-send -a Screenshot \"Window capture failed\" \"No active window found\"; exit 2; }; " +
                "grim -g \"$g\" \"$1\" && wl-copy < \"$1\" && notify-send -a Screenshot \"Window screenshot saved\" \"$1\"",
                "sh", outPath
            ]
        } else {
            captureProc.command = [
                "sh", "-c",
                "mkdir -p \"$HOME/Pictures\" && grim \"$1\" && wl-copy < \"$1\" && notify-send -a Screenshot \"Screenshot saved\" \"$1\"",
                "sh", outPath
            ]
        }
        captureProc.running = false
        captureProc.running = true
    }

    Timer {
        id: unmapDelay
        // Measured 180ms settle after open=false ensures Hyprland unmaps the dim overlay before grim runs.
        interval: 180
        repeat: false
        onTriggered: sc.executeCapture(sc.pendingMode, sc.pendingFile)
    }

    Process {
        id: captureProc
        property string errText: ""
        stderr: StdioCollector { onStreamFinished: captureProc.errText = text.trim() }
        onExited: code => {
            if (code === 0 && sc.pendingFile !== "") {
                sc.lastFile = sc.pendingFile
                thumbHide.restart()
            } else if (code !== 0 && code !== 2) {
                Quickshell.execDetached([
                    "notify-send", "-a", "Screenshot", "Capture failed",
                    captureProc.errText || ("Exit code " + code)
                ])
            }
            captureProc.errText = ""
            sc.pendingFile = ""
            sc.pendingMode = ""
        }
    }

    Timer { id: thumbHide; interval: 4500; onTriggered: sc.lastFile = "" }

    Loader {
        active: sc.open
        sourceComponent: PanelWindow {
            visible: sc.open
            anchors { top: true; bottom: true; left: true; right: true }
            exclusionMode: ExclusionMode.Ignore
            color: Qt.rgba(0, 0, 0, 0.16)
            WlrLayershell.layer: WlrLayer.Overlay
            WlrLayershell.namespace: Theme.layerNamespace("solyra-screenshot", "overlays")
            WlrLayershell.keyboardFocus: sc.open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None

            MouseArea { anchors.fill: parent; onClicked: sc.open = false }

            Item {
                anchors.fill: parent
                focus: sc.open
                Keys.onEscapePressed: sc.open = false
                Keys.onReturnPressed: sc.runCapture()

                // Selection frame preview when in selection mode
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

                // Bottom centered glass toolbar
                Item {
                    anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 82 }
                    width: barRow.implicitWidth + 24
                    height: 52

                    MouseArea { anchors.fill: parent }
                    Glass { anchors.fill: parent; surface: "overlays"; kind: "elevated"; r: 22 }

                    Row {
                        id: barRow
                        anchors.centerIn: parent
                        spacing: 6

                        Rectangle {
                            width: 28; height: 28; radius: 14
                            anchors.verticalCenter: parent.verticalCenter
                            color: Qt.rgba(1, 1, 1, 0.14)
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
                                color: sc.captureMode === modelData.id ? Qt.rgba(1, 1, 1, 0.24) : "transparent"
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

    // Floating thumbnail after capture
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
            WlrLayershell.namespace: Theme.layerNamespace("solyra-screenshot-thumb", "overlays")

            Glass { anchors.fill: parent; surface: "overlays"; kind: "module"; r: 16 }
            Image {
                // Decode at the size shown (×2 for HiDPI), not the full file: saves RAM.
                sourceSize: Qt.size(Math.max(1, Math.round(width * 2)), Math.max(1, Math.round(height * 2)))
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

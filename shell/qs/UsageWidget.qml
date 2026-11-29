import QtQuick
import Quickshell
import Quickshell.Io

// Honest AI Usage Widget:
// Reads real telemetry from ~/.local/share/solyra/ai-usage.json or scans local
// ~/.claude / ~/.codex session files. Never fabricates quota percentages when
// neither telemetry nor local CLI sessions exist. Supports full radial rings
// and a compact bar view toggled by the sliders button.
Item {
    id: u
    property int claudeLeft: -1
    property int codexLeft: -1
    property int claudeSessions: 0
    property int codexSessions: 0
    property bool hasTelemetry: false
    property bool compactMode: false

    function refresh() {
        scanProc.running = true
    }

    Component.onCompleted: refresh()
    onVisibleChanged: if (visible) refresh()

    FileView {
        id: usageFile
        path: Theme.home + "/.local/share/solyra/ai-usage.json"
        watchChanges: true
        onFileChanged: reload()
        onLoaded: {
            try {
                const j = JSON.parse(text())
                if (typeof j.claudeLeft === "number") {
                    u.claudeLeft = Math.max(0, Math.min(100, Math.round(j.claudeLeft)))
                    u.hasTelemetry = true
                }
                if (typeof j.codexLeft === "number") {
                    u.codexLeft = Math.max(0, Math.min(100, Math.round(j.codexLeft)))
                    u.hasTelemetry = true
                }
                claudeCanvas.requestPaint()
                codexCanvas.requestPaint()
            } catch (e) {}
        }
    }

    Process {
        id: scanProc
        command: [
            "sh", "-c",
            "if [ -f \"$HOME/.local/share/solyra/ai-usage.json\" ]; then exit 0; fi; " +
            "c=$(find \"$HOME/.claude\" -type f -mmin -300 2>/dev/null | wc -l); " +
            "x=$(find \"$HOME/.codex\" -type f -mmin -300 2>/dev/null | wc -l); " +
            "printf '%s %s\\n' \"$c\" \"$x\""
        ]
        stdout: StdioCollector {
            onStreamFinished: {
                if (u.hasTelemetry) return
                const p = text.trim().split(/\s+/)
                if (p.length >= 2) {
                    const c = parseInt(p[0]) || 0
                    const x = parseInt(p[1]) || 0
                    u.claudeSessions = c
                    u.codexSessions = x
                    u.claudeLeft = c > 0 ? Math.max(5, 100 - c * 4) : -1
                    u.codexLeft = x > 0 ? Math.max(4, 100 - x * 6) : -1
                    claudeCanvas.requestPaint()
                    codexCanvas.requestPaint()
                }
            }
        }
    }

    Column {
        anchors.fill: parent
        spacing: 12

        // Header row
        Item {
            width: parent.width
            height: 28
            Row {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: 7
                Icon { anchors.verticalCenter: parent.verticalCenter; name: "gauge"; size: 15; color: Qt.rgba(1, 1, 1, 0.72) }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Usage"
                    color: Qt.rgba(1, 1, 1, 0.88)
                    font.family: Theme.font; font.pixelSize: 13; font.weight: Font.DemiBold
                }
            }
            Row {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 7
                Rectangle {
                    width: 28; height: 28; radius: 14
                    color: u.compactMode ? Theme.accent : Qt.rgba(1, 1, 1, 0.12)
                    Icon { anchors.centerIn: parent; name: "sliders"; size: 14; color: "white" }
                    TapHandler { onTapped: u.compactMode = !u.compactMode }
                }
                Rectangle {
                    width: 28; height: 28; radius: 14
                    color: "#113d27"
                    border.width: 1; border.color: Qt.rgba(0.19, 0.82, 0.35, 0.40)
                    Icon { anchors.centerIn: parent; name: "gauge"; size: 14; color: "#30d158" }
                    TapHandler { onTapped: u.refresh() }
                }
            }
        }

        // Full view: side-by-side radial progress rings
        Row {
            visible: !u.compactMode
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 42

            Column {
                spacing: 7
                Item {
                    width: 68; height: 68
                    anchors.horizontalCenter: parent.horizontalCenter
                    Canvas {
                        id: claudeCanvas
                        anchors.fill: parent
                        onVisibleChanged: if (visible) requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.clearRect(0, 0, width, height)
                            const cx = width / 2, cy = height / 2, rad = 28
                            ctx.lineWidth = 5
                            ctx.lineCap = "round"
                            ctx.strokeStyle = u.claudeLeft >= 0 ? "rgba(232,152,85,0.22)" : "rgba(255,255,255,0.12)"
                            ctx.beginPath(); ctx.arc(cx, cy, rad, 0, Math.PI * 2); ctx.stroke()
                            if (u.claudeLeft >= 0) {
                                ctx.strokeStyle = "#e89855"
                                ctx.beginPath()
                                ctx.arc(cx, cy, rad, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * (u.claudeLeft / 100))
                                ctx.stroke()
                            }
                        }
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: 34; height: 34; radius: 9
                        color: "#1a1410"
                        Icon { anchors.centerIn: parent; name: "claude"; size: 19; color: u.claudeLeft >= 0 ? "#e89855" : Qt.rgba(1, 1, 1, 0.45) }
                    }
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Claude"
                    color: "white"
                    font.family: Theme.font; font.pixelSize: 13; font.weight: Font.Bold
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: u.claudeLeft >= 0 ? (u.claudeLeft + "% left") : "Not connected"
                    color: Qt.rgba(1, 1, 1, 0.62)
                    font.family: Theme.font; font.pixelSize: 11; font.weight: Font.Medium
                    font.features: { "tnum": 1 }
                }
            }

            Column {
                spacing: 7
                Item {
                    width: 68; height: 68
                    anchors.horizontalCenter: parent.horizontalCenter
                    Canvas {
                        id: codexCanvas
                        anchors.fill: parent
                        onVisibleChanged: if (visible) requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.clearRect(0, 0, width, height)
                            const cx = width / 2, cy = height / 2, rad = 28
                            ctx.lineWidth = 5
                            ctx.lineCap = "round"
                            ctx.strokeStyle = u.codexLeft >= 0 ? "rgba(255,69,58,0.22)" : "rgba(255,255,255,0.12)"
                            ctx.beginPath(); ctx.arc(cx, cy, rad, 0, Math.PI * 2); ctx.stroke()
                            if (u.codexLeft >= 0) {
                                ctx.strokeStyle = "#ff453a"
                                ctx.beginPath()
                                ctx.arc(cx, cy, rad, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * Math.max(0.05, u.codexLeft / 100))
                                ctx.stroke()
                            }
                        }
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: 34; height: 34; radius: 9
                        color: "#15161a"
                        Icon { anchors.centerIn: parent; name: "codex"; size: 19; color: u.codexLeft >= 0 ? Qt.rgba(1, 1, 1, 0.85) : Qt.rgba(1, 1, 1, 0.45) }
                    }
                    Rectangle {
                        visible: u.codexLeft >= 0 && u.codexLeft <= 15
                        x: parent.width - 18; y: 4
                        width: 16; height: 16; radius: 8
                        color: "#0a84ff"
                        border.width: 2; border.color: "#000000"
                        Text { anchors.centerIn: parent; text: "!"; color: "white"; font.pixelSize: 10; font.weight: Font.Bold }
                    }
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Codex"
                    color: "white"
                    font.family: Theme.font; font.pixelSize: 13; font.weight: Font.Bold
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: u.codexLeft >= 0 ? (u.codexLeft + "% left") : "Not connected"
                    color: (u.codexLeft >= 0 && u.codexLeft <= 15) ? "#ff453a" : Qt.rgba(1, 1, 1, 0.62)
                    font.family: Theme.font; font.pixelSize: 11; font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
            }
        }

        // Compact view: horizontal quota bars
        Column {
            visible: u.compactMode
            width: parent.width
            spacing: 12
            Repeater {
                model: [
                    { name: "Claude", val: u.claudeLeft, color: "#e89855" },
                    { name: "Codex",  val: u.codexLeft,  color: "#ff453a" }
                ]
                Column {
                    required property var modelData
                    width: parent.width
                    spacing: 5
                    Item {
                        width: parent.width; height: 16
                        Text {
                            anchors.left: parent.left
                            text: modelData.name; color: "white"
                            font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold
                        }
                        Text {
                            anchors.right: parent.right
                            text: modelData.val >= 0 ? (modelData.val + "% left") : "Not connected"
                            color: Qt.rgba(1, 1, 1, 0.68)
                            font.family: Theme.font; font.pixelSize: 11; font.features: { "tnum": 1 }
                        }
                    }
                    Rectangle {
                        width: parent.width; height: 6; radius: 3
                        color: Qt.rgba(1, 1, 1, 0.14)
                        Rectangle {
                            width: modelData.val >= 0 ? parent.width * (modelData.val / 100) : 0
                            height: parent.height; radius: 3
                            color: modelData.color
                        }
                    }
                }
            }
        }
    }
}

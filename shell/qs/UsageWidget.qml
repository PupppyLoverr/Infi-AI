import QtQuick
import Quickshell
import Quickshell.Io

// Droppy AI Usage Widget:
// Reads real telemetry from ~/.local/share/solyra/ai-usage.json or estimates
// recent local ~/.claude / ~/.codex activity. Never displays fake hardcoded
// quotas when neither source is present — shows an honest "Not configured"
// state instead, and supports both Radial Rings and Compact Bar layouts.
Item {
    id: u
    property int claudeLeft: -1
    property int codexLeft: -1
    property string sourceLabel: "Not configured"
    property bool compactMode: false

    readonly property bool claudeKnown: claudeLeft >= 0
    readonly property bool codexKnown: codexLeft >= 0

    function refresh() {
        scanProc.running = false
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
                let got = false
                if (typeof j.claudeLeft === "number") {
                    u.claudeLeft = Math.max(0, Math.min(100, Math.round(j.claudeLeft)))
                    got = true
                }
                if (typeof j.codexLeft === "number") {
                    u.codexLeft = Math.max(0, Math.min(100, Math.round(j.codexLeft)))
                    got = true
                }
                if (got) u.sourceLabel = "Live telemetry"
                claudeCanvas.requestPaint()
                codexCanvas.requestPaint()
            } catch (e) {}
        }
    }

    Process {
        id: scanProc
        command: [
            "sh", "-c",
            "if [ -f \"$HOME/.local/share/solyra/ai-usage.json\" ]; then echo FILE; exit 0; fi; " +
            "c=$(find \"$HOME/.claude\" -type f -mmin -300 2>/dev/null | wc -l); " +
            "x=$(find \"$HOME/.codex\" -type f -mmin -300 2>/dev/null | wc -l); " +
            "printf '%s %s\\n' \"$c\" \"$x\""
        ]
        stdout: StdioCollector {
            onStreamFinished: {
                const trimmed = text.trim()
                if (trimmed === "FILE") {
                    usageFile.reload()
                    return
                }
                const p = trimmed.split(/\s+/)
                if (p.length >= 2) {
                    const c = parseInt(p[0]) || 0
                    const x = parseInt(p[1]) || 0
                    u.claudeLeft = c > 0 ? Math.max(5, 100 - c * 4) : -1
                    u.codexLeft = x > 0 ? Math.max(4, 100 - x * 6) : -1
                    u.sourceLabel = (c > 0 || x > 0) ? "Local estimate" : "Not configured"
                    claudeCanvas.requestPaint()
                    codexCanvas.requestPaint()
                }
            }
        }
    }

    Column {
        anchors.fill: parent
        spacing: 10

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
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    height: 18; radius: 9
                    width: srcTxt.implicitWidth + 12
                    color: Qt.rgba(1, 1, 1, 0.10)
                    Text {
                        id: srcTxt
                        anchors.centerIn: parent
                        text: u.sourceLabel
                        color: Qt.rgba(1, 1, 1, 0.68)
                        font.family: Theme.font; font.pixelSize: 10; font.weight: Font.Medium
                    }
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

        // Standard layout: side-by-side radial progress rings
        Row {
            visible: !u.compactMode
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 42

            // Claude Ring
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
                            ctx.strokeStyle = u.claudeKnown ? "rgba(232,152,85,0.22)" : "rgba(255,255,255,0.14)"
                            ctx.beginPath(); ctx.arc(cx, cy, rad, 0, Math.PI * 2); ctx.stroke()
                            if (u.claudeKnown) {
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
                        Icon { anchors.centerIn: parent; name: "claude"; size: 19; color: u.claudeKnown ? "#e89855" : Qt.rgba(1, 1, 1, 0.45) }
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
                    text: u.claudeKnown ? (u.claudeLeft + "% left") : "Not configured"
                    color: Qt.rgba(1, 1, 1, 0.64)
                    font.family: Theme.font; font.pixelSize: 11; font.weight: Font.Medium
                    font.features: { "tnum": 1 }
                }
            }

            // Codex Ring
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
                            ctx.strokeStyle = u.codexKnown ? "rgba(255,69,58,0.22)" : "rgba(255,255,255,0.14)"
                            ctx.beginPath(); ctx.arc(cx, cy, rad, 0, Math.PI * 2); ctx.stroke()
                            if (u.codexKnown) {
                                ctx.strokeStyle = u.codexLeft <= 15 ? "#ff453a" : "#5e9cff"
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
                        Icon { anchors.centerIn: parent; name: "codex"; size: 19; color: u.codexKnown ? Qt.rgba(1, 1, 1, 0.88) : Qt.rgba(1, 1, 1, 0.45) }
                    }
                    Rectangle {
                        visible: u.codexKnown && u.codexLeft <= 15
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
                    text: u.codexKnown ? (u.codexLeft + "% left") : "Not configured"
                    color: (u.codexKnown && u.codexLeft <= 15) ? "#ff453a" : Qt.rgba(1, 1, 1, 0.64)
                    font.family: Theme.font; font.pixelSize: 11; font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
            }
        }

        // Compact horizontal bars layout when compactMode is active
        Column {
            visible: u.compactMode
            width: parent.width
            spacing: 10
            Repeater {
                model: [
                    { name: "Claude", icon: "claude", known: u.claudeKnown, pct: u.claudeLeft, col: "#e89855" },
                    { name: "Codex",  icon: "codex",  known: u.codexKnown,  pct: u.codexLeft,  col: (u.codexKnown && u.codexLeft <= 15) ? "#ff453a" : "#5e9cff" }
                ]
                Item {
                    required property var modelData
                    width: parent.width; height: 22
                    Row {
                        anchors.fill: parent; spacing: 8
                        Icon { anchors.verticalCenter: parent.verticalCenter; name: modelData.icon; size: 15; color: modelData.known ? modelData.col : Qt.rgba(1, 1, 1, 0.45) }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 56; text: modelData.name; color: "white"
                            font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold
                        }
                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - 178; height: 8; radius: 4
                            color: Qt.rgba(1, 1, 1, 0.12)
                            Rectangle {
                                visible: modelData.known
                                width: parent.width * Math.max(0, Math.min(1, modelData.pct / 100))
                                height: parent.height; radius: 4
                                color: modelData.col
                            }
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 90; horizontalAlignment: Text.AlignRight
                            text: modelData.known ? (modelData.pct + "% left") : "Not configured"
                            color: Qt.rgba(1, 1, 1, 0.72)
                            font.family: Theme.font; font.pixelSize: 11; font.weight: Font.Medium
                            font.features: { "tnum": 1 }
                        }
                    }
                }
            }
        }
    }
}

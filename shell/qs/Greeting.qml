import QtQuick

// Plays one greeting (see Greetings.qml) over a dark backdrop, in about
// 3.5 s: an intro effect, the pixel nL lighting up, then the lines typing or
// fading in, and a blinking block cursor where the greeting has one. Any key
// or click skips to the end; Reduce Motion shows the final frame with a fade.
Item {
    id: root
    property var greeting: Greetings.all[0]
    property bool running: false
    property real t: 0                  // 0..1 timeline
    property int duration: 3500
    signal done()

    readonly property var lines: greeting ? greeting.lines : []
    readonly property bool mono: greeting && greeting.font === "mono"
    readonly property string intro: greeting ? greeting.intro : "none"
    function seg(a, b) { return Math.max(0, Math.min(1, (t - a) / (b - a))) }

    function play() {
        t = 0
        if (Theme.reduceMotion) { t = 1; fade.start(); return }
        running = true
        anim.restart()
    }
    function skip() { anim.stop(); t = 1; running = false; done() }

    NumberAnimation on t { id: anim; running: false; from: 0; to: 1; duration: root.duration; onFinished: { root.running = false; root.done() } }
    NumberAnimation { id: fade; target: content; property: "opacity"; from: 0; to: 1; duration: 600; onFinished: root.done() }

    Rectangle { anchors.fill: parent; color: "#050507" }

    // ---- intro effects (drawn on one canvas, only while they play)
    Canvas {
        id: fx
        anchors.fill: parent
        visible: root.t < 0.42 && root.intro !== "none"
        renderStrategy: Canvas.Cooperative
        property real p: root.seg(0, 0.2)
        onPChanged: requestPaint()
        onPaint: {
            const c = getContext("2d")
            c.reset()
            const cx = width / 2, cy = height / 2 - 40
            const k = p
            c.fillStyle = "white"; c.strokeStyle = "white"
            switch (root.intro) {
            case "ring": {
                // a pixel ring drawing itself around the centre (the loop)
                const r = 92, steps = 48
                for (let i = 0; i < steps * k; i++) {
                    const a = -Math.PI / 2 + i / steps * Math.PI * 2
                    c.fillRect(Math.round(cx + Math.cos(a) * r) - 3, Math.round(cy + Math.sin(a) * r) - 3, 6, 6)
                }
                break
            }
            case "noise": {
                const n = Math.floor(1600 * (1 - k))
                for (let i = 0; i < n; i++) {
                    c.globalAlpha = Math.random() * 0.6
                    c.fillRect(Math.random() * width, Math.random() * height, 3, 3)
                }
                break
            }
            case "handshake": {
                const d = (1 - k) * width * 0.4
                c.fillRect(cx - d - 4, cy - 4, 8, 8); c.fillRect(cx + d - 4, cy - 4, 8, 8)
                break
            }
            case "firstlight": {
                c.globalAlpha = Math.min(1, k * 2)
                c.fillRect(cx - 3, cy - 3, 6, 6)
                c.globalAlpha = 0.18 * k
                c.beginPath(); c.arc(cx, cy, 40 + 120 * k, 0, Math.PI * 2); c.fill()
                break
            }
            case "orbit": {
                const a = -Math.PI / 2 + k * Math.PI * 2
                c.fillRect(cx + Math.cos(a) * 110 - 3, cy + Math.sin(a) * 70 - 3, 6, 6)
                break
            }
            case "scan": {
                c.globalAlpha = 0.5
                c.fillRect(0, height * k, width, 2)
                break
            }
            case "compile": {
                c.font = "12px monospace"; c.globalAlpha = 0.35
                for (let i = 0; i < 14 * k; i++) c.fillText("[ ok ] " + ["kernel", "seat", "glass", "notch", "dock", "agents", "loop"][i % 7] + " ready", 40, 40 + i * 18)
                break
            }
            case "rain": {
                for (let i = 0; i < 80; i++) {
                    const x = (i * 97) % width, y = ((i * 53) % height) * k
                    c.globalAlpha = 0.4; c.fillRect(x, y, 4, 4)
                }
                break
            }
            }
        }
    }

    Column {
        id: content
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -10
        spacing: 14
        PixelLogo {
            anchors.horizontalCenter: parent.horizontalCenter
            cell: 8
            order: root.greeting ? root.greeting.order : "seq"
            reveal: root.seg(root.intro === "none" ? 0 : 0.16, 0.38)
        }
        Text {
            visible: root.greeting && root.greeting.mark !== ""
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.greeting ? root.greeting.mark : ""
            color: Qt.rgba(1, 1, 1, 0.55)
            font.family: Theme.mono; font.pixelSize: 16
            opacity: root.seg(0.36, 0.42)
        }
        Item { width: 1; height: 6 }
        Repeater {
            model: root.intro === "languages" ? 1 : root.lines.length
            Text {
                required property int index
                readonly property string full: root.intro === "languages"
                    ? Greetings.languages[Math.min(Greetings.languages.length - 1, Math.floor(root.seg(0.4, 0.98) * Greetings.languages.length))]
                    : root.lines[index]
                readonly property real a: 0.4 + index * (0.55 / Math.max(1, root.lines.length))
                readonly property real b: a + 0.55 / Math.max(1, root.lines.length)
                readonly property real p: root.seg(a, b)
                readonly property bool last: index === root.lines.length - 1
                anchors.horizontalCenter: parent.horizontalCenter
                // Typed for mono greetings and the poem fades line by line.
                text: (root.mono ? full.substring(0, Math.ceil(full.length * p)) : full)
                    + (last && root.greeting.cursor && root.t > 0.97 && cursorBlink.on ? " ▮" : "")
                opacity: root.mono ? (p > 0 ? 1 : 0) : p
                color: last && root.lines.length > 2 ? Qt.rgba(1, 1, 1, 0.62) : "white"
                font.family: root.mono ? Theme.mono : Theme.fontDisplay
                font.pixelSize: root.intro === "languages" ? 54 : (last && root.lines.length > 2 ? 15 : 26)
                font.weight: last && root.lines.length > 2 ? Font.Medium : Font.DemiBold
                font.letterSpacing: last && root.lines.length > 2 ? 2.2 : 0
            }
        }
    }
    Timer { id: cursorBlink; property bool on: true; interval: 530; repeat: true; running: root.visible && root.t > 0.97; onTriggered: on = !on }

    MouseArea { anchors.fill: parent; onClicked: root.skip() }
    Keys.onPressed: root.skip()
    focus: true
}

import QtQuick
import Quickshell
import Quickshell.Io

// Exact getdroppy.app Storage Cleaner Widget:
// Live `df` + `du` storage breakdown, signature 5-row dot-matrix LED storage bar
// (blue Apps, orange Cache, speckled grey System, dark Available), category legend,
// confirmation-gated Trash drop zone (never silent rm -rf), and teal Sparkle Clean.
Item {
    id: sc
    signal toast(string title, string detail)

    property real totalBytes: 1
    property real usedBytes: 0
    property real availBytes: 0
    property real appsBytes: 0
    property real cacheBytes: 0
    property real systemBytes: 0
    property bool scanning: false
    property bool droppingApp: false

    // Confirmation modal state for dropped files/folders (BUG-01).
    property bool confirmOpen: false
    property string pendingPath: ""
    property string pendingName: ""
    property string pendingSize: "Calculating..."
    property string errorMessage: ""

    function fmtBytes(b) {
        if (!(b > 0)) return "0 B"
        if (b >= 1e9) return (b / 1e9).toFixed(1) + " GB"
        if (b >= 1e6) return (b / 1e6).toFixed(1) + " MB"
        if (b >= 1e3) return (b / 1e3).toFixed(1) + " kB"
        return Math.round(b) + " B"
    }

    function normalizePath(raw) {
        let p = decodeURIComponent(String(raw || "").trim()).replace(/^file:\/\//, "")
        while (p.length > 1 && p.endsWith("/")) p = p.slice(0, -1)
        return p
    }

    function isProtectedPath(p) {
        const home = normalizePath(Theme.home)
        if (!p || p === "/" || p === home) return true
        if (!home || !p.startsWith(home + "/")) return true
        const rel = p.slice(home.length + 1)
        if (rel.indexOf("..") >= 0) return true
        const protectedTop = [
            "Desktop", "Documents", "Downloads", "Music", "Pictures",
            "Videos", "Public", "Templates", ".config", ".local", ".cache", ".ssh"
        ]
        for (let i = 0; i < protectedTop.length; i++) {
            if (rel === protectedTop[i]) return true
        }
        return false
    }

    function requestDropPath(rawUrl) {
        const p = normalizePath(rawUrl)
        errorMessage = ""
        if (isProtectedPath(p)) {
            errorMessage = "Refused: protected or outside Home"
            sc.toast("Refused protected path", p || "(empty)")
            return false
        }
        pendingPath = p
        pendingName = p.split("/").pop() || p
        pendingSize = "Calculating..."
        confirmOpen = true
        inspectDropProc.command = [
            "sh", "-c",
            "p=\"$1\"; [ -e \"$p\" ] || { echo 'ERR:Path not found'; exit 1; }; " +
            "[ -O \"$p\" ] || { echo 'ERR:Item is not owned by you'; exit 1; }; " +
            "sz=$(du -sh -- \"$p\" 2>/dev/null | awk '{print $1}'); echo \"OK:${sz:-unknown}\"",
            "sh", p
        ]
        inspectDropProc.running = false
        inspectDropProc.running = true
        return true
    }

    function cancelPendingTrash() {
        confirmOpen = false
        pendingPath = ""
        pendingName = ""
        pendingSize = ""
        errorMessage = ""
    }

    function confirmPendingTrash() {
        if (!confirmOpen || !pendingPath || isProtectedPath(pendingPath)) {
            cancelPendingTrash()
            return
        }
        const target = pendingPath
        const base = pendingName
        confirmOpen = false
        pendingPath = ""
        pendingName = ""
        pendingSize = ""
        moveToTrashProc.targetName = base
        moveToTrashProc.command = [
            "sh", "-c",
            "p=\"$1\"; [ -e \"$p\" ] || { echo 'Target no longer exists' >&2; exit 1; }; " +
            "[ -O \"$p\" ] || { echo 'Refused: not owner' >&2; exit 1; }; " +
            "if command -v gio >/dev/null 2>&1; then gio trash -- \"$p\"; " +
            "else " +
            "  td=\"$HOME/.local/share/Trash/files\"; ti=\"$HOME/.local/share/Trash/info\"; " +
            "  mkdir -p \"$td\" \"$ti\"; " +
            "  base=$(basename -- \"$p\"); dest=\"$td/$base\"; n=1; " +
            "  while [ -e \"$dest\" ]; do dest=\"$td/${base}.${n}\"; n=$((n+1)); done; " +
            "  mv -- \"$p\" \"$dest\" && " +
            "  printf '[Trash Info]\\nPath=%s\\nDeletionDate=%s\\n' \"$p\" \"$(date +%Y-%m-%dT%H:%M:%S)\" > \"$ti/$(basename -- \"$dest\").trashinfo\"; " +
            "fi",
            "sh", target
        ]
        moveToTrashProc.running = false
        moveToTrashProc.running = true
    }

    function refresh() {
        if (scanProc.running) return
        scanning = true
        scanProc.running = true
    }

    function cleanCaches() {
        cleanProc.running = true
    }

    function emptyTrash() {
        trashProc.running = true
    }

    Component.onCompleted: refresh()
    onVisibleChanged: if (visible) refresh()

    Process {
        id: inspectDropProc
        stdout: StdioCollector {
            onStreamFinished: {
                const out = text.trim()
                if (out.startsWith("OK:")) {
                    sc.pendingSize = out.slice(3).trim() || "unknown"
                } else if (out.startsWith("ERR:")) {
                    const msg = out.slice(4).trim()
                    sc.cancelPendingTrash()
                    sc.errorMessage = msg
                    sc.toast("Cannot trash item", msg)
                }
            }
        }
    }

    Process {
        id: moveToTrashProc
        property string targetName: ""
        property string errText: ""
        stderr: StdioCollector {
            onStreamFinished: moveToTrashProc.errText = text.trim()
        }
        onExited: code => {
            if (code === 0) {
                sc.errorMessage = ""
                sc.toast("Moved to Trash", moveToTrashProc.targetName)
                sc.refresh()
            } else {
                const detail = moveToTrashProc.errText || ("Exit code " + code)
                sc.errorMessage = detail
                sc.toast("Move to Trash failed", detail)
            }
            moveToTrashProc.errText = ""
        }
    }

    Process {
        id: scanProc
        command: [
            "sh", "-c",
            "read tot used avail <<EOF\n$(df -B1 / | awk 'NR==2{print $2, $3, $4}')\nEOF\n" +
            "apps=$(du -sb /usr/bin /usr/lib/flatpak \"$HOME/.local/share/flatpak\" 2>/dev/null | awk '{s+=$1} END{print s+0}')\n" +
            "cache=$(du -sb \"$HOME/.cache\" 2>/dev/null | awk '{s+=$1} END{print s+0}')\n" +
            "printf '%s %s %s %s %s\\n' \"$tot\" \"$used\" \"$avail\" \"$apps\" \"$cache\""
        ]
        stdout: StdioCollector {
            onStreamFinished: {
                const p = text.trim().split(/\s+/)
                if (p.length >= 5) {
                    const tot = Math.max(1, parseFloat(p[0]) || 1)
                    const used = Math.max(0, parseFloat(p[1]) || 0)
                    const avail = Math.max(0, parseFloat(p[2]) || 0)
                    const apps = Math.min(used, Math.max(0, parseFloat(p[3]) || 0))
                    const cache = Math.min(Math.max(0, used - apps), Math.max(0, parseFloat(p[4]) || 0))
                    sc.totalBytes = tot
                    sc.usedBytes = used
                    sc.availBytes = avail
                    sc.appsBytes = apps
                    sc.cacheBytes = cache
                    sc.systemBytes = Math.max(0, used - apps - cache)
                    ledCanvas.requestPaint()
                }
                sc.scanning = false
            }
        }
        onExited: code => {
            if (code !== 0) sc.scanning = false
        }
    }

    Process {
        id: cleanProc
        property string outText: ""
        command: [
            "sh", "-c",
            "before=$(du -sb \"$HOME/.cache\" 2>/dev/null | awk '{print $1+0}'); " +
            "rm -rf \"$HOME/.cache/thumbnails\"/* \"$HOME/.cache/fontconfig\"/* /tmp/*.tmp 2>/dev/null || true; " +
            "after=$(du -sb \"$HOME/.cache\" 2>/dev/null | awk '{print $1+0}'); " +
            "freed=$((before - after)); [ $freed -lt 0 ] && freed=0; echo $freed"
        ]
        stdout: StdioCollector { onStreamFinished: cleanProc.outText = text.trim() }
        onExited: code => {
            if (code === 0) {
                const freed = parseFloat(cleanProc.outText) || 0
                sc.toast("Cleaned caches", freed > 0 ? ("Freed " + sc.fmtBytes(freed)) : "System already clean")
                sc.refresh()
            } else {
                sc.toast("Cache clean failed", "Exit code " + code)
            }
        }
    }

    Process {
        id: trashProc
        property string outText: ""
        command: [
            "sh", "-c",
            "before=$(du -sb \"$HOME/.local/share/Trash\" 2>/dev/null | awk '{print $1+0}'); " +
            "rm -rf \"$HOME/.local/share/Trash/files\"/* \"$HOME/.local/share/Trash/info\"/* 2>/dev/null || true; " +
            "echo $before"
        ]
        stdout: StdioCollector { onStreamFinished: trashProc.outText = text.trim() }
        onExited: code => {
            if (code === 0) {
                const freed = parseFloat(trashProc.outText) || 0
                sc.toast("Emptied Trash", freed > 0 ? ("Freed " + sc.fmtBytes(freed)) : "Trash was empty")
                sc.refresh()
            } else {
                sc.toast("Empty Trash failed", "Exit code " + code)
            }
        }
    }

    DropArea {
        anchors.fill: parent
        enabled: !sc.confirmOpen
        onEntered: sc.droppingApp = true
        onExited: sc.droppingApp = false
        onDropped: drop => {
            sc.droppingApp = false
            if (drop.urls && drop.urls.length > 0) {
                sc.requestDropPath(drop.urls[0].toString())
            }
        }
    }

    Column {
        anchors.fill: parent
        visible: !sc.confirmOpen
        spacing: 14

        // Header: Big used GB + available left; "of X GB" + circular refresh right
        Item {
            width: parent.width
            height: 40
            Column {
                anchors.left: parent.left
                spacing: 2
                Text {
                    text: sc.fmtBytes(sc.usedBytes)
                    color: "white"
                    font.family: Theme.font; font.pixelSize: 22; font.weight: Font.Bold
                    font.features: { "tnum": 1 }
                }
                Text {
                    text: sc.fmtBytes(sc.availBytes) + " available"
                    color: Qt.rgba(1, 1, 1, 0.56)
                    font.family: Theme.font; font.pixelSize: 12; font.weight: Font.Medium
                }
            }
            Row {
                anchors.right: parent.right
                anchors.top: parent.top
                spacing: 10
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "of " + sc.fmtBytes(sc.totalBytes)
                    color: Qt.rgba(1, 1, 1, 0.65)
                    font.family: Theme.font; font.pixelSize: 13; font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
                Rectangle {
                    width: 28; height: 28; radius: 14
                    color: Qt.rgba(1, 1, 1, 0.12)
                    Icon {
                        anchors.centerIn: parent; name: "refresh"; size: 14; color: "white"
                        rotation: sc.scanning ? 180 : 0
                        Behavior on rotation { enabled: !Theme.reduceMotion; NumberAnimation { duration: 400 } }
                    }
                    TapHandler { onTapped: sc.refresh() }
                }
            }
        }

        // Droppy Signature 5-row Dot-Matrix LED Storage Bar
        Rectangle {
            width: parent.width
            height: 36
            radius: 10
            color: "#111215"
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.07)
            Canvas {
                id: ledCanvas
                anchors.fill: parent
                anchors.margins: 5
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    const rows = 5
                    const step = 6
                    const cols = Math.max(10, Math.floor((width - 2) / step))
                    const dot = 3.5
                    const yOff = (height - rows * step + (step - dot)) / 2
                    const tot = Math.max(1, sc.totalBytes)
                    const appsCols = Math.max(1, Math.round(cols * (sc.appsBytes / tot)))
                    const cacheCols = Math.max(1, Math.round(cols * (sc.cacheBytes / tot)))
                    const usedCols = Math.min(cols, Math.max(appsCols + cacheCols, Math.round(cols * (sc.usedBytes / tot))))

                    for (let c = 0; c < cols; c++) {
                        for (let r = 0; r < rows; r++) {
                            let fill = "rgba(255,255,255,0.12)"
                            if (c < appsCols) {
                                fill = (r === 2 || r === 3) ? "#1f8bff" : "#0a66cc"
                            } else if (c < appsCols + cacheCols) {
                                fill = (r % 2 === 0) ? "#ff9f0a" : "#c77406"
                            } else if (c < usedCols) {
                                const hash = ((c * 31 + r * 17) % 11)
                                const alpha = hash > 7 ? 0.84 : (hash > 3 ? 0.54 : 0.30)
                                fill = "rgba(220,224,232," + alpha + ")"
                            }
                            ctx.fillStyle = fill
                            ctx.beginPath()
                            ctx.roundedRect(c * step, yOff + r * step, dot, dot, 1, 1)
                            ctx.fill()
                        }
                    }
                }
            }
        }

        // Category breakdown row: Apps (blue), Cache (orange), System (grey)
        Row {
            width: parent.width
            spacing: 0
            Item {
                width: parent.width / 3; height: 24
                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left; anchors.leftMargin: 4
                    spacing: 12
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "grid"; size: 15; color: "#0a84ff" }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: sc.fmtBytes(sc.appsBytes); color: Qt.rgba(1, 1, 1, 0.85); font.family: Theme.font; font.pixelSize: 13; font.weight: Font.Medium; font.features: { "tnum": 1 } }
                }
            }
            Item {
                width: parent.width / 3; height: 24
                Row {
                    anchors.centerIn: parent
                    spacing: 12
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "archive"; size: 15; color: "#ff9f0a" }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: sc.fmtBytes(sc.cacheBytes); color: Qt.rgba(1, 1, 1, 0.85); font.family: Theme.font; font.pixelSize: 13; font.weight: Font.Medium; font.features: { "tnum": 1 } }
                }
            }
            Item {
                width: parent.width / 3; height: 24
                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: parent.right; anchors.rightMargin: 4
                    spacing: 12
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "settings"; size: 15; color: Qt.rgba(1, 1, 1, 0.60) }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: sc.fmtBytes(sc.systemBytes); color: Qt.rgba(1, 1, 1, 0.85); font.family: Theme.font; font.pixelSize: 13; font.weight: Font.Medium; font.features: { "tnum": 1 } }
                }
            }
        }

        // Bottom row: Drop-to-Trash prompt + teal Sparkle Clean circle + dark Trash circle
        Item {
            width: parent.width
            height: 36
            Text {
                anchors.left: parent.left
                anchors.right: actionBtns.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideRight
                text: sc.errorMessage !== "" ? sc.errorMessage
                    : (sc.droppingApp ? "Release to review before moving to Trash" : "Drop a file or app to move to Trash")
                color: sc.errorMessage !== "" ? "#ff6961" : (sc.droppingApp ? "#ff9f0a" : Qt.rgba(1, 1, 1, 0.68))
                font.family: Theme.font; font.pixelSize: 12; font.weight: Font.Medium
            }
            Row {
                id: actionBtns
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 10
                Rectangle {
                    width: 36; height: 36; radius: 18
                    color: "#1a4b44"
                    border.width: 1; border.color: Qt.rgba(0.24, 0.91, 0.77, 0.32)
                    Icon { anchors.centerIn: parent; name: "sparkles"; size: 17; color: "#3ce8c5" }
                    TapHandler { onTapped: sc.cleanCaches() }
                }
                Rectangle {
                    width: 36; height: 36; radius: 18
                    color: Qt.rgba(1, 1, 1, 0.12)
                    Icon { anchors.centerIn: parent; name: "trash"; size: 16; color: Qt.rgba(1, 1, 1, 0.80) }
                    TapHandler { onTapped: sc.emptyTrash() }
                }
            }
        }
    }

    // Explicit Confirmation Dialog for dropped files (Cancel default/focused; Move to Trash via gio trash).
    Rectangle {
        id: confirmCard
        anchors.fill: parent
        visible: sc.confirmOpen
        radius: 14
        color: "#14161c"
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.18)
        focus: sc.confirmOpen
        Keys.onEscapePressed: sc.cancelPendingTrash()
        Keys.onReturnPressed: sc.cancelPendingTrash()

        Column {
            anchors { fill: parent; margins: 14 }
            spacing: 8

            Row {
                spacing: 8
                Icon { anchors.verticalCenter: parent.verticalCenter; name: "trash"; size: 16; color: "#ff9f0a" }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Move to Trash?"
                    color: "white"
                    font.family: Theme.font; font.pixelSize: 14; font.weight: Font.Bold
                }
            }

            Text {
                width: parent.width
                elide: Text.ElideMiddle
                text: sc.pendingName + " (" + sc.pendingSize + ")"
                color: Qt.rgba(1, 1, 1, 0.92)
                font.family: Theme.font; font.pixelSize: 13; font.weight: Font.DemiBold
            }

            Text {
                width: parent.width
                elide: Text.ElideMiddle
                text: sc.pendingPath
                color: Qt.rgba(1, 1, 1, 0.62)
                font.family: Theme.mono; font.pixelSize: 11; font.weight: Font.Normal
            }

            Item { width: 1; height: 6 }

            Row {
                anchors.right: parent.right
                spacing: 10

                // Cancel is default & visually emphasized as safe choice
                Rectangle {
                    width: 88; height: 30; radius: 15
                    color: "#2c2f3a"
                    border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.34)
                    Text {
                        anchors.centerIn: parent; text: "Cancel"; color: "white"
                        font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold
                    }
                    TapHandler { onTapped: sc.cancelPendingTrash() }
                }

                Rectangle {
                    width: 118; height: 30; radius: 15
                    color: "#d9382e"
                    Text {
                        anchors.centerIn: parent; text: "Move to Trash"; color: "white"
                        font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold
                    }
                    TapHandler { onTapped: sc.confirmPendingTrash() }
                }
            }
        }
    }
}

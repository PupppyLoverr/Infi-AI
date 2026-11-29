import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import Quickshell.Hyprland

// Cupertino Session Agent confirmation panels: Log Out, Restart, Shut Down, and
// Power Key dialog with a 60-second automatic countdown, real Hyprland 0.57
// logout dispatch, and persistent Reopen Windows save + startup restore.
Scope {
    id: sa
    required property var shell
    // "" | "logout" | "restart" | "shutdown" | "power"
    property string mode: ""
    property int countdown: 60
    property bool reopenWindows: true
    property var pendingReopenApps: []
    property bool reopenConsumed: false

    readonly property var safeFallbackBins: ({
        "solyra-files": true,
        "solyra-term": true,
        "solyra-settings": true,
        "firefox": true,
        "mpv": true
    })

    // Consume ~/.local/share/solyra/reopen-windows.json once on startup.
    FileView {
        id: reopenFile
        path: Theme.home + "/.local/share/solyra/reopen-windows.json"
        onLoaded: {
            if (sa.reopenConsumed) return
            sa.reopenConsumed = true
            try {
                const parsed = JSON.parse(text())
                if (Array.isArray(parsed) && parsed.length > 0) {
                    const clean = []
                    for (let i = 0; i < parsed.length && clean.length < 8; i++) {
                        const id = String(parsed[i] || "").trim()
                        if (/^[a-zA-Z0-9._-]{1,80}$/.test(id)) clean.push(id)
                    }
                    // Consume immediately so a crashing app can never trigger a launch loop.
                    Quickshell.execDetached(["rm", "-f", Theme.home + "/.local/share/solyra/reopen-windows.json"])
                    if (clean.length > 0) {
                        sa.pendingReopenApps = clean
                        reopenTimer.restart()
                    }
                }
            } catch (e) {}
        }
    }

    Timer {
        id: reopenTimer
        interval: 1800
        repeat: false
        onTriggered: {
            const apps = sa.pendingReopenApps || []
            sa.pendingReopenApps = []
            const running = {}
            for (const w of ToplevelManager.toplevels.values) {
                if (w && w.appId) running[String(w.appId).toLowerCase()] = true
            }
            for (let i = 0; i < apps.length; i++) {
                const id = apps[i]
                if (running[id.toLowerCase()]) continue
                const entry = DesktopEntries.byId(id) || DesktopEntries.heuristicLookup(id)
                if (entry) entry.execute()
                else if (sa.safeFallbackBins[id]) Quickshell.execDetached([id])
            }
        }
    }

    function open(kind) {
        mode = kind || ""
        countdown = 60
        if (mode !== "") tick.restart()
        else tick.stop()
    }

    function persistReopenList() {
        if (reopenWindows) {
            const seen = {}
            const apps = []
            for (const w of ToplevelManager.toplevels.values) {
                const id = w && w.appId ? String(w.appId).trim() : ""
                if (id && !seen[id] && /^[a-zA-Z0-9._-]{1,80}$/.test(id)) {
                    seen[id] = true
                    apps.push(id)
                }
            }
            Quickshell.execDetached([
                "sh", "-c",
                "mkdir -p \"$HOME/.local/share/solyra\" && printf '%s' \"$1\" > \"$HOME/.local/share/solyra/reopen-windows.json\"",
                "sh", JSON.stringify(apps)
            ])
        } else {
            Quickshell.execDetached(["rm", "-f", Theme.home + "/.local/share/solyra/reopen-windows.json"])
        }
    }

    function execute(kind) {
        const k = kind || mode
        open("")
        if (k === "logout" || k === "restart" || k === "shutdown") persistReopenList()
        if (k === "logout") Hyprland.dispatch("hl.dsp.exit()")
        else if (k === "restart") Quickshell.execDetached(["systemctl", "reboot"])
        else if (k === "shutdown") Quickshell.execDetached(["systemctl", "poweroff"])
        else if (k === "sleep") Quickshell.execDetached(["systemctl", "suspend"])
    }

    Timer {
        id: tick
        interval: 1000
        repeat: true
        onTriggered: {
            if (sa.mode === "") { stop(); return }
            if (sa.countdown <= 1) sa.execute(sa.mode === "power" ? "shutdown" : sa.mode)
            else sa.countdown -= 1
        }
    }

    Loader {
        active: sa.mode !== ""
        sourceComponent: PanelWindow {
            anchors { top: true; bottom: true; left: true; right: true }
            exclusionMode: ExclusionMode.Ignore
            color: Qt.rgba(0, 0, 0, 0.28)
            WlrLayershell.layer: WlrLayer.Overlay
            WlrLayershell.namespace: Theme.layerNamespace("solyra-session-agent", "overlays")
            WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive

            MouseArea { anchors.fill: parent; onClicked: sa.open("") }

            Item {
                id: card
                anchors.centerIn: parent
                width: 340
                height: sa.mode === "power" ? 210 : 236
                focus: true
                Component.onCompleted: forceActiveFocus()
                Keys.onEscapePressed: sa.open("")
                Keys.onReturnPressed: if (sa.mode !== "power") sa.execute(sa.mode)
                Keys.onEnterPressed: if (sa.mode !== "power") sa.execute(sa.mode)

                Glass { anchors.fill: parent; surface: "overlays"; kind: "elevated"; r: 22 }

                Column {
                    anchors { fill: parent; margins: 22 }
                    spacing: 12

                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 48; height: 48; radius: 24
                        color: Qt.rgba(1, 1, 1, 0.14)
                        Icon {
                            anchors.centerIn: parent
                            name: sa.mode === "restart" ? "refresh" : (sa.mode === "logout" ? "close" : "lock")
                            size: 22
                        }
                    }

                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: sa.mode === "logout"
                            ? "Are you sure you want to log out now?"
                            : sa.mode === "restart"
                            ? "Are you sure you want to restart your computer now?"
                            : "Are you sure you want to shut down your computer now?"
                        color: Theme.ink
                        font.family: Theme.font; font.pixelSize: 14; font.weight: Theme.wTitle
                    }

                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: "If you do nothing, the system will "
                            + (sa.mode === "logout" ? "log out" : sa.mode === "restart" ? "restart" : "shut down")
                            + " automatically in " + sa.countdown + " seconds."
                        color: Theme.ink2
                        font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                    }

                    Item {
                        visible: sa.mode !== "power"
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: reopenRow.implicitWidth; height: 22
                        Row {
                            id: reopenRow
                            anchors.centerIn: parent
                            spacing: 8
                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                width: 16; height: 16; radius: 4
                                color: sa.reopenWindows ? "#0a84ff" : Qt.rgba(1, 1, 1, 0.14)
                                border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.24)
                                Icon { visible: sa.reopenWindows; anchors.centerIn: parent; name: "check"; size: 11; color: "white" }
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Reopen windows when logging back in"
                                color: Theme.ink
                                font.family: Theme.font; font.pixelSize: 12; font.weight: Theme.wBody
                            }
                        }
                        MouseArea { anchors.fill: parent; onClicked: sa.reopenWindows = !sa.reopenWindows }
                    }

                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 10
                        Rectangle {
                            width: sa.mode === "power" ? 74 : 126; height: 30; radius: 15
                            color: Qt.rgba(1, 1, 1, Theme.dark ? 0.14 : 0.22)
                            Text { anchors.centerIn: parent; text: "Cancel"; color: Theme.ink; font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wBody }
                            MouseArea { anchors.fill: parent; onClicked: sa.open("") }
                        }
                        Rectangle {
                            visible: sa.mode === "power"
                            width: 74; height: 30; radius: 15
                            color: Qt.rgba(1, 1, 1, Theme.dark ? 0.14 : 0.22)
                            Text { anchors.centerIn: parent; text: "Restart"; color: Theme.ink; font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wBody }
                            MouseArea { anchors.fill: parent; onClicked: sa.execute("restart") }
                        }
                        Rectangle {
                            width: sa.mode === "power" ? 96 : 126; height: 30; radius: 15
                            color: "#0a84ff"
                            Text {
                                anchors.centerIn: parent
                                text: sa.mode === "logout" ? "Log Out" : sa.mode === "restart" ? "Restart" : "Shut Down"
                                color: "white"; font.family: Theme.font; font.pixelSize: 13; font.weight: Theme.wTitle
                            }
                            MouseArea { anchors.fill: parent; onClicked: sa.execute(sa.mode === "power" ? "shutdown" : sa.mode) }
                        }
                    }
                }
            }
        }
    }
}

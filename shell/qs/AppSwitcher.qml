import QtQuick
import Quickshell
import Quickshell.Wayland
import Quickshell.Hyprland

// Cupertino Application Switcher (Alt+Tab / Shift+Tab): centered frosted glass
// pill with 56px icons, rounded selection highlight, bold active app name, and
// Hyprland 0.57 Lua window focus (with direct app launch fallback).
Scope {
    id: sw
    required property var shell
    property bool open: false
    property int selectedIndex: 0

    readonly property var apps: {
        const seen = {}
        const out = []
        const list = Hyprland.toplevels ? Hyprland.toplevels.values : []
        for (let i = 0; i < list.length; i++) {
            const t = list[i]
            if (!t) continue
            const cls = (t.wayland && t.wayland.appId)
                ? t.wayland.appId
                : ((t.lastIpcObject && t.lastIpcObject.class) ? t.lastIpcObject.class : (t.title || "App"))
            const key = cls.toLowerCase()
            if (seen[key]) continue
            seen[key] = true
            out.push({
                label: key.indexOf("files") >= 0 ? "Finder"
                    : key.indexOf("term") >= 0 ? "Terminal"
                    : key.indexOf("firefox") >= 0 ? "Firefox"
                    : key.indexOf("settings") >= 0 ? "Settings"
                    : cls,
                icon: key.indexOf("files") >= 0 ? "folder"
                    : key.indexOf("term") >= 0 ? "terminal"
                    : key.indexOf("settings") >= 0 ? "settings"
                    : "desktop",
                address: t.address || "",
                cmd: ""
            })
        }
        if (out.length === 0) {
            out.push({ label: "Finder", icon: "folder", address: "", cmd: "solyra-files" })
            out.push({ label: "Terminal", icon: "terminal", address: "", cmd: "solyra-term" })
            out.push({ label: "Settings", icon: "settings", address: "", cmd: "solyra-settings" })
        }
        return out
    }

    function show(on) {
        if (on && open && apps.length > 0) {
            selectedIndex = (selectedIndex + 1) % apps.length
            return
        }
        open = !!on
        if (open) selectedIndex = apps.length > 1 ? 1 : 0
    }

    function step(delta) {
        if (apps.length === 0) return
        selectedIndex = (selectedIndex + delta + apps.length) % apps.length
    }

    function activate(idx) {
        if (apps.length === 0) { open = false; return }
        const i = Math.max(0, Math.min(apps.length - 1, idx))
        const item = apps[i]
        open = false
        if (!item) return
        if (item.address) {
            const addr = String(item.address).replace(/^0x/i, "")
            if (/^[0-9a-fA-F]{1,16}$/.test(addr)) {
                Hyprland.dispatch("hl.dsp.focus({ window = 'address:0x" + addr + "' })")
            }
        } else if (item.cmd) {
            Quickshell.execDetached([item.cmd])
        }
    }

    Loader {
        active: sw.open
        sourceComponent: PanelWindow {
            anchors { top: true; bottom: true; left: true; right: true }
            exclusionMode: ExclusionMode.Ignore
            color: "transparent"
            WlrLayershell.layer: WlrLayer.Overlay
            WlrLayershell.namespace: Theme.layerNamespace("solyra-switcher", "overlays")
            WlrLayershell.keyboardFocus: WlrKeyboardFocus.Exclusive

            MouseArea { anchors.fill: parent; onClicked: sw.open = false }

            Item {
                anchors.centerIn: parent
                width: Math.max(240, row.implicitWidth + 36)
                height: 132
                focus: true
                Component.onCompleted: forceActiveFocus()
                Keys.onEscapePressed: sw.open = false
                Keys.onLeftPressed: sw.step(-1)
                Keys.onRightPressed: sw.step(1)
                Keys.onTabPressed: sw.step(1)
                Keys.onBacktabPressed: sw.step(-1)
                Keys.onReturnPressed: sw.activate(sw.selectedIndex)
                Keys.onEnterPressed: sw.activate(sw.selectedIndex)
                Keys.onReleased: event => {
                    if (event.key === Qt.Key_Alt && sw.open) {
                        sw.activate(sw.selectedIndex)
                        event.accepted = true
                    }
                }

                Glass { anchors.fill: parent; surface: "overlays"; decorSurface: "switcher"; kind: "dock"; r: 24 }

                Row {
                    id: row
                    anchors.centerIn: parent
                    spacing: 12
                    Repeater {
                        model: sw.apps
                        Item {
                            required property var modelData
                            required property int index
                            width: 88; height: 98
                            Rectangle {
                                anchors.fill: parent
                                radius: 16
                                color: sw.selectedIndex === index ? Qt.rgba(1, 1, 1, 0.18) : "transparent"
                                border.width: sw.selectedIndex === index ? 1 : 0
                                border.color: Qt.rgba(1, 1, 1, 0.28)
                            }
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: 12; width: 56; height: 56; radius: 14
                                color: Qt.rgba(1, 1, 1, 0.12)
                                Icon { anchors.centerIn: parent; name: modelData.icon; size: 30 }
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: 74; width: 82
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                                text: modelData.label
                                color: "white"
                                font.family: Theme.font; font.pixelSize: 12
                                font.weight: sw.selectedIndex === index ? Theme.wTitle : Theme.wBody
                            }
                            MouseArea {
                                anchors.fill: parent
                                hoverEnabled: true
                                onEntered: sw.selectedIndex = index
                                onClicked: sw.activate(index)
                            }
                        }
                    }
                }
            }
        }
    }
}

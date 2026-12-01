import QtQuick
import QtQuick.Effects
import Quickshell.Io

// A surface's decoration layer: an optional QML scene (an animated forest,
// falling snow, a gradient…) written by Settings or an AI agent to
// ~/.config/solyra/decor/<surface>.qml and loaded live. It sits under the
// surface's content, is clipped to the surface's shape, never takes input,
// and fades in. solyra-control only accepts decorations that import plain
// QtQuick modules (no processes, files or network) and that parse.
//
// The file is read as text and compiled fresh on every change, so a new
// decoration shows at once (a file URL would hit Qt's component cache).
Item {
    id: d
    property string surface: ""
    property real r: 0
    property var scene: null
    readonly property int rev: (Theme.decor || {})[surface] || 0
    readonly property bool wanted: surface !== "" && rev > 0 && !Theme.reduceTransparency
    anchors.fill: parent
    clip: true
    visible: scene !== null
    opacity: Theme.tok(surface, "decorOpacity", 1.0)

    function clear() { if (scene) { scene.destroy(); scene = null } }
    function build(src) {
        clear()
        if (!wanted || !src) return
        try {
            scene = Qt.createQmlObject(src, holder, "decor/" + surface + "-" + rev + ".qml")
            if (scene) scene.anchors.fill = holder
        } catch (e) {
            console.warn("decor: failed to load", surface, e && e.qmlErrors ? JSON.stringify(e.qmlErrors) : e)
            scene = null
        }
    }
    onRevChanged: wanted ? file.reload() : clear()
    onWantedChanged: wanted ? file.reload() : clear()

    FileView {
        id: file
        path: d.wanted ? Theme.home + "/.config/solyra/decor/" + d.surface + ".qml" : ""
        watchChanges: true
        onFileChanged: reload()
        onLoaded: d.build(text())
        onLoadFailed: d.clear()
    }
    Item {
        id: holder
        anchors.fill: parent
        opacity: d.scene ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.ms(400) } }
    }
    // Clip to the surface's rounded shape.
    layer.enabled: visible && d.r > 0
    layer.effect: MultiEffect { maskEnabled: true; maskSource: mask }
    Rectangle { id: mask; anchors.fill: parent; radius: d.r; visible: false; layer.enabled: true }
    // Decorations are purely visual: swallow nothing.
    enabled: false
}

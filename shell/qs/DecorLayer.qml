import QtQuick
import QtQuick.Effects

// A surface's decoration layer: an optional QML scene (an animated forest,
// falling snow, a gradient…) written by Settings or an AI agent to
// ~/.config/solyra/decor/<surface>.qml and loaded live. It sits under the
// surface's content, is clipped to the surface's shape, never takes input,
// and fades in. solyra-control only accepts decorations that import plain
// QtQuick modules (no processes, files or network) and that parse.
Item {
    id: d
    property string surface: ""
    property real r: 0
    anchors.fill: parent
    clip: true
    visible: loader.status === Loader.Ready
    opacity: Theme.tok(surface, "decorOpacity", 1.0)
    Loader {
        id: loader
        anchors.fill: parent
        asynchronous: true
        active: d.surface !== "" && Theme.decorUrl(d.surface) !== "" && !Theme.reduceTransparency
        source: active ? Theme.decorUrl(d.surface) : ""
        opacity: status === Loader.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.ms(400) } }
        onStatusChanged: if (status === Loader.Error) console.warn("decor: failed to load", d.surface)
    }
    // Clip to the surface's rounded shape.
    layer.enabled: visible && d.r > 0
    layer.effect: MultiEffect { maskEnabled: true; maskSource: mask }
    Rectangle { id: mask; anchors.fill: parent; radius: d.r; visible: false; layer.enabled: true }
    // Decorations are purely visual: swallow nothing.
    enabled: false
}

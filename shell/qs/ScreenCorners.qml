import QtQuick
import QtQuick.Shapes
import Quickshell
import Quickshell.Wayland

// Rounded screen corners, as a MacBook's display has: four black corner
// arcs over everything. The window is click-through except for two 3 px
// hot-corner zones at the bottom (Mission Control, Control Center), which
// live here so they cost no windows of their own.
PanelWindow {
    id: c
    property var screenModel
    property var shell
    screen: screenModel
    anchors { top: true; bottom: true; left: true; right: true }
    exclusionMode: ExclusionMode.Ignore
    color: "transparent"
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.namespace: "solyra-corners"
    mask: Region {
        Region { item: hotLeft }
        Region { item: hotRight }
    }
    readonly property real r: 12

    component Corner: Shape {
        property int rot: 0
        width: c.r; height: c.r
        rotation: rot
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: "black"; strokeWidth: 0
            startX: 0; startY: 0
            PathLine { x: c.r; y: 0 }
            PathArc { x: 0; y: c.r; radiusX: c.r; radiusY: c.r; direction: PathArc.Counterclockwise }
            PathLine { x: 0; y: 0 }
        }
    }
    Corner { x: 0; y: 0; rot: 0 }
    Corner { x: c.width - c.r; y: 0; rot: 90 }
    Corner { x: c.width - c.r; y: c.height - c.r; rot: 180 }
    Corner { x: 0; y: c.height - c.r; rot: 270 }

    // Hot corners: hold the pointer in a bottom corner for a moment.
    component HotCorner: Item {
        id: hcItem
        signal fired()
        width: Theme.hotCorners ? 3 : 0; height: width
        HoverHandler { id: hov; onHoveredChanged: if (hovered) hold.restart(); else hold.stop() }
        Timer { id: hold; interval: 280; onTriggered: if (hov.hovered) hcItem.fired() }
    }
    HotCorner { id: hotLeft; x: 0; y: c.height - height; onFired: if (c.shell) c.shell.toggleOverview() }
    HotCorner { id: hotRight; x: c.width - width; y: c.height - height; onFired: if (c.shell) c.shell.control() }
}

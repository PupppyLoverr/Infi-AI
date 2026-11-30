import QtQuick
import QtQuick.Shapes
import Quickshell
import Quickshell.Wayland

// Rounded screen corners, as a MacBook's display has: four black corner
// arcs over everything, click-through (an empty input region). Each corner is
// its own 12×12 surface; one full-screen transparent surface would hold
// whole-screen buffers in memory just to paint four arcs.
Scope {
    id: c
    property var screenModel
    readonly property real r: 12

    component CornerWindow: PanelWindow {
        id: w
        property bool atTop: true
        property bool atLeft: true
        screen: c.screenModel
        anchors { top: w.atTop; bottom: !w.atTop; left: w.atLeft; right: !w.atLeft }
        implicitWidth: c.r
        implicitHeight: c.r
        exclusionMode: ExclusionMode.Ignore
        color: "transparent"
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.namespace: "solyra-corners"
        mask: Region {}
        Shape {
            anchors.fill: parent
            rotation: w.atTop ? (w.atLeft ? 0 : 90) : (w.atLeft ? 270 : 180)
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                fillColor: "black"; strokeWidth: 0
                startX: 0; startY: 0
                PathLine { x: c.r; y: 0 }
                PathArc { x: 0; y: c.r; radiusX: c.r; radiusY: c.r; direction: PathArc.Counterclockwise }
                PathLine { x: 0; y: 0 }
            }
        }
    }
    CornerWindow { atTop: true; atLeft: true }
    CornerWindow { atTop: true; atLeft: false }
    CornerWindow { atTop: false; atLeft: false }
    CornerWindow { atTop: false; atLeft: true }
}

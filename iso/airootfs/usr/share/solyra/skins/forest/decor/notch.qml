import QtQuick
import QtQuick.Shapes
import QtQuick.Particles

// Forest skin, notch layer: a tiny ridge of pines scrolling along the bottom
// edge of the island and a few fireflies. Stays subtle so text reads.
Item {
    id: root
    anchors.fill: parent
    Item {
        id: strip
        width: root.width * 2
        height: Math.min(root.height, 26)
        anchors.bottom: parent.bottom
        Row {
            Repeater {
                model: Math.ceil(strip.width / 9) + 1
                Shape {
                    required property int index
                    readonly property real h: strip.height * (0.45 + (index * 29 % 50) / 100)
                    width: 9; height: strip.height
                    ShapePath {
                        strokeWidth: 0
                        fillColor: "#5a2f7a4a"
                        startX: 4.5; startY: height - h
                        PathLine { x: 9; y: height }
                        PathLine { x: 0; y: height }
                        PathLine { x: 4.5; y: height - h }
                    }
                }
            }
        }
        NumberAnimation on x { from: 0; to: -root.width; duration: 60000; loops: Animation.Infinite }
    }
    ParticleSystem { id: sys }
    ImageParticle {
        system: sys
        source: "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' width='8' height='8'><circle cx='4' cy='4' r='2' fill='white'/></svg>"
        color: "#d9ff9a"
        entryEffect: ImageParticle.Fade
    }
    Emitter {
        system: sys
        anchors.fill: parent
        emitRate: root.height > 40 ? 3 : 1; lifeSpan: 4000
        size: 5; sizeVariation: 3
        velocity: AngleDirection { angle: 270; angleVariation: 80; magnitude: 6 }
    }
}

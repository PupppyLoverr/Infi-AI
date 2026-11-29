import QtQuick
import QtQuick.Shapes
import QtQuick.Particles

// Forest skin, desktop layer: three ridges of pine silhouettes that drift at
// different speeds (parallax), a mist band, and fireflies. GPU-only
// animations, no timers.
Item {
    id: root
    anchors.fill: parent

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#26061410" }
            GradientStop { position: 0.55; color: "#00000000" }
            GradientStop { position: 1.0; color: "#c0061209" }
        }
    }

    component Ridge: Item {
        id: ridge
        property color tone: "#0b1a12"
        property real treeH: 140
        property int seed: 1
        property int period: 90000
        width: root.width * 2
        height: treeH * 1.3
        anchors.bottom: parent.bottom
        Row {
            id: row
            Repeater {
                model: Math.ceil(ridge.width / (ridge.treeH * 0.42)) + 1
                Shape {
                    required property int index
                    readonly property real h: ridge.treeH * (0.62 + ((index * 37 + ridge.seed * 11) % 40) / 100)
                    width: ridge.treeH * 0.42
                    height: ridge.height
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeWidth: 0
                        fillColor: ridge.tone
                        startX: width / 2; startY: height - h
                        PathLine { x: width * 0.78; y: height - h * 0.66 }
                        PathLine { x: width * 0.64; y: height - h * 0.66 }
                        PathLine { x: width * 0.92; y: height - h * 0.34 }
                        PathLine { x: width * 0.70; y: height - h * 0.34 }
                        PathLine { x: width * 1.0; y: height }
                        PathLine { x: 0; y: height }
                        PathLine { x: width * 0.30; y: height - h * 0.34 }
                        PathLine { x: width * 0.08; y: height - h * 0.34 }
                        PathLine { x: width * 0.36; y: height - h * 0.66 }
                        PathLine { x: width * 0.22; y: height - h * 0.66 }
                        PathLine { x: width / 2; y: height - h }
                    }
                }
            }
        }
        NumberAnimation on x { from: 0; to: -root.width; duration: ridge.period; loops: Animation.Infinite }
    }

    Ridge { tone: "#3a173a2a"; treeH: root.height * 0.30; seed: 3; period: 240000 }
    Rectangle {
        width: parent.width; height: parent.height * 0.18
        anchors.bottom: parent.bottom; anchors.bottomMargin: parent.height * 0.10
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#00d8f0e0" }
            GradientStop { position: 0.5; color: "#26d8f0e0" }
            GradientStop { position: 1.0; color: "#00d8f0e0" }
        }
        SequentialAnimation on opacity {
            loops: Animation.Infinite
            NumberAnimation { to: 0.5; duration: 7000; easing.type: Easing.InOutSine }
            NumberAnimation { to: 1.0; duration: 7000; easing.type: Easing.InOutSine }
        }
    }
    Ridge { tone: "#a80c2216"; treeH: root.height * 0.24; seed: 7; period: 150000 }
    Ridge { tone: "#f2050d08"; treeH: root.height * 0.18; seed: 13; period: 90000 }

    ParticleSystem { id: sys }
    ImageParticle {
        system: sys
        source: "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16'><circle cx='8' cy='8' r='3' fill='white'/></svg>"
        color: "#d9ff9a"
        colorVariation: 0.15
        alpha: 0.0
        entryEffect: ImageParticle.Fade
    }
    Emitter {
        system: sys
        width: parent.width; height: parent.height * 0.45
        anchors.bottom: parent.bottom
        emitRate: 6; lifeSpan: 6000; lifeSpanVariation: 2000
        size: 10; sizeVariation: 6
        velocity: AngleDirection { angle: 270; angleVariation: 60; magnitude: 14; magnitudeVariation: 10 }
    }
    Wander { system: sys; xVariance: 40; pace: 30 }
}

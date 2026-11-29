import QtQuick

// Forest skin, top bar: a faint green dusk wash with a slow breathing glow.
Rectangle {
    anchors.fill: parent
    gradient: Gradient {
        orientation: Gradient.Horizontal
        GradientStop { position: 0.0; color: "#2a0e3a22" }
        GradientStop { position: 0.5; color: "#100e3a22" }
        GradientStop { position: 1.0; color: "#2a0e3a22" }
    }
    SequentialAnimation on opacity {
        loops: Animation.Infinite
        NumberAnimation { to: 0.6; duration: 6000; easing.type: Easing.InOutSine }
        NumberAnimation { to: 1.0; duration: 6000; easing.type: Easing.InOutSine }
    }
}

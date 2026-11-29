import QtQuick
import Quickshell
import Quickshell.Wayland

// The rotating greeting over the desktop: once when the session starts and,
// shorter, as "welcome back" after unlocking. Each shows the next greeting in
// the rotation (Greetings.next()), is skipped by any key or click, and never
// holds up the desktop underneath (it is drawn over a desktop already running).
PanelWindow {
    id: w
    property bool welcomeBack: false
    property var current: null
    visible: false
    anchors { top: true; bottom: true; left: true; right: true }
    exclusionMode: ExclusionMode.Ignore
    color: "transparent"
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.namespace: "nexiloop-greeting"
    WlrLayershell.keyboardFocus: visible ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None

    function show(back) {
        welcomeBack = back
        current = Greetings.next()
        visible = true
        g.opacity = 1
        g.duration = back ? 2200 : 3500
        g.play()
    }
    function playCurrent() { g.opacity = 1; g.duration = 3500; g.play() }
    Greeting {
        id: g
        anchors.fill: parent
        greeting: w.current || Greetings.all[0]
        onDone: hold.restart()
        Behavior on opacity { NumberAnimation { duration: Theme.ms(450) } }
    }
    Timer { id: hold; interval: w.welcomeBack ? 300 : 700; onTriggered: { g.opacity = 0; hide.restart() } }
    Timer { id: hide; interval: Theme.ms(460) + 10; onTriggered: w.visible = false }
}

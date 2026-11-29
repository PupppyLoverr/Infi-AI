pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io

// Solyra's look, shared by every surface. One glass value runs from ultra
// clear (0) to fully tinted (100); Reduce Transparency forces it opaque.
// Settings live in ~/.config/solyra/look.json and apply live.
Singleton {
    id: root

    property real glass: 35
    property bool reduceMotion: false
    property bool reduceTransparency: false
    property bool showBorders: false
    property bool dark: true
    property bool autoArrange: false
    property bool hideNotch: false
    property bool hotCorners: true         // bottom-left: Mission Control; bottom-right: desktop widgets peek
    property bool widgets: false            // desktop widgets (clock, calendar, weather)
    property bool nightShift: false        // warm display (hyprsunset)
    property bool dockMagnify: true        // macOS spring-damped Dock wave magnification
    property bool dockAutohide: false      // auto-hide Dock when pointer leaves
    property string layoutStyle: "macos"   // "macos" (default) | "unity" (left dock) | "taskbar" (bottom unified) | "minimal"
    // Material contract:
    //   normal  = dense, calm translucent colour with no optical rim
    //   acrylic = wallpaper-tinted frost with a quiet hairline
    //   glass   = Golden Gate / Cupertino optical glass with specular lines
    // Per-surface values can be "system" to follow materialMode. The Notch is
    // intentionally independent so a black hardware island can coexist with
    // a glass or acrylic desktop.
    property string materialMode: "glass"
    property string barMaterial: "system"
    property string dockMaterial: "system"
    property string controlCenterMaterial: "system"
    property string notchMaterial: "normal"
    property bool topBarVisible: true
    property string wallpaperPath: ""      // empty = ~/.config/solyra/wallpaper.jpg (fallback .png)

    function validMaterial(value, notch) {
        const v = String(value || "").toLowerCase()
        if (v === "solid") return "normal"
        if (v === "clear") return "acrylic"
        if (v === "normal" || v === "acrylic" || v === "glass") return v
        if (notch && v === "frosted") return v
        return "system"
    }
    function materialFor(surface) {
        let chosen = "system"
        if (surface === "bar") chosen = validMaterial(barMaterial, false)
        else if (surface === "dock") chosen = validMaterial(dockMaterial, false)
        else if (surface === "control") chosen = validMaterial(controlCenterMaterial, false)
        else if (surface === "notch") chosen = validMaterial(notchMaterial, true)
        if (chosen === "system") chosen = validMaterial(materialMode, false)
        return chosen === "system" ? "glass" : chosen
    }

    // Tint alpha over the compositor's blur. Even at "ultra clear" the
    // floor keeps text readable (tested in tools/contrast).
    readonly property real tint: reduceTransparency ? 0.94 : 0.12 + glass / 100 * 0.78
    readonly property color glassFill: dark ? Qt.rgba(0.10, 0.10, 0.12, tint) : Qt.rgba(0.97, 0.97, 0.98, tint)
    readonly property color glassHi: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.55)
    readonly property color rim: showBorders ? (dark ? "#b0ffffff" : "#90000000") : (dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.10))
    readonly property color ink: dark ? "#f5f5f7" : "#1d1d1f"
    readonly property color ink2: dark ? Qt.rgba(1, 1, 1, 0.62) : Qt.rgba(0, 0, 0, 0.55)
    readonly property color ink3: dark ? Qt.rgba(1, 1, 1, 0.38) : Qt.rgba(0, 0, 0, 0.32)
    readonly property color accent: "#0a84ff"
    readonly property color fill: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.06)
    // Unified Solyra design-token contract (shared across Shell, Terminal, and Cupertino Finder)
    readonly property int rWindow: 24         // top-level app windows
    readonly property int rPanel: 22          // floating panels & Control Center tiles
    readonly property int rDock: 20           // Dock capsule
    readonly property int rCard: 14           // inner cards, sliders, list tiles
    readonly property int spUnit: 8           // base spacing grid
    readonly property int radius: 16          // legacy alias for inner controls
    readonly property color glassObsidian: Qt.rgba(0.05, 0.06, 0.08, reduceTransparency ? 0.96 : 0.82)
    readonly property color glassModule: dark ? Qt.rgba(0.09, 0.10, 0.13, reduceTransparency ? 0.94 : 0.42) : Qt.rgba(0.96, 0.96, 0.98, reduceTransparency ? 0.94 : 0.58)
    readonly property color glassElevated: dark ? Qt.rgba(0.14, 0.15, 0.19, reduceTransparency ? 0.96 : 0.62) : Qt.rgba(0.98, 0.98, 1.0, reduceTransparency ? 0.96 : 0.72)
    readonly property string font: "Geist"
    readonly property string mono: "Geist Mono"
    readonly property int wBody: Font.Medium
    readonly property int wTitle: Font.DemiBold
    readonly property int wBold: Font.Bold

    // Apple's island springs (Droppy uses response 0.24–0.4, damping 0.8):
    // QML SpringAnimation equivalents, or instant under Reduce Motion.
    readonly property real springOpen: 4.6
    readonly property real dampOpen: 0.40
    readonly property real springClose: 6.2
    readonly property real dampClose: 0.54
    function ms(v) { return reduceMotion ? 0 : v }

    readonly property string home: Quickshell.env("HOME")
    readonly property string iconDir: Qt.resolvedUrl("icons/")
    function icon(name) { return iconDir + name + ".svg" }

    FileView {
        id: file
        path: root.home + "/.config/solyra/look.json"
        watchChanges: true
        onFileChanged: reload()
        onLoaded: {
            try {
                const j = JSON.parse(text())
                if (j.glass !== undefined) root.glass = j.glass
                if (j.reduceMotion !== undefined) root.reduceMotion = j.reduceMotion
                if (j.reduceTransparency !== undefined) root.reduceTransparency = j.reduceTransparency
                if (j.showBorders !== undefined) root.showBorders = j.showBorders
                if (j.dark !== undefined) root.dark = j.dark
                if (j.autoArrange !== undefined) root.autoArrange = j.autoArrange
                if (j.hideNotch !== undefined) root.hideNotch = j.hideNotch
                if (j.hotCorners !== undefined) root.hotCorners = j.hotCorners
                if (j.widgets !== undefined) root.widgets = j.widgets
                if (j.nightShift !== undefined) root.nightShift = j.nightShift
                if (j.dockMagnify !== undefined) root.dockMagnify = j.dockMagnify
                if (j.dockAutohide !== undefined) root.dockAutohide = j.dockAutohide
                if (j.layoutStyle !== undefined) root.layoutStyle = j.layoutStyle
                if (j.materialMode !== undefined) root.materialMode = root.validMaterial(j.materialMode, false)
                if (j.barMaterial !== undefined) root.barMaterial = root.validMaterial(j.barMaterial, false)
                if (j.dockMaterial !== undefined) root.dockMaterial = root.validMaterial(j.dockMaterial, false)
                if (j.controlCenterMaterial !== undefined) root.controlCenterMaterial = root.validMaterial(j.controlCenterMaterial, false)
                if (j.notchMaterial !== undefined) root.notchMaterial = root.validMaterial(j.notchMaterial, true)
                if (j.topBarVisible !== undefined) root.topBarVisible = !!j.topBarVisible
                if (j.wallpaperPath !== undefined) root.wallpaperPath = j.wallpaperPath
            } catch (e) {}
        }
    }

    function save() {
        file.setText(JSON.stringify({
            glass: glass, reduceMotion: reduceMotion, reduceTransparency: reduceTransparency,
            showBorders: showBorders, dark: dark, autoArrange: autoArrange, hideNotch: hideNotch,
            hotCorners: hotCorners, widgets: widgets, nightShift: nightShift,
            dockMagnify: dockMagnify, dockAutohide: dockAutohide, layoutStyle: layoutStyle,
            materialMode: materialMode, barMaterial: barMaterial, dockMaterial: dockMaterial,
            controlCenterMaterial: controlCenterMaterial, notchMaterial: notchMaterial,
            topBarVisible: topBarVisible, wallpaperPath: wallpaperPath
        }, null, 2))
    }
}

pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io

// Solyra's unified appearance & material state, shared live by every surface.
// Supports three genuine rendering modes ("normal" | "acrylic" | "glass") both
// globally and via per-component overrides (topBar, dock, controlCenter, finder,
// notch, overlays). Persisted atomically in ~/.config/solyra/look.json.
Singleton {
    id: root

    // Global rendering mode: "normal" | "acrylic" | "glass"
    property string appearanceMode: "glass"
    // Per-component overrides: "inherit" | "normal" | "acrylic" | "glass"
    property var componentAppearance: ({
        topBar: "inherit",
        dock: "inherit",
        controlCenter: "inherit",
        finder: "inherit",
        notch: "inherit",
        overlays: "inherit"
    })

    property real glass: 35
    property real refractionIntensity: 100
    property real blurIntensity: 100
    property bool reduceMotion: false
    property bool reduceTransparency: false
    property bool increasedContrast: false
    property bool showBorders: false
    property bool dark: true
    property string accentName: "blue"
    property bool autoArrange: false
    property bool hideNotch: false
    property bool hotCorners: true          // bottom-left: Mission Control; bottom-right: desktop widgets peek
    property bool widgets: false            // desktop widgets (clock, calendar, weather)
    property string lockLayout: "classic"   // lock screen without music: classic | editorial | glance
    property bool nightShift: false         // warm display (hyprsunset)
    property bool dockMagnify: false        // off by default, as macOS ships it
    property real dockScale: 1.0            // Settings slider: 0.75 .. 1.5 of the macOS size
    property bool dockAutohide: false       // auto-hide Dock when pointer leaves
    property string barStyle: "menubar"     // "menubar" (32px) | "compact" (26px) | "hidden"
    property bool clock24h: false
    property bool showDate: true
    property bool showSeconds: false
    property string layoutStyle: "macos"    // "macos" (default) | "unity" (left dock) | "taskbar" (bottom unified) | "minimal"
    property string wallpaperPath: ""       // empty = ~/.config/solyra/wallpaper.jpg (fallback .png)

    // ---- Live restyling (look.json v2), written by Settings or by AI agents
    // through solyra-control; Quickshell reloads it without a rebuild.
    //  surfaces: { "<surface>": { tint, ink, radius, accent, opacity, decorOpacity } }
    //  hidden:   { "<surface>": ["<element>", ...] }  (critical ones are ignored)
    //  decor:    { "<surface>": <revision> }  -> ~/.config/solyra/decor/<surface>.qml
    // Surfaces: topBar, dock, notch, controlCenter, notifications, spotlight,
    // lockScreen, desktop, snapLayouts, missionControl, menus, overlays.
    property var surfaces: ({})
    property var hidden: ({ topBar: ["search"] })
    property var decor: ({})
    property string skin: ""
    readonly property var criticalElements: ({
        topBar: ["clock", "controlCenter", "menu"],
        dock: ["apps"],
        notch: ["approval"],
        lockScreen: ["unlock", "clock"],
        controlCenter: ["wifi", "sound"],
        spotlight: ["search"]
    })
    function tok(surface, key, fallback) {
        const t = (surfaces || {})[surface]
        return t && t[key] !== undefined && t[key] !== null ? t[key] : fallback
    }
    function isHidden(surface, element) {
        const crit = criticalElements[surface] || []
        if (crit.indexOf(element) >= 0) return false
        const h = (hidden || {})[surface] || []
        return h.indexOf(element) >= 0
    }
    function decorUrl(surface) {
        const rev = (decor || {})[surface]
        if (!rev) return ""
        return "file://" + home + "/.config/solyra/decor/" + surface + ".qml?rev=" + rev
    }

    function normalizeMode(v, fallback) {
        const s = String(v || "").trim().toLowerCase()
        if (s === "normal" || s === "solid") return "normal"
        if (s === "acrylic") return "acrylic"
        if (s === "glass" || s === "clear") return "glass"
        return fallback
    }

    function normalizeOverride(v) {
        const s = String(v || "").trim().toLowerCase()
        if (s === "inherit" || s === "") return "inherit"
        return normalizeMode(s, "inherit")
    }

    // Resolve the effective rendering mode for a component:
    //   1) Accessibility Reduce Transparency always forces "normal" (opaque, no blur)
    //   2) Per-component override wins if not "inherit"
    //   3) Otherwise inherits validated global appearanceMode
    function effectiveAppearance(component) {
        if (reduceTransparency) return "normal"
        const map = componentAppearance || {}
        const ov = normalizeOverride(map[component])
        if (ov !== "inherit") return ov
        return normalizeMode(appearanceMode, "glass")
    }

    // Mode-tagged layer-shell namespace so Hyprland layer rules disable blur on
    // "normal" surfaces while enabling Acrylic / Glass backdrop effects selectively.
    function layerNamespace(base, component) {
        return base + "-" + effectiveAppearance(component)
    }

    function setComponentAppearance(component, mode) {
        const validKeys = ["topBar", "dock", "controlCenter", "finder", "notch", "overlays"]
        if (validKeys.indexOf(component) < 0) return
        const next = Object.assign({}, componentAppearance || {})
        next[component] = normalizeOverride(mode)
        componentAppearance = next
        save()
    }

    // Tint alpha over the compositor's blur. Even at "ultra clear" the
    // floor keeps text readable (tested in tools/vm/contrast_check.py).
    readonly property real tint: reduceTransparency ? 0.96 : 0.14 + glass / 100 * 0.74
    readonly property color glassFill: dark ? Qt.rgba(0.10, 0.10, 0.12, tint) : Qt.rgba(0.97, 0.97, 0.98, tint)
    readonly property color glassHi: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.55)
    readonly property color rim: (showBorders || increasedContrast)
        ? (dark ? "#c8ffffff" : "#a8000000")
        : (dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.10))
    readonly property color ink: dark ? "#f5f5f7" : "#1d1d1f"
    readonly property color ink2: dark ? Qt.rgba(1, 1, 1, increasedContrast ? 0.80 : 0.66) : Qt.rgba(0, 0, 0, increasedContrast ? 0.76 : 0.58)
    readonly property color ink3: dark ? Qt.rgba(1, 1, 1, 0.42) : Qt.rgba(0, 0, 0, 0.36)
    readonly property color accent: {
        const map = {
            blue: "#0a84ff",
            teal: "#30b0c7",
            graphite: "#8e8e93",
            green: "#30d158",
            amber: "#ff9f0a",
            rose: "#ff375f",
            mauve: "#bf5af2"
        }
        return map[accentName] || "#0a84ff"
    }
    readonly property color fill: dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.06)
    readonly property int radius: 16          // one window radius everywhere
    // Apple's San Francisco cannot be shipped; Inter is the closest open
    // face (same proportions and grotesque shapes). Display sizes (>= 20 px)
    // use Inter's display cut when installed, otherwise Inter.
    // If the user installs SF Pro themselves (Apple's licence allows it only
    // on Apple platforms, so the image cannot ship it), the whole shell uses it.
    readonly property var families: Qt.fontFamilies()
    function firstFamily(names, fallback) {
        for (const n of names) if (families.indexOf(n) >= 0) return n
        return fallback
    }
    readonly property string font: firstFamily(["SF Pro Text", "SF Pro", "SF Pro Display"], "Inter")
    readonly property string fontDisplay: firstFamily(["SF Pro Display", "SF Pro", "Inter Display"], font)
    readonly property string mono: "Geist Mono"
    readonly property int wBody: Font.Medium
    readonly property int wTitle: Font.DemiBold
    readonly property int wBold: Font.Bold

    // Apple/Cupertino island springs (QML SpringAnimation equivalents, instant under Reduce Motion).
    readonly property real springOpen: 3.4
    readonly property real dampOpen: 0.30
    readonly property real springClose: 5.0
    readonly property real dampClose: 0.42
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
                if (!j || typeof j !== "object") return
                if (j.appearanceMode !== undefined) root.appearanceMode = root.normalizeMode(j.appearanceMode, "glass")
                if (j.componentAppearance && typeof j.componentAppearance === "object") {
                    root.componentAppearance = {
                        topBar: root.normalizeOverride(j.componentAppearance.topBar),
                        dock: root.normalizeOverride(j.componentAppearance.dock),
                        controlCenter: root.normalizeOverride(j.componentAppearance.controlCenter),
                        finder: root.normalizeOverride(j.componentAppearance.finder),
                        notch: root.normalizeOverride(j.componentAppearance.notch),
                        overlays: root.normalizeOverride(j.componentAppearance.overlays)
                    }
                }
                if (j.glass !== undefined && !isNaN(Number(j.glass))) root.glass = Math.max(0, Math.min(100, Number(j.glass)))
                if (j.refractionIntensity !== undefined && !isNaN(Number(j.refractionIntensity))) root.refractionIntensity = Math.max(0, Math.min(200, Number(j.refractionIntensity)))
                if (j.blurIntensity !== undefined && !isNaN(Number(j.blurIntensity))) root.blurIntensity = Math.max(0, Math.min(200, Number(j.blurIntensity)))
                if (j.reduceMotion !== undefined) root.reduceMotion = !!j.reduceMotion
                if (j.reduceTransparency !== undefined) root.reduceTransparency = !!j.reduceTransparency
                if (j.increasedContrast !== undefined) root.increasedContrast = !!j.increasedContrast
                if (j.showBorders !== undefined) root.showBorders = !!j.showBorders
                if (j.dark !== undefined) root.dark = !!j.dark
                if (j.accent !== undefined) root.accentName = String(j.accent || "blue")
                else if (j.accentName !== undefined) root.accentName = String(j.accentName || "blue")
                if (j.autoArrange !== undefined) root.autoArrange = !!j.autoArrange
                if (j.hideNotch !== undefined) root.hideNotch = !!j.hideNotch
                if (j.hotCorners !== undefined) root.hotCorners = !!j.hotCorners
                if (j.widgets !== undefined) root.widgets = !!j.widgets
                if (typeof j.lockLayout === "string") root.lockLayout = j.lockLayout
                if (j.nightShift !== undefined) root.nightShift = !!j.nightShift
                if (j.dockMagnify !== undefined) root.dockMagnify = !!j.dockMagnify
                if (typeof j.dockScale === "number") root.dockScale = Math.max(0.75, Math.min(1.5, j.dockScale))
                if (j.dockAutohide !== undefined) root.dockAutohide = !!j.dockAutohide
                else if (j.dockAutoHide !== undefined) root.dockAutohide = !!j.dockAutoHide
                if (j.barStyle !== undefined) {
                    const bs = String(j.barStyle).toLowerCase()
                    if (bs === "standard" || bs === "menubar") root.barStyle = "menubar"
                    else if (bs === "compact" || bs === "hidden") root.barStyle = bs
                }
                if (j.clock24h !== undefined) root.clock24h = !!j.clock24h
                if (j.showDate !== undefined) root.showDate = !!j.showDate
                if (j.showSeconds !== undefined) root.showSeconds = !!j.showSeconds
                if (j.layoutStyle !== undefined) {
                    const ls = String(j.layoutStyle).toLowerCase()
                    if (ls === "macos" || ls === "unity" || ls === "taskbar" || ls === "minimal") root.layoutStyle = ls
                }
                if (j.wallpaperPath !== undefined) root.wallpaperPath = String(j.wallpaperPath || "")
                root.surfaces = (j.surfaces && typeof j.surfaces === "object") ? j.surfaces : ({})
                root.hidden = (j.hidden && typeof j.hidden === "object") ? j.hidden : ({ topBar: ["search"] })
                root.decor = (j.decor && typeof j.decor === "object") ? j.decor : ({})
                root.skin = typeof j.skin === "string" ? j.skin : ""
            } catch (e) {
                // Malformed look.json falls back cleanly to current validated state.
            }
        }
    }

    function reloadFromDisk() {
        file.reload()
    }

    function save() {
        file.setText(JSON.stringify({
            appearanceMode: appearanceMode,
            componentAppearance: componentAppearance,
            glass: glass,
            refractionIntensity: refractionIntensity,
            blurIntensity: blurIntensity,
            reduceMotion: reduceMotion,
            reduceTransparency: reduceTransparency,
            increasedContrast: increasedContrast,
            showBorders: showBorders,
            dark: dark,
            accent: accentName,
            autoArrange: autoArrange,
            hideNotch: hideNotch,
            hotCorners: hotCorners,
            widgets: widgets,
            lockLayout: lockLayout,
            nightShift: nightShift,
            dockMagnify: dockMagnify,
            dockScale: dockScale,
            dockAutohide: dockAutohide,
            barStyle: barStyle,
            clock24h: clock24h,
            showDate: showDate,
            showSeconds: showSeconds,
            layoutStyle: layoutStyle,
            wallpaperPath: wallpaperPath,
            surfaces: surfaces,
            hidden: hidden,
            decor: decor,
            skin: skin
        }, null, 2))
    }
}

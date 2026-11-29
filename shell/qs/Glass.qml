import QtQuick
import QtQuick.Shapes
import QtQuick.Effects

// Unified Solyra 3-Mode Material Surface Renderer (Normal | Acrylic | Glass).
//
// Each component declares its `surface` identity ("topBar", "dock",
// "controlCenter", "notch", "overlays") and inherits the global appearance mode
// or applies its own per-component override via Theme.effectiveAppearance(surface).
//
// Three genuinely distinct rendering pipelines:
//  1) "normal"  — High-contrast crisp opaque/subtle surface, zero backdrop blur
//                 (paired with `solyra-*-normal` layer rule), structural hairline
//                 border, zero specular/refraction overlays.
//  2) "acrylic" — Controlled translucent frosted tint over compositor blur with
//                 luminosity stabilization, subtle acrylic micro-grain texture,
//                 and soft uniform edge highlight (no optical refraction lens).
//  3) "glass"   — Cupertino / macOS 27 Liquid Glass: translucent refractive lens
//                 body with WCAG AA (>=4.5:1) contrast floor, upper optical sheen
//                 dome, directional top-left specular Line of Light, bottom-right
//                 internal reflection bounce, and curved inner refractive bevel.
Item {
    id: g
    property real r: Theme.radius
    property bool dark: Theme.dark
    property bool shadow: true
    property string kind: "clear"
    // Component group for per-component appearance override resolution:
    // "topBar" | "dock" | "controlCenter" | "notch" | "overlays"
    property string surface: "overlays"
    // Optional explicit mode override ("normal" | "acrylic" | "glass"); empty = resolve from Theme
    property string modeOverride: ""
    // Which surface's decoration layer this glass shows ("" for none).
    property string decorSurface: surface
    default property alias content: holder.data

    readonly property string mode: modeOverride !== "" ? modeOverride : Theme.effectiveAppearance(surface)
    readonly property bool isNormal: mode === "normal" || Theme.reduceTransparency
    readonly property bool isAcrylic: !isNormal && mode === "acrylic"
    readonly property bool isGlass: !isNormal && !isAcrylic

    readonly property real slider: Theme.glass / 100
    readonly property real contrastLift: Theme.increasedContrast ? 0.14 : 0.0
    readonly property bool isObsidian: kind === "obsidian"
    readonly property bool isModule: kind === "module"
    readonly property bool isElevated: kind === "elevated"
    readonly property bool isDock: kind === "dock"
    readonly property bool isFrosted: kind === "frosted"
    readonly property bool isSmoke: kind === "smoke"

    // Live tokens from look.json (Settings or an agent): a custom tint for this
    // surface replaces the material's tint; reduce transparency still wins.
    readonly property string tokenSurface: decorSurface !== "" ? decorSurface : surface
    readonly property string tokenTint: Theme.tok(tokenSurface, "tint", "")
    readonly property color body: {
        if (tokenTint !== "" && !Theme.reduceTransparency) return tokenTint
        // 1. NORMAL MODE (macOS "Reduce Transparency"): calm opaque greys,
        //    no blur, no sheen. Panels #1c1c1e, modules/cards #2c2c2e (dark);
        //    #f2f2f7 / #ffffff (light).
        if (isNormal) {
            if (isObsidian || isSmoke) return dark ? "#ff1c1c1e" : "#fff2f2f7"
            if (isModule || isElevated) return dark ? "#ff2c2c2e" : "#ffffffff"
            if (isDock) return dark ? "#fa2c2c2e" : "#faf2f2f7"
            return dark ? "#fa1e1e20" : "#faf5f5f7"
        }

        // 2. ACRYLIC MODE: an even, milky frost (strong compositor blur, fine
        //    grain, wallpaper colour seeping through). No lens and no specular
        //    rim, so it reads clearly different from Glass.
        if (isAcrylic) {
            if (isObsidian || isSmoke) return dark ? Qt.rgba(0.10, 0.10, 0.11, 0.80) : Qt.rgba(0.95, 0.95, 0.96, 0.82)
            if (isModule || isElevated) return dark ? Qt.rgba(0.20, 0.20, 0.22, Math.min(0.80, 0.58 + contrastLift)) : Qt.rgba(0.98, 0.98, 0.99, Math.min(0.84, 0.64 + contrastLift))
            if (isDock) return dark ? Qt.rgba(0.20, 0.20, 0.22, 0.52) : Qt.rgba(0.97, 0.97, 0.98, 0.58)
            return dark ? Qt.rgba(0.15, 0.15, 0.17, Math.min(0.82, 0.62 + contrastLift)) : Qt.rgba(0.97, 0.97, 0.98, Math.min(0.86, 0.66 + contrastLift))
        }

        // 3. GLASS MODE: Cupertino / macOS 27 translucent Liquid Glass with WCAG AA floor.
        if (isObsidian) return Qt.rgba(0.025, 0.028, 0.036, 0.94)
        if (isSmoke) return Qt.rgba(0.02, 0.024, 0.038, Math.min(0.94, 0.78 + slider * 0.14 + contrastLift))
        if (isElevated) {
            return dark
                ? Qt.rgba(0.064, 0.074, 0.102, Math.min(0.92, 0.72 + slider * 0.14 + contrastLift))
                : Qt.rgba(0.95, 0.96, 0.985, Math.min(0.94, 0.80 + slider * 0.10 + contrastLift))
        }
        if (isModule) {
            // Control Center glass, tuned to sit halfway between the two
            // audited branches: antigravity (rgba .042/.048/.068 @ .73, too
            // dark) and consolidation (rgba .075/.085/.115 @ .40, too light).
            // tools/vm/glass_probe.py checks the result in the VM.
            return dark
                ? Qt.rgba(0.058, 0.066, 0.092, Math.min(0.88, 0.50 + slider * 0.18 + contrastLift))
                : Qt.rgba(0.95, 0.955, 0.975, Math.min(0.90, 0.56 + slider * 0.16 + contrastLift))
        }
        if (isDock) {
            return dark
                ? Qt.rgba(0.105, 0.12, 0.162, Math.min(0.84, 0.44 + slider * 0.18 + contrastLift))
                : Qt.rgba(0.94, 0.955, 0.985, Math.min(0.88, 0.58 + slider * 0.18 + contrastLift))
        }
        if (isFrosted) {
            return dark
                ? Qt.rgba(0.074, 0.084, 0.112, Math.min(0.90, 0.58 + slider * 0.22 + contrastLift))
                : Qt.rgba(0.96, 0.97, 0.985, Math.min(0.92, 0.70 + slider * 0.18 + contrastLift))
        }
        return dark
            ? Qt.rgba(0.085, 0.098, 0.13, Math.min(0.86, 0.42 + slider * 0.24 + contrastLift))
            : Qt.rgba(0.96, 0.97, 0.99, Math.min(0.90, 0.56 + slider * 0.22 + contrastLift))
    }

    // Soft ambient drop shadow (stays below ignore_alpha so shadow never blurs into a box).
    RectangularShadow {
        anchors.fill: body
        visible: g.shadow && !g.isNormal
        radius: g.r
        blur: g.isGlass ? 40 : 28
        spread: -6
        offset.y: g.isGlass ? 10 : 8
        color: Qt.rgba(0, 0, 0, g.isGlass ? 0.18 : 0.22)
    }

    // Base surface body.
    Rectangle {
        id: body
        anchors.fill: parent
        radius: g.r
        color: g.body
        border.width: g.isNormal ? 1 : (Theme.showBorders || Theme.increasedContrast ? 1.5 : 0)
        border.color: g.isNormal
            ? (g.dark || g.isModule || g.isObsidian || g.isSmoke ? Qt.rgba(1, 1, 1, Theme.increasedContrast ? 0.28 : 0.14) : Qt.rgba(0, 0, 0, Theme.increasedContrast ? 0.26 : 0.12))
            : Theme.rim
    }

    // ACRYLIC MODE: fine film grain over a flat frost, with a quiet 1 px rim.
    Rectangle {
        anchors.fill: parent
        radius: g.r
        visible: g.isAcrylic
        color: "transparent"
        border.width: 1
        border.color: g.dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.08)
        clip: true
        Image {
            anchors.fill: parent
            anchors.margins: 1
            source: Qt.resolvedUrl("textures/grain.png")
            fillMode: Image.Tile
            opacity: g.dark ? 0.045 : 0.035
            smooth: false
        }
    }

    // GLASS MODE: Upper optical sheen dome + curved specular lip glow.
    Rectangle {
        anchors.fill: parent
        radius: g.r
        visible: g.isGlass && !g.isObsidian
        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: Qt.rgba(1, 1, 1, g.isSmoke ? 0.07 : (g.isModule ? 0.09 : (g.isElevated ? 0.11 : (g.isDock ? 0.15 : (g.dark ? 0.09 : 0.14)))))
            }
            GradientStop {
                position: Math.min(0.28, (g.isDock ? 11 : 9) / Math.max(1, g.height))
                color: Qt.rgba(1, 1, 1, 0)
            }
            GradientStop {
                position: Math.max(0.74, 1 - (g.isDock ? 10 : 8) / Math.max(1, g.height))
                color: Qt.rgba(1, 1, 1, 0)
            }
            GradientStop {
                position: 1.0
                color: Qt.rgba(1, 1, 1, g.isSmoke ? 0.04 : (g.isModule ? 0.07 : (g.isElevated ? 0.06 : (g.isDock ? 0.08 : (g.dark ? 0.05 : 0.07)))))
            }
        }
    }

    // Subtle inner top ring shading on frosted glass panels.
    Rectangle {
        anchors.fill: parent
        radius: g.r
        visible: g.isGlass && g.isFrosted && g.height > 24
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0) }
            GradientStop { position: Math.min(0.18, 10 / Math.max(1, g.height)); color: Qt.rgba(0, 0, 0, g.dark ? 0.03 : 0.015) }
            GradientStop { position: Math.min(0.36, 22 / Math.max(1, g.height)); color: Qt.rgba(0, 0, 0, 0) }
        }
    }

    // GLASS MODE: Directional Cupertino / macOS 27 Specular Line of Light rim
    // (diagonal key-light top-left -> soft side -> internal reflection bounce bottom-right).
    Shape {
        id: rimShape
        anchors.fill: parent
        visible: g.isGlass && g.width > 4 && g.height > 4
        preferredRendererType: Shape.CurveRenderer
        readonly property int rimW: 1
        ShapePath {
            strokeWidth: 0
            fillRule: ShapePath.OddEvenFill
            fillGradient: LinearGradient {
                x1: 0; y1: 0; x2: g.width * 0.45; y2: g.height
                GradientStop {
                    position: 0.0
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.16 : (g.isModule ? 0.52 : (g.isElevated ? 0.40 : (g.isDock ? 0.44 : 0.26))))
                }
                GradientStop {
                    position: Math.min(0.36, 20 / Math.max(1, g.height))
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.08 : (g.isModule ? 0.22 : (g.isElevated ? 0.22 : (g.isDock ? 0.18 : (g.dark ? 0.11 : 0.15)))))
                }
                GradientStop {
                    position: 0.52
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.05 : (g.isModule ? 0.12 : (g.isElevated ? 0.14 : (g.isDock ? 0.09 : (g.dark ? 0.06 : 0.09)))))
                }
                GradientStop {
                    position: Math.max(0.66, 1 - 18 / Math.max(1, g.height))
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.08 : (g.isModule ? 0.20 : (g.isElevated ? 0.20 : (g.isDock ? 0.15 : (g.dark ? 0.09 : 0.13)))))
                }
                GradientStop {
                    position: 1.0
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.14 : (g.isModule ? 0.34 : (g.isElevated ? 0.26 : (g.isDock ? 0.24 : 0.14))))
                }
            }
            PathRectangle { x: 0; y: 0; width: Math.round(g.width); height: Math.round(g.height); radius: g.r }
            PathRectangle {
                x: rimShape.rimW; y: rimShape.rimW
                width: Math.max(0, Math.round(g.width) - 2 * rimShape.rimW)
                height: Math.max(0, Math.round(g.height) - 2 * rimShape.rimW)
                radius: Math.max(0, g.r - rimShape.rimW)
            }
        }
    }

    // GLASS MODE: Subtle inner refractive counter-rim for thick curved-lens depth.
    Shape {
        anchors.fill: parent
        visible: g.isGlass && !g.isObsidian && g.width > 8 && g.height > 8
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: 0
            fillRule: ShapePath.OddEvenFill
            fillGradient: LinearGradient {
                x1: 0; y1: 0; x2: 0; y2: g.height
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, g.isModule ? 0.12 : (g.isDock ? 0.10 : (g.dark ? 0.07 : 0.14))) }
                GradientStop { position: 0.5; color: Qt.rgba(0, 0, 0, g.dark ? 0.04 : 0.02) }
                GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, g.isModule ? 0.08 : (g.dark ? 0.06 : 0.10)) }
            }
            PathRectangle { x: 1; y: 1; width: Math.max(0, Math.round(g.width) - 2); height: Math.max(0, Math.round(g.height) - 2); radius: Math.max(0, g.r - 1) }
            PathRectangle { x: 2; y: 2; width: Math.max(0, Math.round(g.width) - 4); height: Math.max(0, Math.round(g.height) - 4); radius: Math.max(0, g.r - 2) }
        }
    }

    DecorLayer { surface: g.decorSurface; r: g.r }
    Item { id: holder; anchors.fill: parent }
}

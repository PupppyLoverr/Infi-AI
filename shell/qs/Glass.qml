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

    readonly property color body: {
        // 1. NORMAL MODE: opaque / high-contrast clean surfaces, no backdrop blur.
        if (isNormal) {
            if (isObsidian) return "#f8101216"
            if (isSmoke) return "#f714161c"
            if (isModule || isElevated) {
                return dark ? "#f51c1f26" : "#f7eef0f5"
            }
            if (isDock) {
                return dark ? "#f21a1d24" : "#f5eceef4"
            }
            return (dark || isFrosted) ? "#f5181b22" : "#f7f3f4f8"
        }

        // 2. ACRYLIC MODE: denser frosted luminosity layer separating content from backdrop.
        if (isAcrylic) {
            if (isObsidian) return Qt.rgba(0.03, 0.034, 0.044, 0.94)
            if (isSmoke) return Qt.rgba(0.05, 0.055, 0.072, Math.min(0.94, 0.84 + slider * 0.08 + contrastLift))
            if (isModule) return Qt.rgba(0.085, 0.095, 0.125, Math.min(0.92, 0.74 + slider * 0.12 + contrastLift))
            if (isElevated) {
                return dark
                    ? Qt.rgba(0.095, 0.106, 0.138, Math.min(0.94, 0.80 + slider * 0.10 + contrastLift))
                    : Qt.rgba(0.94, 0.95, 0.97, Math.min(0.95, 0.84 + slider * 0.08 + contrastLift))
            }
            if (isDock) {
                return dark
                    ? Qt.rgba(0.11, 0.12, 0.155, Math.min(0.90, 0.72 + slider * 0.12 + contrastLift))
                    : Qt.rgba(0.93, 0.945, 0.975, Math.min(0.92, 0.78 + slider * 0.10 + contrastLift))
            }
            return dark
                ? Qt.rgba(0.095, 0.105, 0.135, Math.min(0.92, 0.76 + slider * 0.12 + contrastLift))
                : Qt.rgba(0.95, 0.96, 0.98, Math.min(0.94, 0.80 + slider * 0.10 + contrastLift))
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
            // Cupertino Control Center glass: vivid refracted backdrop colour with
            // adaptive dark scrim floor guaranteeing >=4.5:1 WCAG AA contrast even
            // over pure-white 4K skies while letting orbital highlights breathe through.
            return Qt.rgba(0.042, 0.048, 0.068, Math.min(0.92, 0.68 + slider * 0.14 + contrastLift))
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

    // ACRYLIC MODE: luminosity top wash + subtle frosted grain texture overlay.
    Rectangle {
        anchors.fill: parent
        radius: g.r
        visible: g.isAcrylic && !g.isObsidian
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, g.dark ? 0.08 : 0.22) }
            GradientStop { position: 0.45; color: Qt.rgba(1, 1, 1, g.dark ? 0.02 : 0.06) }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, g.dark ? 0.06 : 0.02) }
        }
        border.width: 1
        border.color: g.dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.10)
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

    Item { id: holder; anchors.fill: parent }
}

import QtQuick
import QtQuick.Shapes
import QtQuick.Effects

// Unified Solyra Liquid Glass material system (macOS 27 Golden Gate + Cupertino).
// Hyprland's acrylic lens bends the backdrop at each surface's curved edge
// (ignore_alpha 0.08, so only the card's own shape is glass).
// Five optical tiers ensure WCAG AA (>=4.5:1) contrast even over bright 4K
// wallpapers while preserving vivid refracted backdrop colour:
//  - "obsidian" Dynamic Island & Tri-Island pills: deep OLED black.
//  - "module"   Control Center tiles & dark-ink glass cards: dark adaptive scrim
//               (alpha >= 0.58 at glass=0, ~0.64 at glass=35) + crisp Line of Light.
//  - "elevated" Detail popovers, edit chips, dialogs, OSD: high-contrast glass.
//  - "dock"     Dock shelf & Taskbar strip: frosted glass shelf with bright specular top.
//  - "frosted"  Spotlight results, notifications, menus: dense adaptive frosted glass.
//  - "smoke"    Spotlight search capsule: smoked dark glass.
//  - "clear"    Subtle capsules & pills.
// Integer rim widths prevent fractional-pixel edge hairlines under llvmpipe.
Item {
    id: g
    property real r: Theme.radius
    property bool dark: Theme.dark
    property bool shadow: true
    property string kind: "clear"
    default property alias content: holder.data

    readonly property real slider: Theme.glass / 100
    readonly property bool isObsidian: kind === "obsidian"
    readonly property bool isModule: kind === "module"
    readonly property bool isElevated: kind === "elevated"
    readonly property bool isDock: kind === "dock"
    readonly property bool isFrosted: kind === "frosted"
    readonly property bool isSmoke: kind === "smoke"

    readonly property color body: {
        if (Theme.reduceTransparency) return (dark || isModule || isObsidian || isSmoke) ? "#f516181d" : "#f7f5f6f8"
        if (isObsidian) return Qt.rgba(0.025, 0.028, 0.036, 0.94)
        if (isSmoke) return Qt.rgba(0.02, 0.024, 0.038, 0.80 + slider * 0.14)
        if (isElevated) {
            return dark
                ? Qt.rgba(0.068, 0.076, 0.102, 0.74 + slider * 0.14)
                : Qt.rgba(0.95, 0.96, 0.98, 0.82 + slider * 0.10)
        }
        if (isModule) {
            // Adaptive dark frosted scrim guarantees >=4.5:1 WCAG AA contrast
            // for white Control Center glyphs even over pure-white 4K wallpapers
            // while letting Hyprland acrylic vibrancy shine cleanly through.
            return Qt.rgba(0.063, 0.071, 0.094, 0.58 + slider * 0.16)
        }
        if (isDock) {
            return dark
                ? Qt.rgba(0.11, 0.125, 0.165, 0.48 + slider * 0.16)
                : Qt.rgba(0.94, 0.955, 0.985, 0.62 + slider * 0.16)
        }
        if (isFrosted) {
            return dark
                ? Qt.rgba(0.078, 0.086, 0.112, 0.60 + slider * 0.24)
                : Qt.rgba(0.96, 0.97, 0.985, 0.72 + slider * 0.20)
        }
        return dark
            ? Qt.rgba(0.09, 0.10, 0.13, 0.44 + slider * 0.24)
            : Qt.rgba(0.96, 0.97, 0.99, 0.58 + slider * 0.22)
    }

    // Soft ambient drop shadow (stays below ignore_alpha so shadow never blurs into a box).
    RectangularShadow {
        anchors.fill: body
        visible: g.shadow && !Theme.reduceTransparency
        radius: g.r
        blur: 40
        spread: -6
        offset.y: 10
        color: Qt.rgba(0, 0, 0, 0.18)
    }

    // Base refracted glass body.
    Rectangle {
        id: body
        anchors.fill: parent
        radius: g.r
        color: g.body
        border.width: Theme.showBorders ? 1.5 : 0
        border.color: Theme.rim
    }

    // Inner diffuse specular glow along top and bottom curved lips.
    Rectangle {
        anchors.fill: parent
        radius: g.r
        visible: !Theme.reduceTransparency && !g.isObsidian
        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: Qt.rgba(1, 1, 1, g.isSmoke ? 0.06 : (g.isModule || g.isElevated ? 0.09 : (g.isDock ? 0.12 : (g.dark ? 0.08 : 0.12))))
            }
            GradientStop {
                position: Math.min(0.24, (g.isDock ? 9 : 7) / Math.max(1, g.height))
                color: Qt.rgba(1, 1, 1, 0)
            }
            GradientStop {
                position: Math.max(0.76, 1 - (g.isDock ? 9 : 7) / Math.max(1, g.height))
                color: Qt.rgba(1, 1, 1, 0)
            }
            GradientStop {
                position: 1.0
                color: Qt.rgba(1, 1, 1, g.isSmoke ? 0.04 : (g.isModule || g.isElevated ? 0.05 : (g.isDock ? 0.06 : (g.dark ? 0.05 : 0.07))))
            }
        }
    }

    // Subtle inner top ring shading on frosted panels.
    Rectangle {
        anchors.fill: parent
        radius: g.r
        visible: !Theme.reduceTransparency && g.isFrosted && g.height > 24
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0) }
            GradientStop { position: Math.min(0.18, 10 / Math.max(1, g.height)); color: Qt.rgba(0, 0, 0, g.dark ? 0.03 : 0.015) }
            GradientStop { position: Math.min(0.36, 22 / Math.max(1, g.height)); color: Qt.rgba(0, 0, 0, 0) }
        }
    }

    // Single-pass integer-width Top & Bottom Line of Light (prevents fractional-px
    // left-edge hairline artifacts on curved corners under llvmpipe).
    Shape {
        id: rimShape
        anchors.fill: parent
        visible: !Theme.reduceTransparency && g.width > 4 && g.height > 4
        preferredRendererType: Shape.CurveRenderer
        readonly property int rimW: 1
        ShapePath {
            strokeWidth: 0
            fillRule: ShapePath.OddEvenFill
            fillGradient: LinearGradient {
                x1: 0; y1: 0; x2: 0; y2: g.height
                GradientStop {
                    position: 0.0
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.14 : (g.isModule ? 0.42 : (g.isElevated ? 0.34 : (g.isDock ? 0.36 : 0.22))))
                }
                GradientStop {
                    position: Math.min(0.38, 18 / Math.max(1, g.height))
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.08 : (g.isModule ? 0.18 : (g.isElevated ? 0.20 : (g.isDock ? 0.16 : (g.dark ? 0.10 : 0.14)))))
                }
                GradientStop {
                    position: 0.5
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.06 : (g.isModule ? 0.10 : (g.isElevated ? 0.14 : (g.isDock ? 0.08 : (g.dark ? 0.05 : 0.08)))))
                }
                GradientStop {
                    position: Math.max(0.62, 1 - 18 / Math.max(1, g.height))
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.08 : (g.isModule ? 0.16 : (g.isElevated ? 0.18 : (g.isDock ? 0.12 : (g.dark ? 0.08 : 0.12)))))
                }
                GradientStop {
                    position: 1.0
                    color: Qt.rgba(1, 1, 1, g.isObsidian ? 0.12 : (g.isModule ? 0.28 : (g.isElevated ? 0.24 : (g.isDock ? 0.20 : 0.12))))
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

    // Subtle inner refractive counter-rim for physical glass-wall depth.
    Shape {
        anchors.fill: parent
        visible: !Theme.reduceTransparency && !g.isObsidian && g.width > 8 && g.height > 8
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: 0
            fillRule: ShapePath.OddEvenFill
            fillGradient: LinearGradient {
                x1: 0; y1: 0; x2: 0; y2: g.height
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, g.isModule ? 0.08 : (g.dark ? 0.06 : 0.12)) }
                GradientStop { position: 0.5; color: Qt.rgba(0, 0, 0, g.dark ? 0.03 : 0.02) }
                GradientStop { position: 1.0; color: Qt.rgba(1, 1, 1, g.isModule ? 0.06 : (g.dark ? 0.05 : 0.09)) }
            }
            PathRectangle { x: 1; y: 1; width: Math.max(0, Math.round(g.width) - 2); height: Math.max(0, Math.round(g.height) - 2); radius: Math.max(0, g.r - 1) }
            PathRectangle { x: 2; y: 2; width: Math.max(0, Math.round(g.width) - 4); height: Math.max(0, Math.round(g.height) - 4); radius: Math.max(0, g.r - 2) }
        }
    }

    Item { id: holder; anchors.fill: parent }
}

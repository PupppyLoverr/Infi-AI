import QtQuick

// The nexiloopOS mark: a lowercase n and an uppercase L on a square pixel
// grid (original art; the same bitmap as assets/brand/nl-pixels.txt).
// `reveal` (0..1) lights the pixels in the chosen `order`:
//   "seq" left to right, "random", "rain" (falling into place),
//   "center" (growing out of the middle pixel), "all" (at once).
Item {
    id: logo
    property real cell: 6
    property color color: "white"
    property real reveal: 1
    property string order: "seq"
    readonly property var rows: [
        "......#....",
        "......#....",
        "####..#....",
        "#...#.#....",
        "#...#.#....",
        "#...#.#....",
        "#...#.#####"
    ]
    readonly property int cols: 11
    implicitWidth: cols * cell
    implicitHeight: rows.length * cell
    readonly property var pixels: {
        const out = []
        for (let y = 0; y < rows.length; y++)
            for (let x = 0; x < cols; x++)
                if (rows[y][x] === "#") out.push({ x: x, y: y })
        const n = out.length
        for (let i = 0; i < n; i++) {
            const p = out[i]
            let rank
            if (order === "random") rank = ((i * 37 + 11) % n) / n
            else if (order === "center") rank = Math.hypot(p.x - 5, p.y - 3.5) / 7
            else if (order === "rain") rank = (p.x * 0.6 + (6 - p.y) * 0.4) / 9
            else if (order === "all") rank = 0
            else rank = (p.x * 7 + p.y) / (cols * 7)
            p.rank = Math.max(0, Math.min(0.999, rank))
        }
        return out
    }
    Repeater {
        model: logo.pixels
        Rectangle {
            required property var modelData
            readonly property real lit: Math.max(0, Math.min(1, (logo.reveal - modelData.rank * 0.8) / 0.2))
            x: modelData.x * logo.cell
            y: modelData.y * logo.cell - (logo.order === "rain" ? (1 - lit) * logo.cell * 6 : 0)
            width: logo.cell; height: logo.cell
            color: logo.color
            opacity: lit
            antialiasing: false
        }
    }
}

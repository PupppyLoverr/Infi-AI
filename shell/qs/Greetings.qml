pragma Singleton
import QtQuick
import Quickshell
import Quickshell.Io

// The 19 nexiloopOS greetings and their rotation. The installer and Setup
// always open with greeting 0 (the finalised one); after install every boot,
// login and unlock shows the next one, so all of them appear in turn. None
// repeats until all have been shown; then the order reshuffles, never
// starting with the one shown last. Settings can pin one instead.
Singleton {
    id: g
    // intro: ring | noise | handshake | firstlight | compile | orbit | poem |
    //        rain | scan | languages | none
    // font:  mono | sans ; order: PixelLogo reveal order
    readonly property var all: [
        { id: 0, name: "Favourite", intro: "ring", order: "seq", font: "mono", mark: "𝚗𝙻",
          lines: ["hello, welcome to", "nexiloopOS.", "INITIALIZING A NEW EXPERIENCE..."], cursor: true },
        { id: 1, name: "Loop closes", intro: "ring", order: "center", font: "sans", mark: "𝚗𝙻",
          lines: ["the loop begins.", "welcome to nexiloopOS."] },
        { id: 2, name: "Signal found", intro: "noise", order: "random", font: "mono", mark: "",
          lines: ["░▒▓ signal found ▓▒░", "𝚗𝙻 · nexiloopOS", "hello. you're connected."] },
        { id: 3, name: "Handshake", intro: "handshake", order: "center", font: "mono", mark: "",
          lines: ["𝚗𝙻 ⇄ you", "handshake complete.", "welcome to nexiloopOS."] },
        { id: 4, name: "First light", intro: "firstlight", order: "center", font: "sans", mark: "",
          lines: ["first light.", "welcome to nexiloopOS."] },
        { id: 5, name: "Compile", intro: "compile", order: "seq", font: "mono", mark: "",
          lines: ["compiling you a new desktop… done.", "𝚗𝙻 nexiloopOS", "0 errors. 1 new experience."] },
        { id: 6, name: "Orbit", intro: "orbit", order: "seq", font: "sans", mark: "",
          lines: ["one loop around, and we're home.", "welcome to nexiloopOS."] },
        { id: 7, name: "Boot poem", intro: "poem", order: "all", font: "sans", mark: "",
          lines: ["new loop.", "new look.", "nexiloopOS."] },
        { id: 8, name: "Pixel rain", intro: "rain", order: "rain", font: "sans", mark: "",
          lines: ["hello, world. hello, you.", "welcome to nexiloopOS."] },
        { id: 9, name: "Calibration", intro: "scan", order: "seq", font: "mono", mark: "",
          lines: ["[nL] calibrating · ▮▮▮▮▮▮▮▮▮▮ 100%", "hello, welcome to nexiloopOS.", "ready when you are."] },
        { id: 10, name: "Quiet premium", intro: "languages", order: "all", font: "sans", mark: "",
          lines: ["hello."] },
        { id: 11, name: "Minimal futuristic", intro: "none", order: "seq", font: "sans", mark: "",
          lines: ["hello, welcome to nexiloopOS."] },
        { id: 12, name: "Cyberpunk", intro: "noise", order: "random", font: "mono", mark: "",
          lines: ["> HELLO, WELCOME TO NEXILOOP_OS"], cursor: true },
        { id: 13, name: "Premium OS", intro: "none", order: "seq", font: "sans", mark: "",
          lines: ["ＮＥＸＩＬＯＯＰＯＳ", "hello. welcome aboard."] },
        { id: 14, name: "Terminal boot", intro: "compile", order: "seq", font: "mono", mark: "",
          lines: ["[nL] SYSTEM INITIALIZED", "hello, welcome to nexiloopOS."], cursor: true },
        { id: 15, name: "Clean aesthetic", intro: "firstlight", order: "center", font: "sans", mark: "",
          lines: ["✦ hello, welcome to nexiloopOS ✦"] },
        { id: 16, name: "Sci-fi", intro: "scan", order: "seq", font: "mono", mark: "",
          lines: ["◢ NEXILOOP OS ◣", "// HELLO, USER."] },
        { id: 17, name: "Hacker", intro: "none", order: "seq", font: "mono", mark: "",
          lines: ["$ echo \"hello, welcome to nexiloopOS\"", "hello, welcome to nexiloopOS"], cursor: true },
        { id: 18, name: "Sleek branding", intro: "ring", order: "seq", font: "sans", mark: "",
          lines: ["nL — nexiloopOS", "a new loop. a new experience."] }
    ]
    readonly property var languages: ["hello.", "bonjour.", "hola.", "こんにちは。", "kia ora.", "g'day.", "ciao.", "hallo."]

    property var state: ({ order: [], pos: 0, last: -1 })
    property bool rotate: true
    property int pinned: -1

    function shuffled(avoidFirst) {
        const ids = all.map(x => x.id)
        for (let i = ids.length - 1; i > 0; i--) {
            const j = Math.floor(Math.random() * (i + 1))
            const t = ids[i]; ids[i] = ids[j]; ids[j] = t
        }
        if (ids[0] === avoidFirst && ids.length > 1) { const t = ids[0]; ids[0] = ids[1]; ids[1] = t }
        return ids
    }
    // The greeting to show now; advances the rotation.
    function next() {
        if (!rotate && pinned >= 0 && pinned < all.length) return all[pinned]
        let st = state
        if (!st.order || st.order.length !== all.length || st.pos >= st.order.length)
            st = { order: shuffled(st.last), pos: 0, last: st.last }
        const id = st.order[st.pos]
        state = { order: st.order, pos: st.pos + 1, last: id }
        file.setText(JSON.stringify(state))
        return all[id]
    }

    FileView {
        id: file
        path: Quickshell.env("HOME") + "/.local/state/nexiloop/greeting.json"
        printErrors: false
        onLoaded: {
            try {
                const j = JSON.parse(text())
                if (j && Array.isArray(j.order)) g.state = j
            } catch (e) {}
        }
    }
    Connections {
        target: Theme
        function onSurfacesChanged() { g.syncFromTheme() }
    }
    function syncFromTheme() {
        const t = Theme.tok("greetings", "rotate", true)
        rotate = t !== false
        pinned = Number(Theme.tok("greetings", "pinned", -1))
    }
    Component.onCompleted: {
        Quickshell.execDetached(["mkdir", "-p", Quickshell.env("HOME") + "/.local/state/nexiloop"])
        syncFromTheme()
    }
}

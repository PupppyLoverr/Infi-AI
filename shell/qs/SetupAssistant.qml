import QtQuick
import QtQuick.Controls
import Quickshell
import Quickshell.Io
import Quickshell.Wayland

// nexiloopOS Setup, after macOS's Setup Assistant: one task per page on a
// glass card over the wallpaper, a large title, Back and Continue at the
// bottom right. Shown on an installed system until /var/lib/nexiloop/setup-done
// exists; `qs ipc call shell setup demo` shows it anywhere (the request then
// goes to /tmp and is only checked, never applied). The privileged
// nexiloop-setup-apply validates everything again before acting.
PanelWindow {
    id: s
    property bool demo: false
    property int page: 0
    visible: false
    anchors { top: true; bottom: true; left: true; right: true }
    exclusionMode: ExclusionMode.Ignore
    color: "transparent"
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.namespace: "nexiloop-setup"
    WlrLayershell.keyboardFocus: visible ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None

    readonly property var pages: ["hello", "language", "accessibility", "wifi", "migrate", "terms", "account", "ade", "cli", "timezone", "analytics", "focus", "look", "browser", "finish"]
    readonly property string pageId: pages[page]

    // ---- answers
    property string language: "English (Australia)"
    property string keymap: "us"
    property bool reduceMotion: false
    property bool reduceTransparency: false
    property bool increaseContrast: false
    property bool largerText: false
    property bool screenReader: false
    property string migrateFrom: ""
    property bool agreed: false
    property string fullName: ""
    property string account: ""
    property string password: ""
    property string password2: ""
    property var tools: ({})
    property bool agentsControl: true
    property bool agentsIsolated: false
    property string timezone: "Australia/Melbourne"
    property bool analytics: false
    property bool focusSchedule: false
    property string lookMode: "dark"
    property string material: "glass"
    property string browser: Quickshell.env("NEXILOOP_HAS_ASK") === "1" ? "ask" : "firefox"
    property string status: ""
    property bool applying: false

    function open(isDemo) { demo = isDemo; page = 0; helloDone = false; visible = true; hello.play() }
    function goTo(id) { const i = pages.indexOf(id); if (i >= 0) page = i }
    function next() { if (canContinue()) page = Math.min(pages.length - 1, page + 1) }
    function back() { page = Math.max(0, page - 1) }
    function canContinue() {
        if (pageId === "terms") return agreed
        if (pageId === "account") return accountError() === ""
        return true
    }
    function accountError() {
        if (!/^[a-z][a-z0-9_-]{0,30}$/.test(account)) return "Use lowercase letters, digits, - or _, starting with a letter."
        if (password.length < 8) return "The password needs at least 8 characters."
        if (password !== password2) return "The passwords do not match."
        return ""
    }
    onFullNameChanged: if (!accountEdited) account = fullName.toLowerCase().replace(/[^a-z0-9]+/g, "").slice(0, 31)
    property bool accountEdited: false

    function request() {
        return JSON.stringify({
            username: account, full_name: fullName, password: password,
            hostname: (account || "user") + "-nexiloop", timezone: timezone, keymap: keymap,
            dark: lookMode !== "light", material: material,
            ai_tools: Object.keys(tools).filter(k => tools[k]), browser: browser,
            agents_control: agentsControl, agents_isolated: agentsIsolated,
            reduce_motion: reduceMotion, reduce_transparency: reduceTransparency,
            increase_contrast: increaseContrast, larger_text: largerText, screen_reader: screenReader,
            focus_schedule: focusSchedule, migrate_from: migrateFrom
        })
    }
    function finish() {
        applying = true
        status = demo ? "Checking your choices…" : "Setting up nexiloopOS…"
        writer.environment = ({ REQ: request(), DEMO: demo ? "1" : "0" })
        writer.running = true
    }
    Process {
        id: writer
        command: ["sh", "-c", "umask 077; if [ \"$DEMO\" = 1 ]; then f=/tmp/nexiloop-setup-request.json; else f=/var/lib/nexiloop/setup-request.json; fi; printf %s \"$REQ\" > \"$f\" && if [ \"$DEMO\" = 1 ]; then SOLYRA_SETUP_REQUEST=$f SOLYRA_SETUP_DONE=/tmp/nexiloop-setup-done-demo nexiloop-setup-apply --dry-run > /tmp/nexiloop-setup-plan.txt 2>&1; fi"]
        onExited: (code) => {
            s.status = code === 0 ? (s.demo ? "All set. (Demo: nothing was changed.)" : "Welcome to nexiloopOS.") : "Something went wrong; your answers are kept, try again."
            if (code === 0 && s.demo) closeTimer.restart()
            s.applying = code === 0 && !s.demo
        }
    }
    Timer { id: closeTimer; interval: 2500; onTriggered: s.visible = false }

    // ---- data from the system
    property var networks: []
    Process {
        id: wifiScan
        running: s.visible && s.pageId === "wifi"
        command: ["nmcli", "-t", "-f", "SSID,SIGNAL,SECURITY", "dev", "wifi", "list"]
        stdout: StdioCollector { onStreamFinished: { const seen = {}, out = []; for (const l of text.split("\n")) { const f = l.split(":"); if (f[0] && !seen[f[0]]) { seen[f[0]] = 1; out.push({ ssid: f[0], signal: +f[1] || 0, secure: !!f[2] && f[2] !== "--" }) } } s.networks = out.slice(0, 7) } }
    }
    property var zones: []
    Process { running: s.visible && s.zones.length === 0; command: ["timedatectl", "list-timezones"]; stdout: StdioCollector { onStreamFinished: s.zones = text.split("\n").filter(z => z) } }
    property var catalogue: []
    FileView {
        path: "/usr/share/solyra/ai-tools.json"
        printErrors: false
        onLoaded: { try { s.catalogue = JSON.parse(text()).tools } catch (e) {} }
    }

    // ---- look
    Rectangle { anchors.fill: parent; color: s.pageId === "hello" ? Qt.rgba(0, 0, 0, 1) : Qt.rgba(0.035, 0.04, 0.06, 0.9); Behavior on color { ColorAnimation { duration: 400 } } }

    Greeting {
        id: hello
        anchors.fill: parent
        visible: s.pageId === "hello"
        greeting: Greetings.all[0]
        onDone: { s.helloDone = true; pressAny.visible = true }
    }
    property bool helloDone: false
    // Hello page: any key or click skips the greeting, then begins.
    Item {
        anchors.fill: parent
        visible: s.pageId === "hello"
        focus: visible
        Keys.onPressed: (e) => { if (s.helloDone) s.next(); else hello.skip(); e.accepted = true }
        MouseArea { anchors.fill: parent; onClicked: s.helloDone ? s.next() : hello.skip() }
    }
    Text {
        id: pressAny
        visible: false
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom; anchors.bottomMargin: 70
        text: "press any key to begin"
        color: Qt.rgba(1, 1, 1, 0.55); font.family: Theme.font; font.pixelSize: 14
        opacity: s.pageId === "hello" ? 1 : 0
    }

    Glass {
        id: card
        visible: s.pageId !== "hello"
        width: Math.min(820, parent.width - 80); height: Math.min(600, parent.height - 80)
        anchors.centerIn: parent
        r: 28; kind: "frosted"; surface: "overlays"; decorSurface: ""

        PixelLogo { x: 32; y: 30; cell: 3; reveal: 1 }
        Column {
            id: head
            x: 48; y: 64; width: card.width - 96; spacing: 6
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: title(s.pageId); color: Theme.ink; font.family: Theme.fontDisplay; font.pixelSize: 30; font.weight: Font.Bold }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: subtitle(s.pageId); color: Theme.ink2; font.family: Theme.font; font.pixelSize: 14 }
        }
        Item {
            id: body
            x: 56; y: head.y + head.height + 26
            width: card.width - 112; height: card.height - y - 86
            Loader { anchors.fill: parent; sourceComponent: pageComponent(s.pageId) }
        }
        // Page dots
        Row {
            x: 32; anchors.bottom: parent.bottom; anchors.bottomMargin: 34; spacing: 6
            Repeater { model: s.pages.length - 1; Rectangle { required property int index; width: 6; height: 6; radius: 3; color: index + 1 === s.page ? Theme.ink : Qt.rgba(1, 1, 1, 0.22) } }
        }
        Row {
            anchors.right: parent.right; anchors.rightMargin: 28
            anchors.bottom: parent.bottom; anchors.bottomMargin: 24
            spacing: 10
            Pill { label: "Back"; visible: s.page > 1 && !s.applying; onClicked: s.back() }
            Pill {
                label: s.pageId === "finish" ? (s.applying ? "Setting up…" : "Start") : (["ade", "cli", "wifi", "migrate", "focus", "analytics"].indexOf(s.pageId) >= 0 && !s.anyChosen() ? "Skip" : "Continue")
                primary: true; enabled: s.canContinue() && !s.applying
                onClicked: s.pageId === "finish" ? s.finish() : s.next()
            }
        }
        Text { anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 30; text: s.status; color: Theme.ink2; font.family: Theme.font; font.pixelSize: 13; visible: s.status !== "" }
    }
    function anyChosen() {
        if (pageId === "ade" || pageId === "cli") return catalogue.some(t => t.kind === pageId && tools[t.id])
        if (pageId === "wifi") return false
        if (pageId === "migrate") return migrateFrom !== ""
        if (pageId === "focus") return focusSchedule
        if (pageId === "analytics") return true
        return true
    }

    function title(p) {
        return ({ language: "Language & Region", accessibility: "Accessibility", wifi: "Wi-Fi Network",
            migrate: "Transfer Your Files", terms: "Terms and Licences", account: "Create a Computer Account",
            ade: "AI Development Environments", cli: "AI Agents for the Terminal", timezone: "Time Zone",
            analytics: "Analytics", focus: "Focus", look: "Choose Your Look", browser: "Default Browser",
            finish: "You're All Set" })[p] || ""
    }
    function subtitle(p) {
        return ({ language: "Choose your language, region and keyboard.",
            accessibility: "Turn on what helps now; you can change any of it later in Settings.",
            wifi: "Connect to the internet, or continue without it.",
            migrate: "Bring your files from another nexiloopOS or Linux home folder, or start fresh.",
            terms: "nexiloopOS is free software. Read the licences and agree to continue.",
            account: "Your account name, password and picture.",
            ade: "Pick the apps you build with. Each is optional and installs after Setup, from its official source.",
            cli: "Pick the agents for the Terminal's Agents sidebar. Each is optional; sign in with the tool's own login.",
            timezone: "Set the time zone for your clock and calendar.",
            analytics: "nexiloopOS does not collect data. Nothing is sent unless you turn this on.",
            focus: "Silence notifications on a schedule.",
            look: "Light, Dark or Auto, and how surfaces look.",
            browser: "The browser that opens links.",
            finish: "Your choices are saved. Everything can be changed later in Settings." })[p] || ""
    }

    component Pill: Rectangle {
        id: pill
        property string label
        property bool primary: false
        signal clicked()
        width: Math.max(96, lbl.implicitWidth + 32); height: 34; radius: 17
        opacity: enabled ? 1 : 0.45
        color: primary ? Theme.accent : Qt.rgba(1, 1, 1, pillHov.hovered ? 0.18 : 0.12)
        Text { id: lbl; anchors.centerIn: parent; text: pill.label; color: "white"; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold }
        HoverHandler { id: pillHov }
        TapHandler { enabled: pill.enabled; onTapped: pill.clicked() }
    }
    component Toggle: Row {
        id: tg
        property string label
        property bool on
        signal toggled(bool v)
        spacing: 12; height: 34
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 40; height: 24; radius: 12; color: tg.on ? Theme.accent : Qt.rgba(1, 1, 1, 0.18)
            Rectangle { width: 20; height: 20; radius: 10; y: 2; x: tg.on ? 18 : 2; color: "white"; Behavior on x { NumberAnimation { duration: Theme.ms(160) } } }
            TapHandler { onTapped: tg.toggled(!tg.on) }
        }
        Text { anchors.verticalCenter: parent.verticalCenter; text: tg.label; color: Theme.ink; font.family: Theme.font; font.pixelSize: 14 }
    }
    component Choice: Rectangle {
        id: ch
        property string label
        property string detail: ""
        property bool selected
        property bool available: true
        signal picked()
        width: parent ? parent.width : 300; height: detail !== "" ? 50 : 38; radius: 10
        color: selected ? Qt.rgba(0.04, 0.52, 1, 0.28) : Qt.rgba(1, 1, 1, chHov.hovered ? 0.10 : 0.05)
        border.width: selected ? 1 : 0; border.color: Theme.accent
        opacity: available ? 1 : 0.45
        Column {
            anchors.verticalCenter: parent.verticalCenter; x: 14; width: parent.width - 28
            Text { text: ch.label; color: Theme.ink; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.Medium }
            Text { visible: ch.detail !== ""; width: parent.width; elide: Text.ElideRight; text: ch.detail; color: Theme.ink2; font.family: Theme.font; font.pixelSize: 12 }
        }
        HoverHandler { id: chHov }
        TapHandler { enabled: ch.available; onTapped: ch.picked() }
    }

    function pageComponent(p) {
        return ({ language: languagePage, accessibility: accessibilityPage, wifi: wifiPage, migrate: migratePage,
            terms: termsPage, account: accountPage, ade: toolsPage, cli: toolsPage, timezone: zonePage,
            analytics: analyticsPage, focus: focusPage, look: lookPage, browser: browserPage, finish: finishPage })[p] || null
    }

    Component {
        id: languagePage
        Row {
            spacing: 24
            Column {
                width: 300; spacing: 6
                Repeater {
                    model: ["English (Australia)", "English (US)", "English (UK)", "Français", "Español", "Deutsch", "Japanese", "Chinese (Simplified)", "Te reo Māori"]
                    Choice { required property string modelData; label: modelData; selected: s.language === modelData; onPicked: s.language = modelData }
                }
            }
            Column {
                width: 300; spacing: 6
                Text { text: "Keyboard"; color: Theme.ink2; font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold }
                Repeater {
                    model: [["us", "U.S."], ["gb", "British"], ["au", "Australian"], ["fr", "French"], ["de", "German"], ["es", "Spanish"], ["jp", "Japanese"]]
                    Choice { required property var modelData; label: modelData[1]; selected: s.keymap === modelData[0]; onPicked: s.keymap = modelData[0] }
                }
                TextField { width: parent.width; placeholderText: "Try typing here"; color: Theme.ink; placeholderTextColor: Theme.ink3; font.family: Theme.font; background: Rectangle { radius: 8; color: Qt.rgba(1, 1, 1, 0.08) } }
            }
        }
    }
    Component {
        id: accessibilityPage
        Column {
            spacing: 10
            Toggle { label: "Reduce motion"; on: s.reduceMotion; onToggled: (v) => { s.reduceMotion = v; Theme.reduceMotion = v } }
            Toggle { label: "Reduce transparency"; on: s.reduceTransparency; onToggled: (v) => { s.reduceTransparency = v; Theme.reduceTransparency = v } }
            Toggle { label: "Increase contrast"; on: s.increaseContrast; onToggled: (v) => { s.increaseContrast = v; Theme.increasedContrast = v } }
            Toggle { label: "Larger text"; on: s.largerText; onToggled: (v) => s.largerText = v }
            Toggle { label: "Screen reader (Orca)"; on: s.screenReader; onToggled: (v) => s.screenReader = v }
        }
    }
    Component {
        id: wifiPage
        Column {
            spacing: 6
            Text { visible: s.networks.length === 0; text: "Looking for networks… (or continue without Wi-Fi)"; color: Theme.ink2; font.family: Theme.font; font.pixelSize: 14 }
            Repeater {
                model: s.networks
                Choice {
                    required property var modelData
                    label: modelData.ssid; detail: (modelData.secure ? "Secured · " : "Open · ") + modelData.signal + "%"
                    onPicked: Quickshell.execDetached(["sh", "-c", "nmcli dev wifi connect \"$1\" || nm-connection-editor", "sh", modelData.ssid])
                }
            }
        }
    }
    Component {
        id: migratePage
        Column {
            spacing: 8
            Choice { label: "Not now"; detail: "Start fresh."; selected: s.migrateFrom === ""; onPicked: s.migrateFrom = "" }
            Choice { label: "From a Linux home folder or a backup"; detail: "Type the folder (under /home, /run/media or /mnt); files are copied without replacing new ones."; selected: s.migrateFrom !== "" ; onPicked: if (s.migrateFrom === "") s.migrateFrom = "/run/media/" }
            TextField {
                visible: s.migrateFrom !== ""
                width: parent.width; text: s.migrateFrom; onTextEdited: s.migrateFrom = text
                color: Theme.ink; font.family: Theme.mono; background: Rectangle { radius: 8; color: Qt.rgba(1, 1, 1, 0.08) }
            }
        }
    }
    Component {
        id: termsPage
        Column {
            spacing: 12
            Rectangle {
                width: parent.width; height: 220; radius: 12; color: Qt.rgba(0, 0, 0, 0.25)
                Flickable {
                    anchors.fill: parent; anchors.margins: 14; contentHeight: lic.implicitHeight; clip: true
                    Text {
                        id: lic; width: parent.width; wrapMode: Text.WordWrap; color: Theme.ink2; font.family: Theme.font; font.pixelSize: 13
                        text: "nexiloopOS is free software, released under the GNU General Public License, version 3 or later. It includes Linux, Hyprland, Quickshell, Cupertino (GPL-3.0), zgx (MIT), Inter and Geist fonts (SIL OFL) and many other open-source projects, each under its own licence; the full texts are in /usr/share/licenses. There is no warranty. AI tools you choose are installed from their makers' official sources under their own terms."
                    }
                }
            }
            Toggle { label: "I have read and agree"; on: s.agreed; onToggled: (v) => s.agreed = v }
        }
    }
    Component {
        id: accountPage
        Column {
            spacing: 10
            Row {
                spacing: 18
                Rectangle {
                    width: 72; height: 72; radius: 36; color: "#1c1c1e"; border.width: 1; border.color: Qt.rgba(1, 1, 1, 0.2)
                    PixelLogo { anchors.centerIn: parent; cell: 4 }
                }
                Column {
                    spacing: 8; width: 420
                    TextField { width: parent.width; placeholderText: "Full name"; text: s.fullName; onTextEdited: s.fullName = text; color: Theme.ink; placeholderTextColor: Theme.ink3; font.family: Theme.font; background: Rectangle { radius: 8; color: Qt.rgba(1, 1, 1, 0.08) } }
                    TextField { width: parent.width; placeholderText: "Account name"; text: s.account; onTextEdited: { s.accountEdited = true; s.account = text } color: Theme.ink; placeholderTextColor: Theme.ink3; font.family: Theme.font; background: Rectangle { radius: 8; color: Qt.rgba(1, 1, 1, 0.08) } }
                    TextField { width: parent.width; placeholderText: "Password"; echoMode: TextInput.Password; onTextEdited: s.password = text; color: Theme.ink; placeholderTextColor: Theme.ink3; font.family: Theme.font; background: Rectangle { radius: 8; color: Qt.rgba(1, 1, 1, 0.08) } }
                    TextField { width: parent.width; placeholderText: "Verify password"; echoMode: TextInput.Password; onTextEdited: s.password2 = text; color: Theme.ink; placeholderTextColor: Theme.ink3; font.family: Theme.font; background: Rectangle { radius: 8; color: Qt.rgba(1, 1, 1, 0.08) } }
                }
            }
            Text { text: (s.account !== "" || s.password !== "") ? s.accountError() : ""; color: "#ff9f0a"; font.family: Theme.font; font.pixelSize: 12 }
        }
    }
    Component {
        id: toolsPage
        Column {
            spacing: 10
            Grid {
                width: parent.width; columns: 3; columnSpacing: 8; rowSpacing: 8
                Repeater {
                    model: s.catalogue.filter(t => t.kind === s.pageId)
                    Choice {
                        required property var modelData
                        width: (body.width - 16) / 3
                        label: modelData.name
                        detail: modelData.linux === false ? "Not available for Linux yet" + (modelData.alternative ? " · try " + modelData.alternative : "") : modelData.desc
                        available: modelData.linux !== false
                        selected: !!s.tools[modelData.id]
                        onPicked: { const t = Object.assign({}, s.tools); t[modelData.id] = !t[modelData.id]; s.tools = t }
                    }
                }
            }
            Column {
                visible: s.pageId === "cli"
                spacing: 4
                Toggle { label: "Allow agents to control the desktop"; on: s.agentsControl; onToggled: (v) => s.agentsControl = v }
                Toggle { label: "Agents work in their own isolated desktop by default"; on: s.agentsIsolated; onToggled: (v) => s.agentsIsolated = v }
            }
        }
    }
    Component {
        id: zonePage
        Column {
            spacing: 8
            TextField { id: zq; width: parent.width; placeholderText: "Search cities and zones"; color: Theme.ink; placeholderTextColor: Theme.ink3; font.family: Theme.font; background: Rectangle { radius: 8; color: Qt.rgba(1, 1, 1, 0.08) } }
            ListView {
                width: parent.width; height: body.height - 50; clip: true; spacing: 4
                model: s.zones.filter(z => zq.text === "" ? z.indexOf("Australia/") === 0 || z === s.timezone : z.toLowerCase().indexOf(zq.text.toLowerCase()) >= 0).slice(0, 60)
                delegate: Choice { required property string modelData; width: ListView.view.width; label: modelData.replace(/_/g, " "); selected: s.timezone === modelData; onPicked: s.timezone = modelData }
            }
        }
    }
    Component {
        id: analyticsPage
        Column { spacing: 10; Toggle { label: "Share anonymous crash reports"; on: s.analytics; onToggled: (v) => s.analytics = v } }
    }
    Component {
        id: focusPage
        Column { spacing: 10; Toggle { label: "Focus every night, 10 pm to 7 am"; on: s.focusSchedule; onToggled: (v) => s.focusSchedule = v } }
    }
    Component {
        id: lookPage
        Column {
            spacing: 18
            Row {
                spacing: 14
                Repeater {
                    model: [["light", "Light"], ["dark", "Dark"], ["auto", "Auto"]]
                    Choice { required property var modelData; width: 150; label: modelData[1]; selected: s.lookMode === modelData[0]; onPicked: { s.lookMode = modelData[0]; Theme.dark = modelData[0] !== "light" } }
                }
            }
            Row {
                spacing: 14
                Repeater {
                    model: [["normal", "Normal", "Calm and opaque"], ["acrylic", "Acrylic", "An even frost"], ["glass", "Glass", "Liquid Glass, lensed edges"]]
                    Choice { required property var modelData; width: 220; label: modelData[1]; detail: modelData[2]; selected: s.material === modelData[0]; onPicked: { s.material = modelData[0]; Theme.appearanceMode = modelData[0] } }
                }
            }
            Text { text: "The dock, top bar and notch change as you choose."; color: Theme.ink2; font.family: Theme.font; font.pixelSize: 13 }
        }
    }
    Component {
        id: browserPage
        Column {
            spacing: 8
            Choice { label: "Ask"; detail: Quickshell.env("NEXILOOP_HAS_ASK") === "1" ? "Installed" : "Installed when its Linux build is available"; selected: s.browser === "ask"; onPicked: s.browser = "ask" }
            Choice { label: "Firefox"; detail: "Installed"; selected: s.browser === "firefox"; onPicked: s.browser = "firefox" }
        }
    }
    Component {
        id: finishPage
        Column {
            spacing: 14
            Text { text: "Account: " + (s.fullName || s.account) + "  ·  " + s.timezone + "  ·  " + s.material; color: Theme.ink; font.family: Theme.font; font.pixelSize: 14 }
            Text { text: "AI tools: " + (Object.keys(s.tools).filter(k => s.tools[k]).join(", ") || "none"); color: Theme.ink2; font.family: Theme.font; font.pixelSize: 13 }
            Item {
                width: 64; height: 64; anchors.horizontalCenter: parent.horizontalCenter; visible: s.applying
                Rectangle { anchors.fill: parent; radius: 32; color: "transparent"; border.width: 4; border.color: Qt.rgba(1, 1, 1, 0.15) }
                Item {
                    anchors.fill: parent
                    Rectangle { x: 27; y: 0; width: 10; height: 10; radius: 5; color: Theme.accent }
                    NumberAnimation on rotation { from: 0; to: 360; duration: 1200; loops: Animation.Infinite; running: s.applying }
                }
            }
        }
    }
}

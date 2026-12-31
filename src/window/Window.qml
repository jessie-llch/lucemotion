import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Lucemotion

ApplicationWindow {
    id: win
    required property var settings
    readonly property var now: settings.now
    property int tab: 0
    readonly property string fit: now.fit.split(" ")[0]
    Timer { interval: 1500; repeat: true; running: win.fit === "working" || win.fit === "again"; onTriggered: win.settings.look() }
    readonly property var tabs: [
        { name: "Opening", move: "open", key: "Open", styles: ["genie", "zoom", "unroll", "stretch", "tilt", "drop", "point", "rise", "fade", "none"] },
        { name: "Closing", move: "close", key: "Close", styles: ["genie", "zoom", "unroll", "stretch", "tilt", "drop", "point", "rise", "fade", "none"] },
        { name: "Minimizing", move: "minimize", key: "Minimize", styles: ["genie", "drop", "zoom", "fade", "none"] },
        { name: "Resizing", move: "resize", key: "Resize", styles: ["spring", "none"] }]
    readonly property var names: ({ zoom: "Zoom", unroll: "Unroll", stretch: "Stretch", tilt: "Tilt", drop: "Drop", point: "Pointer", rise: "Rise", fade: "Fade", genie: "Genie", spring: "Spring", none: "None" })
    readonly property var here: tabs[tab]
    readonly property string picked: here.key === "Resize" ? (now.Resize ? "spring" : "none") : now[here.key]

    readonly property color ink: pal.windowText
    readonly property color ground: pal.base
    readonly property bool night: ground.hslLightness < 0.5
    readonly property color accent: "#d2557c"
    function soft(a) { return Qt.alpha(ink, a); }
    SystemPalette { id: pal }

    title: "Lucemotion"
    width: 860; height: 640; minimumWidth: 520; minimumHeight: 480
    visible: true
    color: ground
    font.pixelSize: 15

    signal tick(real seconds)
    FrameAnimation { running: win.visible && win.visibility !== Window.Minimized && !win.now.still; onTriggered: win.tick(frameTime) }

    component Chip: Button {
        id: chip
        property bool on: false
        implicitHeight: 40; leftPadding: 16; rightPadding: 16
        Accessible.role: Accessible.RadioButton; Accessible.checked: on
        contentItem: Text { text: chip.text; color: chip.on ? win.ground : win.ink; font.pixelSize: 15; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 11; color: chip.on ? win.ink : win.soft(chip.hovered ? 0.08 : 0); border.width: chip.visualFocus ? 3 : 0; border.color: "#4aa8ff" }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }
    component Toggle: Switch {
        id: toggle
        padding: 0; implicitWidth: 48; implicitHeight: 28
        indicator: Rectangle { width: 48; height: 28; radius: 14; color: toggle.checked ? win.ink : win.soft(0.22); border.width: toggle.visualFocus ? 3 : 0; border.color: "#4aa8ff"
            Rectangle { x: toggle.checked ? 23 : 3; y: 3; width: 22; height: 22; radius: 11; color: win.ground; Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } } } }
    }
    component Slide: RowLayout {
        id: line
        property string name
        property string unit
        property alias from: s.from
        property alias to: s.to
        property alias step: s.stepSize
        property real value
        signal chosen(int v)
        spacing: 14
        Text { text: line.name; color: win.ink; font.pixelSize: 15; Layout.preferredWidth: 70 }
        Slider {
            id: s
            Layout.fillWidth: true; Layout.minimumWidth: 90; implicitHeight: 32; value: line.value; snapMode: Slider.SnapAlways; Accessible.name: line.name
            onPressedChanged: if (!pressed) line.chosen(value)
            onMoved: if (!pressed) line.chosen(value)
            background: Rectangle { y: (s.height - 4) / 2; width: s.width; height: 4; radius: 2; color: win.soft(0.18); Rectangle { width: s.visualPosition * (s.width - 20) + 10; height: 4; radius: 2; color: win.ink } }
            handle: Rectangle { x: s.visualPosition * (s.width - 20); y: (s.height - 20) / 2; width: 20; height: 20; radius: 10; color: win.ink; border.width: s.visualFocus ? 3 : 0; border.color: "#4aa8ff" }
        }
        Text { text: Math.round(s.value) + line.unit; color: win.soft(0.72); font.pixelSize: 15; horizontalAlignment: Text.AlignRight; Layout.preferredWidth: 62 }
    }
    // An evening behind the sample, drawn once
    component Evening: Canvas {
        property bool dock: false
        onDockChanged: requestPaint()
        onPaint: {
            const g = getContext("2d"), W = width, H = height, T = 2 * Math.PI; let s = g.createLinearGradient(0, 0, 0, H * .72);
            s.addColorStop(0, "#3a2650"); s.addColorStop(.55, "#a14c72"); s.addColorStop(1, "#efa27f"); g.fillStyle = s; g.fillRect(0, 0, W, H);
            s = g.createRadialGradient(W * .76, H * .52, 0, W * .76, H * .52, H * .5); s.addColorStop(0, "rgba(255,226,184,.7)"); s.addColorStop(1, "rgba(255,226,184,0)"); g.fillStyle = s; g.fillRect(0, 0, W, H);
            for (const [f, y, a, n, p] of [["#a65478", .6, .05, 1.3, .4], ["#74386a", .7, .07, 1, 2.1], ["#472351", .8, .06, 1.5, 4], ["#28143a", .9, .045, 1.1, 5.4]]) { g.fillStyle = f; g.beginPath(); g.moveTo(0, H); for (let i = 0; i <= 60; ++i) { const x = i / 60; g.lineTo(x * W, H * (y - a * Math.sin(x * T * n + p) - a * .4 * Math.sin(x * T * n * 2.3 + p * 2))); } g.lineTo(W, H); g.fill(); }
            if (dock) { const d = H * .1; g.fillStyle = "rgba(255,255,255,.28)"; g.beginPath(); g.roundedRect(W / 2 - d * 2.1, H * .935 - d * .65, d * 4.2, d * 1.3, d * .4, d * .4); g.fill(); [-1.25, 0, 1.25].forEach((x) => { g.fillStyle = x ? "rgba(255,255,255,.55)" : "#d2557c"; g.beginPath(); g.roundedRect(W / 2 + x * d - d * .4, H * .935 - d * .4, d * .8, d * .8, d * .2, d * .2); g.fill(); }); }
        }
    }

    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24; spacing: 18
        RowLayout {
            Layout.fillWidth: true; spacing: 16
            ColumnLayout {
                spacing: 2
                Text { text: "Window motion"; color: win.ink; font.pixelSize: 26; font.weight: Font.DemiBold }
                Text { Layout.fillWidth: true; wrapMode: Text.Wrap; color: win.now.works && win.fit !== "failed" ? win.soft(0.72) : win.accent; font.pixelSize: 15
                    text: win.fit === "working" ? "Lucemotion is being fitted to your version of KDE. This takes about a minute." : win.fit === "again" ? "KDE is just being updated. Lucemotion tries again in a few minutes." : win.fit === "failed" ? "It does not fit this version of KDE yet. KDE's own animations are used until there is an update." : !win.now.works ? "It fits KDE's new version, which is used after you sign in again." : win.now.still ? "Animations are switched off in KDE's settings, so nothing moves." : win.now.on ? "Every window moves like this. Changes count at once." : "Off. KDE's own animations are used." }
            }
            Toggle { objectName: "power"; checked: win.now.on; enabled: win.fit.startsWith("ready") || win.fit === "" || win.now.on; opacity: enabled ? 1 : 0.4; Accessible.name: "Window motion"; onToggled: { win.settings.turn(checked); checked = Qt.binding(() => win.now.on); } }
        }
        Row { spacing: 6; Repeater { model: win.tabs; Chip { required property var modelData; required property int index; text: modelData.name; on: win.tab === index; onClicked: win.tab = index } } }
        ScrollView {
            id: scroll
            Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth
            GridLayout {
                id: grid
                width: scroll.availableWidth; columns: Math.max(2, Math.min(5, Math.floor(width / 150))); columnSpacing: 14; rowSpacing: 14
                Repeater {
                    model: win.here.styles
                    AbstractButton {
                        id: tile
                        required property string modelData
                        required property int index
                        readonly property bool on: modelData === win.picked
                        objectName: "tile-" + modelData
                        Layout.fillWidth: true; Layout.preferredWidth: 1
                        implicitHeight: width * 0.66 + 34
                        text: win.names[modelData]
                        Accessible.role: Accessible.RadioButton; Accessible.name: text; Accessible.checked: on
                        onClicked: { win.here.key === "Resize" ? win.settings.set("Resize", modelData === "spring") : win.settings.set(win.here.key, modelData); sample.again(); }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        contentItem: Item {
                            Item {
                                id: stage
                                width: Math.floor(parent.width); height: Math.round(width * 0.66); clip: true
                                Evening { anchors.fill: parent; dock: win.here.move === "minimize" || (tile.modelData === "genie" && win.here.move !== "resize") }
                                Preview {
                                    id: sample
                                    anchors.fill: parent; night: win.night; move: win.here.move; style: tile.modelData; wait: (tile.index % 5) * 0.2 + Math.floor(tile.index / 5) * 0.13
                                    length: win.now[win.here.key + "Time"]; bounce: win.now.Bounce
                                    Connections { target: win; function onTick(seconds) { sample.advance(seconds); } }
                                }
                                Corners { anchors.fill: parent }
                            }
                            Rectangle { anchors.fill: stage; anchors.margins: -1; color: "transparent"; radius: 13; border.width: tile.visualFocus ? 3 : tile.on ? 3 : 0; border.color: tile.visualFocus ? "#4aa8ff" : win.accent }
                            Text { anchors.top: stage.bottom; anchors.topMargin: 7; text: tile.text; color: win.ink; font.pixelSize: 15; font.weight: tile.on ? Font.Bold : Font.Normal }
                        }
                    }
                }
            }
        }
        GridLayout {
            Layout.fillWidth: true; columns: win.width > 720 ? 2 : 1; columnSpacing: 36; rowSpacing: 4
            Slide { objectName: "length"; name: "Length"; unit: " ms"; from: 100; to: 1200; step: 20; value: win.now[win.here.key + "Time"]; enabled: win.picked !== "none"; opacity: enabled ? 1 : 0.4; Layout.fillWidth: true; onChosen: (v) => win.settings.set(win.here.key + "Time", v) }
            Slide { objectName: "bounce"; name: "Bounce"; unit: " %"; from: 0; to: 50; step: 2; value: win.now.Bounce; Layout.fillWidth: true; onChosen: (v) => win.settings.set("Bounce", v) }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 12
            Text { text: "Weak graphics"; color: win.ink; font.pixelSize: 15 }
            Row { spacing: 4; Repeater { model: [["auto", "Automatic"], ["on", "Simple motion"], ["off", "Full motion"]]; Chip { required property var modelData; text: modelData[1]; on: win.now.Light === modelData[0]; onClicked: win.settings.set("Light", modelData[0]) } } }
            Item { Layout.fillWidth: true }
            Chip { objectName: "reset"; text: "Back to normal"; Accessible.role: Accessible.Button; onClicked: win.settings.reset() }
        }
    }
    // Rounds the samples off in the colour of the window
    component Corners: Canvas {
        property color c: win.ground
        onCChanged: requestPaint()
        onPaint: { const g = getContext("2d"), r = 12; g.clearRect(0, 0, width, height); g.fillStyle = c; for (const [x, y, sx, sy] of [[0, 0, 1, 1], [width, 0, -1, 1], [0, height, 1, -1], [width, height, -1, -1]]) { g.beginPath(); g.moveTo(x, y); g.lineTo(x + sx * r, y); g.quadraticCurveTo(x, y, x, y + sy * r); g.closePath(); g.fill(); } }
    }
}

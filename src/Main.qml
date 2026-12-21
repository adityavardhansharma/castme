import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 660
    height: 860
    minimumWidth: 520
    minimumHeight: 480
    visible: true
    title: "CastME"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    readonly property bool ready: displays.hasExternal
    readonly property string laptopName: displays.hasLaptop ? qsTr("Laptop") : qsTr("Main display")

    // "Extend right · 150% · 32 px cursor", with only what the profile holds.
    function describe(profile) {
        const sides = { left: qsTr("Extend left"), right: qsTr("Extend right"), up: qsTr("Extend up"), down: qsTr("Extend down") }
        const modes = { mirror: qsTr("Mirror"), extend: sides[profile.side], external: qsTr("External only"),
                        internal: displays.hasLaptop ? qsTr("Laptop only") : qsTr("Main only") }
        const parts = [modes[profile.mode] || qsTr("Not arranged")]
        if (profile.scale > 0) parts.push(Math.round(profile.scale * 100) + "%")
        if (profile.cursorSize > 0) parts.push(qsTr("%1 px cursor").arg(profile.cursorSize))
        return parts.join("  ·  ")
    }

    function pick(mode) { if (ready) displays.apply(mode) }
    function extend(side) { if (ready) displays.extendTo(side) }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequences: ["Q", "Escape"]; context: Qt.ApplicationShortcut
               onActivated: win.helpVisible ? win.helpVisible = false : Qt.quit() }
    Shortcut { sequences: ["1", "Space"]; context: Qt.ApplicationShortcut; onActivated: win.pick("mirror") }
    Shortcut { sequence: "2"; context: Qt.ApplicationShortcut; onActivated: win.pick("extend") }
    Shortcut { sequence: "3"; context: Qt.ApplicationShortcut; onActivated: win.pick("external") }
    Shortcut { sequence: "4"; context: Qt.ApplicationShortcut; onActivated: win.pick("internal") }
    Shortcut { sequence: "Left"; context: Qt.ApplicationShortcut; onActivated: win.extend("left") }
    Shortcut { sequence: "Right"; context: Qt.ApplicationShortcut; onActivated: win.extend("right") }
    Shortcut { sequence: "Up"; context: Qt.ApplicationShortcut; onActivated: win.extend("up") }
    Shortcut { sequence: "Down"; context: Qt.ApplicationShortcut; onActivated: win.extend("down") }
    Shortcut { sequences: ["+", "="]; context: Qt.ApplicationShortcut; onActivated: cursor.bigger() }
    Shortcut { sequences: ["-", "_"]; context: Qt.ApplicationShortcut; onActivated: cursor.smaller() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ScrollView {
            id: scroller
            anchors.fill: parent
            contentWidth: availableWidth
            clip: true

        ColumnLayout {
            x: 22
            y: 22
            width: scroller.availableWidth - 44
            spacing: 14

            // Which displays are connected.
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                Label {
                    text: "CastME"
                    font.pixelSize: 22
                    font.weight: Font.Bold
                    color: "#f4f4f6"
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: displays.displays
                        Rectangle {
                            height: 26
                            width: chip.implicitWidth + 20
                            radius: Math.min(13, theme.radius)
                            color: "#18181c"
                            border.color: modelData.disabled ? "#2a2a30" : "#3a3a42"
                            Label {
                                id: chip
                                anchors.centerIn: parent
                                font.pixelSize: 12
                                color: modelData.disabled ? "#6a6a72" : "#c8c8ce"
                                text: (modelData.primary ? win.laptopName
                                                         : modelData.label)
                                      + "  ·  " + modelData.width + "×" + modelData.height
                                      + (modelData.disabled ? "  ·  " + qsTr("off") : "")
                            }
                        }
                    }
                }
            }

            Label {
                visible: !win.ready && displays.error === ""
                text: qsTr("Plug in a TV, monitor, or projector to choose how it's used.")
                color: "#a0a0a8"
                font.pixelSize: 14
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                rowSpacing: 12
                columnSpacing: 12

                ModeCard {
                    Layout.fillWidth: true; Layout.preferredHeight: 196
                    kind: "mirror"; key: "1"
                    title: qsTr("Mirror")
                    subtitle: qsTr("The same picture on both screens.")
                    active: win.ready && displays.mode === "mirror"
                    enabledCard: win.ready
                    onPicked: win.pick("mirror")
                }
                ModeCard {
                    id: extendCard
                    Layout.fillWidth: true; Layout.preferredHeight: 196
                    kind: "extend"; key: "2"
                    title: qsTr("Extend")
                    subtitle: qsTr("Use it as a second screen.")
                    active: win.ready && displays.mode === "extend"
                    enabledCard: win.ready
                    onPicked: win.pick("extend")
                    extra: Row {
                        spacing: 6
                        Repeater {
                            model: [
                                { side: "left", glyph: "←" },
                                { side: "right", glyph: "→" },
                                { side: "up", glyph: "↑" },
                                { side: "down", glyph: "↓" }
                            ]
                            Rectangle {
                                width: 30; height: 24
                                radius: Math.min(4, theme.radius)
                                readonly property bool current: displays.extendSide === modelData.side
                                color: current ? theme.accent : (sideHover.hovered ? "#2a2a31" : "#202026")
                                Label {
                                    anchors.centerIn: parent
                                    text: modelData.glyph
                                    font.pixelSize: 14
                                    color: parent.current ? theme.accentForeground : "#c8c8ce"
                                }
                                HoverHandler { id: sideHover }
                                MouseArea {
                                    anchors.fill: parent
                                    enabled: win.ready
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: win.extend(modelData.side)
                                }
                                ToolTip.visible: sideHover.hovered
                                ToolTip.delay: 500
                                ToolTip.text: modelData.side === "left" ? qsTr("Second screen on the left")
                                            : modelData.side === "right" ? qsTr("Second screen on the right")
                                            : modelData.side === "up" ? qsTr("Second screen above")
                                            : qsTr("Second screen below")
                            }
                        }
                    }
                }
                ModeCard {
                    Layout.fillWidth: true; Layout.preferredHeight: 196
                    kind: "external"; key: "3"
                    title: qsTr("External only")
                    subtitle: displays.hasLaptop ? qsTr("Turn the laptop screen off.")
                                                 : qsTr("Turn the main display off.")
                    active: win.ready && displays.mode === "external"
                    enabledCard: win.ready
                    onPicked: win.pick("external")
                }
                ModeCard {
                    Layout.fillWidth: true; Layout.preferredHeight: 196
                    kind: "internal"; key: "4"
                    title: displays.hasLaptop ? qsTr("Laptop only") : qsTr("Main only")
                    subtitle: qsTr("Turn the external display off.")
                    active: win.ready && displays.mode === "internal"
                    enabledCard: win.ready
                    onPicked: win.pick("internal")
                }
            }

            Label {
                visible: displays.error !== ""
                text: displays.error
                color: "#ff6b6b"
                font.pixelSize: 13
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }

            // The displays CastME remembers, each with its own choices.
            Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; height: 1; color: "#24242a" }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    text: qsTr("Profiles")
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: "#ececf0"
                }
                Label {
                    text: displays.hasExternal
                          ? qsTr("Arrangement, scaling, and cursor size are saved for %1 and come back when you reconnect it.").arg(displays.profileName)
                          : qsTr("Each display you connect gets its own arrangement, scaling, and cursor size.")
                    color: "#6a6a72"
                    font.pixelSize: 12
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                }
            }
            Repeater {
                model: displays.profiles
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: modelData.name
                            color: "#c8c8ce"
                            font.pixelSize: 14
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: win.describe(modelData)
                            color: "#6a6a72"
                            font.pixelSize: 12
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                    Label {
                        visible: modelData.connected
                        text: qsTr("Connected")
                        color: theme.accent
                        font.pixelSize: 12
                    }
                    Button {
                        text: qsTr("Forget")
                        flat: true
                        onClicked: displays.forgetProfile(modelData.key)
                        ToolTip.visible: hovered
                        ToolTip.delay: 500
                        ToolTip.text: qsTr("It starts fresh the next time it's connected")
                    }
                }
            }

            // What a display gets the first time it is plugged in.
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Label {
                    text: qsTr("Start new displays with")
                    color: "#c8c8ce"
                    font.pixelSize: 14
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                ComboBox {
                    id: connectBox
                    Layout.preferredWidth: 190
                    textRole: "label"
                    valueRole: "value"
                    model: [
                        { value: "mirror", label: qsTr("Mirror") },
                        { value: "extend", label: qsTr("Extend") },
                        { value: "external", label: qsTr("External only") },
                        { value: "internal", label: displays.hasLaptop ? qsTr("Laptop only") : qsTr("Main only") },
                        { value: "keep", label: qsTr("Do nothing") }
                    ]
                    currentIndex: ["mirror", "extend", "external", "internal", "keep"].indexOf(displays.connectMode)
                    onActivated: displays.connectMode = currentValue
                }
            }


            // How big things look: each display's scale and the pointer size.
            Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; height: 1; color: "#24242a" }
            Label {
                text: qsTr("Size")
                font.pixelSize: 16
                font.weight: Font.DemiBold
                color: "#ececf0"
            }

            Repeater {
                model: displays.displays
                RowLayout {
                    id: scaleRow
                    visible: !modelData.disabled && modelData.mirrorOf === ""
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: qsTr("Scaling · %1").arg(modelData.primary ? win.laptopName
                                                    : modelData.label)
                            color: "#c8c8ce"
                            font.pixelSize: 14
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: qsTr("Bigger makes text and windows larger.")
                            color: "#6a6a72"
                            font.pixelSize: 12
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                    ComboBox {
                        Layout.preferredWidth: 190
                        textRole: "label"
                        valueRole: "value"
                        model: modelData.scales
                        currentIndex: {
                            for (let i = 0; i < modelData.scales.length; ++i)
                                if (Math.abs(modelData.scales[i].value - modelData.scale) < 0.01)
                                    return i
                            return -1
                        }
                        onActivated: displays.setScale(modelData.name, currentValue)
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        text: qsTr("Cursor size")
                        color: "#c8c8ce"
                        font.pixelSize: 14
                    }
                    Label {
                        text: qsTr("%1 px").arg(cursor.size)
                        color: "#6a6a72"
                        font.pixelSize: 12
                    }
                }
                RoundButton {
                    text: "−"
                    font.pixelSize: 18
                    flat: true
                    enabled: cursor.size > cursor.minimum
                    onClicked: cursor.smaller()
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("Smaller (−)")
                }
                Slider {
                    id: cursorSlider
                    Layout.preferredWidth: 170
                    from: cursor.minimum
                    to: cursor.maximum
                    stepSize: 4
                    snapMode: Slider.SnapAlways
                    value: cursor.size
                    // Applied once the handle is let go, not on every pixel.
                    onPressedChanged: if (!pressed && Math.round(value) !== cursor.size) cursor.setSize(Math.round(value))
                }
                RoundButton {
                    text: "+"
                    font.pixelSize: 18
                    flat: true
                    enabled: cursor.size < cursor.maximum
                    onClicked: cursor.bigger()
                    ToolTip.visible: hovered
                    ToolTip.delay: 500
                    ToolTip.text: qsTr("Bigger (+)")
                }
            }

            Label {
                visible: cursor.error !== ""
                text: cursor.error
                color: "#ff6b6b"
                font.pixelSize: 13
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }

            // The mouse's two side buttons.
            Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; height: 1; color: "#24242a" }
            Label {
                text: qsTr("Mouse")
                font.pixelSize: 16
                font.weight: Font.DemiBold
                color: "#ececf0"
            }

            Repeater {
                model: [
                    { button: "front", title: qsTr("Front side button"), hint: qsTr("The one nearer the tip") },
                    { button: "back", title: qsTr("Back side button"), hint: qsTr("The one nearer your palm") }
                ]
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label { text: modelData.title; color: "#c8c8ce"; font.pixelSize: 14; Layout.fillWidth: true; elide: Text.ElideRight }
                        Label { text: modelData.hint; color: "#6a6a72"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                    ComboBox {
                        Layout.preferredWidth: 260
                        textRole: "label"
                        valueRole: "value"
                        model: mouse.actions
                        readonly property string current: modelData.button === "front" ? mouse.front : mouse.back
                        currentIndex: {
                            for (let i = 0; i < mouse.actions.length; ++i)
                                if (mouse.actions[i].value === current)
                                    return i
                            return -1
                        }
                        onActivated: mouse.setAction(modelData.button, currentValue)
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: qsTr("Defaults move between workspaces, like a three-finger swipe.")
                    color: "#6a6a72"
                    font.pixelSize: 12
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                }
                Button {
                    text: qsTr("Use defaults")
                    flat: true
                    onClicked: mouse.restoreDefaults()
                }
            }

            Label {
                visible: mouse.error !== ""
                text: mouse.error
                color: "#ff6b6b"
                font.pixelSize: 13
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }

            // Start over.
            Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; height: 1; color: "#24242a" }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label { text: qsTr("Reset everything"); color: "#c8c8ce"; font.pixelSize: 14 }
                    Label {
                        text: qsTr("Puts displays, scaling, cursor, and mouse buttons back to defaults and forgets CastME's settings. Uninstalling does this too.")
                        color: "#6a6a72"
                        font.pixelSize: 12
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                    }
                }
                Button {
                    text: qsTr("Reset…")
                    onClicked: resetDialog.open()
                }
            }

            Label {
                text: qsTr("Press ? for shortcuts")
                color: "#5a5a63"
                font.pixelSize: 12
                Layout.bottomMargin: 22
            }
        }
        }
    }

    Dialog {
        id: resetDialog
        anchors.centerIn: parent
        modal: true
        title: qsTr("Reset everything?")
        standardButtons: Dialog.Cancel | Dialog.Reset
        Label {
            width: Math.min(win.width - 96, 372)
            wrapMode: Text.WordWrap
            color: "#c8c8ce"
            text: qsTr("Displays go back to your Hyprland config, the cursor to its normal size, and the side buttons to their defaults. CastME's saved settings are deleted.")
        }
        onReset: {
            displays.resetAll()
            cursor.reload()
            mouse.reload()
            close()
        }
    }

    // Every shortcut, on ?.
    Rectangle {
        anchors.fill: parent
        visible: win.helpVisible
        color: "#dd0e0e10"
        TapHandler { onTapped: win.helpVisible = false }

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width - 48, 380)
            height: helpColumn.implicitHeight + 40
            radius: theme.radius
            color: "#17171b"
            border.color: "#2e2e35"

            Column {
                id: helpColumn
                anchors.fill: parent
                anchors.margins: 20
                spacing: 10
                Label { text: qsTr("Shortcuts"); font.pixelSize: 17; font.weight: Font.DemiBold; color: "#f4f4f6" }
                Repeater {
                    model: [
                        { keys: "1 / Space", what: qsTr("Mirror") },
                        { keys: "2", what: qsTr("Extend") },
                        { keys: "← → ↑ ↓", what: qsTr("Extend to that side") },
                        { keys: "3", what: qsTr("External only") },
                        { keys: "4", what: displays.hasLaptop ? qsTr("Laptop only") : qsTr("Main only") },
                        { keys: "+ / −", what: qsTr("Bigger or smaller cursor") },
                        { keys: "?", what: qsTr("Show or hide shortcuts") },
                        { keys: "Q / Esc", what: qsTr("Quit") }
                    ]
                    RowLayout {
                        width: helpColumn.width
                        Label { text: modelData.keys; color: theme.accent; font.pixelSize: 13; Layout.preferredWidth: 110 }
                        Label { text: modelData.what; color: "#c8c8ce"; font.pixelSize: 13; Layout.fillWidth: true }
                    }
                }
            }
        }
    }
}

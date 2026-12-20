import QtQuick

// A small drawing of a laptop and an external display showing what each
// arrangement does: same picture, more room, or one of them off.
Item {
    id: root
    property string kind: "mirror"
    property string side: "right"
    property color accent: "#FFD60A"
    property bool laptop: true

    readonly property bool laptopOn: kind !== "external"
    readonly property bool externalOn: kind !== "internal"
    readonly property bool vertical: kind === "extend" && (side === "up" || side === "down")
    readonly property bool externalFirst: kind === "extend" && (side === "left" || side === "up")
    readonly property real k: vertical ? 0.72 : 1.0
    readonly property color frameOn: "#5a5a63"
    readonly property color frameOff: "#25252a"

    implicitWidth: 180
    implicitHeight: 80

    component Screen: Rectangle {
        property bool on: true
        property bool outline: false
        radius: Math.min(3, theme.radius)
        color: on ? "#1c1c21" : "#09090b"
        border.color: on ? root.frameOn : root.frameOff
        border.width: 1.5
        Behavior on color { ColorAnimation { duration: 160 } }

        // What's on the screen: the same filled window for a mirror, a
        // different outlined one for the extra room of an extended desktop.
        Rectangle {
            visible: parent.on
            anchors.centerIn: parent
            width: parent.width * (parent.outline ? 0.38 : 0.5)
            height: parent.height * (parent.outline ? 0.5 : 0.42)
            radius: Math.min(2, theme.radius)
            color: parent.outline ? "transparent" : root.accent
            border.color: root.accent
            border.width: parent.outline ? 2 : 0
        }
        Rectangle {
            visible: !parent.on
            anchors.centerIn: parent
            width: 10; height: 10; radius: 5
            color: "transparent"
            border.color: "#3a3a41"
            border.width: 1.5
        }
    }

    Component {
        id: laptopPart
        Column {
            Screen {
                width: 60 * root.k; height: 38 * root.k
                on: root.laptopOn
                anchors.horizontalCenter: parent.horizontalCenter
            }
            Rectangle {
                visible: root.laptop
                width: 74 * root.k; height: 4; radius: 2
                color: root.laptopOn ? root.frameOn : root.frameOff
                anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    Component {
        id: externalPart
        Column {
            Screen {
                width: 86 * root.k; height: 50 * root.k
                on: root.externalOn
                outline: root.kind === "extend"
                anchors.horizontalCenter: parent.horizontalCenter
            }
            Rectangle {
                visible: !root.vertical
                width: 4; height: 6
                color: root.externalOn ? root.frameOn : root.frameOff
                anchors.horizontalCenter: parent.horizontalCenter
            }
            Rectangle {
                visible: !root.vertical
                width: 30; height: 3; radius: 1.5
                color: root.externalOn ? root.frameOn : root.frameOff
                anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    // The order of the two follows the side the external display sits on.
    Grid {
        anchors.centerIn: parent
        columns: root.vertical ? 1 : 2
        spacing: root.vertical ? 4 : 14
        verticalItemAlignment: Grid.AlignBottom
        horizontalItemAlignment: Grid.AlignHCenter
        LayoutMirroring.enabled: false

        Repeater {
            model: root.externalFirst ? ["external", "laptop"] : ["laptop", "external"]
            Loader { sourceComponent: modelData === "laptop" ? laptopPart : externalPart }
        }
    }
}

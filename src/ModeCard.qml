import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// One arrangement to pick: a drawing, a name, a line on what it does, and the
// number key that picks it.
Rectangle {
    id: card
    property string kind
    property string title
    property string subtitle
    property string key
    property bool active: false
    property bool enabledCard: true
    property alias extra: extraSlot.data
    signal picked()

    radius: theme.radius
    color: hover.hovered && enabledCard ? "#1a1a1f" : "#141418"
    border.width: active ? 2 : 1
    border.color: active ? theme.accent : "#2a2a30"
    opacity: enabledCard ? 1 : 0.4
    Behavior on color { ColorAnimation { duration: 120 } }

    HoverHandler { id: hover }
    // A MouseArea rather than a TapHandler, so the extend side buttons on top
    // take their own clicks without also picking the card.
    MouseArea {
        anchors.fill: parent
        enabled: card.enabledCard
        cursorShape: Qt.PointingHandCursor
        onClicked: card.picked()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 6

        DisplayDiagram {
            Layout.fillWidth: true
            Layout.preferredHeight: 80
            kind: card.kind
            side: displays.extendSide
            accent: card.active ? theme.accent : "#8a8a93"
            laptop: displays.hasLaptop
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label {
                text: card.title
                font.pixelSize: 16
                font.weight: Font.DemiBold
                color: card.active ? theme.accent : "#ececf0"
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
            Rectangle {
                width: 22; height: 22
                radius: Math.min(4, theme.radius)
                color: "#222228"
                border.color: "#34343b"
                Label { anchors.centerIn: parent; text: card.key; font.pixelSize: 12; color: "#a0a0a8" }
            }
        }
        Label {
            text: card.subtitle
            color: "#8a8a93"
            font.pixelSize: 13
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        Item { id: extraSlot; Layout.fillWidth: true; Layout.preferredHeight: childrenRect.height; visible: children.length > 0 }
        Item { Layout.fillHeight: true }
    }
}

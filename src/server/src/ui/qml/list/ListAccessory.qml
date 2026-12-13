pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Rectangle {
    id: root
    required property string text
    property string accentColor: ""
    property bool fill: false
    property string icon: ""
    property string tooltip: ""
    property bool rowSelected: false

    color: fill ? Qt.rgba(_resolvedColor.r, _resolvedColor.g, _resolvedColor.b, Config.ui.accessoryFillAlpha) : "transparent"
    radius: fill ? Config.ui.accessoryRadius : 0
    implicitWidth: contentRow.implicitWidth + (fill ? 2 * Config.ui.accessoryPadX : 0)
    implicitHeight: Math.max(fill ? Config.ui.accessoryHeight : 0, contentRow.implicitHeight + (fill ? 2 * Config.ui.accessoryPadY : 0))

    readonly property color _resolvedColor: (rowSelected && Config.ui.hasSelectionAccessoryTextColor) ? Config.ui.selectionAccessoryTextColor : (accentColor !== "" ? accentColor : Theme.textMuted)
    readonly property int _iconSize: root.text === "" ? Config.ui.accessoryIconSize : Config.ui.accessoryInlineIconSize

    Row {
        id: contentRow
        anchors.centerIn: parent
        spacing: Config.ui.accessoryInlineGap

        ViciImage {
            visible: root.icon !== ""
            source: root.icon
            width: root._iconSize
            height: root._iconSize
            sourceSize: Qt.size(width, height)
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            text: root.text
            color: root._resolvedColor
            font.pointSize: (Config.ui.accessoryFontSize > 0 ? Config.ui.accessoryFontSize : Theme.smallerFontSize) + Config.ui.accessoryFontDelta
            font.weight: Config.ui.accessoryFontWeight
        }
    }

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: root.tooltip !== ""
        acceptedButtons: Qt.NoButton

        ViciToolTip {
            visible: hoverArea.containsMouse && HoverActivation.active && root.tooltip !== ""
            text: root.tooltip
        }
    }
}

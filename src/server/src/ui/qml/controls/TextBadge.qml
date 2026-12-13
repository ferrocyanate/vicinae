pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Item {
    id: root

    required property string text
    property color contentColor: Theme.textMuted
    property bool renderSpaceIcon: false

    readonly property color _surfaceColor: Qt.rgba(root.contentColor.r, root.contentColor.g, root.contentColor.b, 0.08)
    readonly property color _borderColor: Qt.rgba(root.contentColor.r, root.contentColor.g, root.contentColor.b, 0.14)
    readonly property bool _hasSpaceTokens: root.renderSpaceIcon && root.text.indexOf(" ") !== -1
    readonly property var _spaceSegments: _hasSpaceTokens ? (root.text.match(/ |[^ ]+/g) || []) : []
    readonly property int _spaceIconSize: Math.max(11, Math.min(16, badgeBody.implicitHeight - 6))

    implicitWidth: badgeBody.implicitWidth
    implicitHeight: badgeBody.implicitHeight
    width: implicitWidth
    height: implicitHeight

    Item {
        id: badgeBody
        implicitHeight: 20
        implicitWidth: (root._hasSpaceTokens ? badgeTokenRow.implicitWidth : badgeLabel.implicitWidth) + 12
        anchors.fill: parent

        Rectangle {
            anchors.fill: parent
            radius: Config.ui.aliasRadius
            color: root._surfaceColor
            border.width: 1
            border.color: root._borderColor
        }

        Text {
            id: badgeLabel
            visible: !root._hasSpaceTokens
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width - 12)
            text: root.text
            color: root.contentColor
            font.family: Theme.fontFamily
            font.pointSize: Theme.smallerFontSize + Config.ui.aliasFontDelta
            font.weight: Font.Medium
            maximumLineCount: 1
            elide: Text.ElideRight
        }

        Row {
            id: badgeTokenRow
            visible: root._hasSpaceTokens
            anchors.centerIn: parent
            spacing: 3

            Repeater {
                model: root._spaceSegments

                delegate: Item {
                    id: segItem
                    required property string modelData
                    readonly property bool isSpace: modelData === " "

                    implicitHeight: badgeBody.implicitHeight
                    implicitWidth: isSpace ? spaceIcon.width : segLabel.implicitWidth

                    ViciImage {
                        id: spaceIcon
                        visible: segItem.isSpace
                        anchors.centerIn: parent
                        width: root._spaceIconSize
                        height: root._spaceIconSize
                        sourceSize: Qt.size(width, height)
                        source: visible ? Img.icon(BuiltinIcon.SpaceKey).withFillColor(root.contentColor) : ""
                    }

                    Text {
                        id: segLabel
                        visible: !segItem.isSpace
                        anchors.centerIn: parent
                        text: segItem.modelData
                        color: root.contentColor
                        font.family: Theme.fontFamily
                        font.pointSize: Theme.smallerFontSize + Config.ui.aliasFontDelta
                        font.weight: Font.Medium
                        maximumLineCount: 1
                    }
                }
            }
        }
    }
}

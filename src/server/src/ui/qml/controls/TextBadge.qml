pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Item {
    id: root

    required property string text
    property color contentColor: Theme.textMuted
    property bool renderSpaceIcon: false
    property int badgeHeight: Config.ui.aliasHeight
    property int badgeMinWidth: Config.ui.aliasMinWidth
    property int badgeHorizontalPadding: Config.ui.aliasHorizontalPadding
    property int badgeRadius: Config.ui.aliasRadius
    property real badgeFontSize: Config.ui.aliasFontSize > 0 ? Config.ui.aliasFontSize : Theme.smallerFontSize + Config.ui.aliasFontDelta
    property int badgeFontWeight: Config.ui.aliasFontWeight
    property int badgeBorderWidth: Config.ui.aliasBorderWidth
    property real badgeSurfaceAlpha: Config.ui.aliasSurfaceAlpha
    property real badgeBorderAlpha: Config.ui.aliasBorderAlpha
    property int badgeSpaceIconSize: Config.ui.aliasSpaceIconSize
    property int badgeContentOffsetX: 0
    property int badgeContentOffsetY: 0

    readonly property color _surfaceColor: Qt.rgba(root.contentColor.r, root.contentColor.g, root.contentColor.b, root.badgeSurfaceAlpha)
    readonly property color _borderColor: Qt.rgba(root.contentColor.r, root.contentColor.g, root.contentColor.b, root.badgeBorderAlpha)
    readonly property bool _hasSpaceTokens: root.renderSpaceIcon && root.text.indexOf(" ") !== -1
    readonly property var _spaceSegments: _hasSpaceTokens ? (root.text.match(/ |[^ ]+/g) || []) : []
    readonly property int _spaceIconSize: root.badgeSpaceIconSize

    implicitWidth: badgeBody.implicitWidth
    implicitHeight: badgeBody.implicitHeight
    width: implicitWidth
    height: implicitHeight

    Item {
        id: badgeBody
        implicitHeight: root.badgeHeight
        implicitWidth: Math.max(root.badgeMinWidth, (root._hasSpaceTokens ? badgeTokenRow.implicitWidth : badgeLabel.implicitWidth) + 2 * root.badgeHorizontalPadding)
        anchors.fill: parent

        Rectangle {
            anchors.fill: parent
            radius: root.badgeRadius
            color: root._surfaceColor
            border.width: root.badgeBorderWidth
            border.color: root._borderColor
        }

        Text {
            id: badgeLabel
            visible: !root._hasSpaceTokens
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: root.badgeContentOffsetX
            anchors.verticalCenterOffset: root.badgeContentOffsetY
            width: Math.min(implicitWidth, Math.max(0, parent.width - 2 * root.badgeHorizontalPadding))
            text: root.text
            color: root.contentColor
            font.family: Theme.fontFamily
            font.pointSize: root.badgeFontSize
            font.weight: root.badgeFontWeight
            maximumLineCount: 1
            elide: Text.ElideRight
        }

        Row {
            id: badgeTokenRow
            visible: root._hasSpaceTokens
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: root.badgeContentOffsetX
            anchors.verticalCenterOffset: root.badgeContentOffsetY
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
                        font.pointSize: root.badgeFontSize
                        font.weight: root.badgeFontWeight
                        maximumLineCount: 1
                    }
                }
            }
        }
    }
}

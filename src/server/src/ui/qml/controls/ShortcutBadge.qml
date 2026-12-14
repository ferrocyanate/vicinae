pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Item {
    id: root

    property var tokens: []
    property color contentColor: Theme.foreground
    property bool keycaps: true
    property int keycapSize: Config.ui.keycapHeight
    property int keycapMinWidth: Config.ui.keycapMinWidth
    property int keycapPadding: Config.ui.keycapHorizontalPadding
    property int keycapCompactPadding: Config.ui.keycapCompactPadding
    property int keycapRadius: Config.ui.keycapRadius
    property int keycapSpacing: Config.ui.keycapSpacing
    property int keycapIconSize: Config.ui.keycapIconSize
    property int keycapBorderWidth: Config.ui.keycapBorderWidth
    property real keycapFontSize: Config.ui.keycapFontSize
    property real keycapFontDelta: Config.ui.keycapFontDelta
    property int keycapFontWeight: Config.ui.keycapFontWeight
    property int keycapContentOffsetX: Config.ui.keycapContentOffsetX
    property int keycapContentOffsetY: Config.ui.keycapContentOffsetY

    property color surfaceColor: Qt.rgba(root.contentColor.r, root.contentColor.g, root.contentColor.b, Config.ui.keycapSurfaceAlpha >= 0 ? Config.ui.keycapSurfaceAlpha : 0.08)
    property color borderColor: Qt.rgba(root.contentColor.r, root.contentColor.g, root.contentColor.b, Config.ui.keycapBorderAlpha >= 0 ? Config.ui.keycapBorderAlpha : 0.14)

    implicitWidth: tokenRow.implicitWidth
    implicitHeight: tokenRow.implicitHeight

    Row {
        id: tokenRow
        spacing: root.keycaps ? root.keycapSpacing : 3

        Repeater {
            model: root.tokens || []

            delegate: Item {
                id: tokenItem
                required property var modelData

                readonly property var token: modelData || ({})
                readonly property string tokenText: token["text"] || ""
                readonly property int tokenIcon: token["icon"] ?? -1
                readonly property bool compact: tokenIcon >= 0 || tokenText.length <= 2

                implicitHeight: root.keycapSize
                implicitWidth: root.keycaps ? Math.max(compact ? Math.max(implicitHeight, root.keycapMinWidth) : root.keycapMinWidth, tokenContent.implicitWidth + 2 * (compact ? root.keycapCompactPadding : root.keycapPadding)) : tokenContent.implicitWidth

                Rectangle {
                    visible: root.keycaps
                    anchors.fill: parent
                    radius: root.keycapRadius
                    color: root.surfaceColor
                    border.width: root.keycapBorderWidth
                    border.color: root.borderColor
                }

                Item {
                    id: tokenContent
                    anchors.centerIn: parent
                    anchors.horizontalCenterOffset: root.keycapContentOffsetX
                    anchors.verticalCenterOffset: root.keycapContentOffsetY
                    implicitWidth: tokenIconItem.visible ? tokenIconItem.width : tokenLabel.implicitWidth
                    implicitHeight: tokenIconItem.visible ? tokenIconItem.height : tokenLabel.implicitHeight

                    ViciImage {
                        id: tokenIconItem
                        visible: tokenItem.tokenIcon >= 0
                        source: visible ? Img.icon(tokenItem.tokenIcon).withFillColor(root.contentColor) : ""
                        width: root.keycapIconSize
                        height: root.keycapIconSize
                        sourceSize: Qt.size(width, height)
                        anchors.centerIn: parent
                    }

                    Text {
                        id: tokenLabel
                        visible: tokenItem.tokenIcon < 0
                        text: tokenItem.tokenText
                        color: root.contentColor
                        font.family: Theme.fontFamily
                        font.pointSize: root.keycapFontSize > 0 ? root.keycapFontSize : Theme.smallerFontSize + root.keycapFontDelta
                        font.weight: root.keycapFontWeight
                        anchors.centerIn: parent
                    }
                }
            }
        }
    }
}

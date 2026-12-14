pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Vicinae

SelectableDelegate {
    id: root
    height: Config.ui.listItemHeight

    Accessible.role: Accessible.ListItem
    Accessible.name: itemTitle
    Accessible.description: itemSubtitle
    Accessible.selectable: true
    Accessible.selected: root.selected

    required property string itemTitle
    required property string itemSubtitle
    required property string itemIconSource
    required property string itemAlias
    property var itemShortcutTokens: []
    required property bool itemIsActive
    property var itemAccessory: []
    property string itemAccessoryColor: ""

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: root.appearance.rowLeftPadding
        anchors.rightMargin: root.appearance.rowRightPadding
        anchors.topMargin: Config.ui.listRowTopPadding
        anchors.bottomMargin: Config.ui.listRowBottomPadding
        spacing: Config.ui.listRowIconSpacing

        Item {
            visible: root.itemIconSource !== ""
            Layout.preferredWidth: Config.ui.listIconSize
            Layout.preferredHeight: Config.ui.listIconSize
            Layout.alignment: Qt.AlignVCenter

            ViciImage {
                anchors.fill: parent
                source: root.itemIconSource
                sourceSize: Qt.size(width, height)
                safetyMargins: true
            }

            Rectangle {
                visible: root.itemIsActive && Config.ui.listActiveDotSize > 0
                width: Config.ui.listActiveDotSize
                height: Config.ui.listActiveDotSize
                radius: width / 2
                color: Config.ui.hasListActiveDotColor ? Config.ui.listActiveDotColor : Theme.textMuted
                anchors.top: parent.bottom
                anchors.topMargin: Config.ui.listActiveDotOffset
                anchors.horizontalCenter: parent.horizontalCenter
            }
        }

        Item {
            id: textRow
            Layout.fillWidth: true
            Layout.minimumWidth: 100
            implicitHeight: titleText.implicitHeight

            readonly property real spacing: root.appearance.rowTextSpacing
            readonly property real shortcutLeadingSpace: Config.ui.listShortcutLeadingSpace
            readonly property real aliasSpace: (aliasBadge.visible ? aliasBadge.width + spacing + Math.max(0, Config.ui.aliasOffsetX) : 0) + (shortcutBadge.visible ? shortcutBadge.width + spacing + shortcutLeadingSpace + Math.max(0, Config.ui.keycapOffsetX) : 0)
            readonly property real availableForText: width - aliasSpace
            readonly property real subtitleReserved: subtitleText.visible ? Math.min(subtitleText.implicitWidth + spacing, availableForText * 0.5) : 0

            Text {
                id: titleText
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, textRow.availableForText - textRow.subtitleReserved)
                text: root.itemTitle
                color: root.selected ? root.appearance.selectedText : root.hovered ? root.appearance.hoveredText : (Config.ui.hasTitleColor ? Config.ui.titleColor : Theme.foreground)
                font.pointSize: (Config.ui.titleFontSize > 0 ? Config.ui.titleFontSize : Theme.regularFontSize) + Config.ui.titleFontDelta
                font.weight: Config.ui.titleFontWeight
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            Text {
                id: subtitleText
                visible: root.itemSubtitle !== ""
                anchors.left: titleText.right
                anchors.leftMargin: visible ? textRow.spacing : 0
                anchors.baseline: titleText.baseline
                width: Math.min(implicitWidth, Math.max(0, textRow.availableForText - titleText.width - textRow.spacing))
                text: root.itemSubtitle
                color: root.selected ? root.appearance.selectedSecondaryText : root.hovered ? root.appearance.hoveredSecondaryText : (Config.ui.hasSubtitleColor ? Config.ui.subtitleColor : Theme.textMuted)
                font.pointSize: (Config.ui.subtitleFontSize > 0 ? Config.ui.subtitleFontSize : Theme.smallerFontSize) + Config.ui.subtitleFontDelta
                font.weight: Config.ui.subtitleFontWeight
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            TextBadge {
                id: aliasBadge
                visible: root.itemAlias !== ""
                anchors.left: subtitleText.visible ? subtitleText.right : titleText.right
                anchors.leftMargin: visible ? textRow.spacing + Config.ui.aliasOffsetX : 0
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: Config.ui.aliasOffsetY
                badgeContentOffsetX: Config.ui.aliasContentOffsetX
                badgeContentOffsetY: Config.ui.aliasContentOffsetY
                renderSpaceIcon: true
                text: root.itemAlias
            }

            ShortcutBadge {
                id: shortcutBadge
                visible: Boolean(root.itemShortcutTokens && root.itemShortcutTokens.length > 0)
                anchors.left: aliasBadge.visible ? aliasBadge.right : (subtitleText.visible ? subtitleText.right : titleText.right)
                anchors.leftMargin: visible ? textRow.spacing + textRow.shortcutLeadingSpace + Config.ui.keycapOffsetX : 0
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: Config.ui.keycapOffsetY
                tokens: root.itemShortcutTokens || []
            }
        }

        ListAccessoryRow {
            rowSelected: root.selected
            accessories: {
                if (root.itemAccessory instanceof Array)
                    return root.itemAccessory;
                if (typeof root.itemAccessory === "string" && root.itemAccessory !== "")
                    return [
                        {
                            text: root.itemAccessory,
                            color: root.itemAccessoryColor,
                            fill: false
                        }
                    ];
                return [];
            }
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.maximumWidth: implicitWidth
            Layout.alignment: Qt.AlignVCenter
            clip: true
            opacity: root.quickAccessActive ? 0 : 1

            Behavior on opacity {
                NumberAnimation {
                    duration: 120
                    easing.type: Easing.OutCubic
                }
            }
        }
    }
}

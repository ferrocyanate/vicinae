pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Item {
    id: root
    readonly property LauncherAppearance appearance: (root.Window.window as LauncherWindow)?.appearance ?? fallbackAppearance
    height: appearance.sectionHeaderHeight

    LauncherAppearance {
        id: fallbackAppearance
    }

    required property string text
    property real leftPadding: Config.ui.sectionLeftPadding
    property real rightPadding: Config.ui.sectionRightPadding

    Text {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.leftPadding
        anchors.rightMargin: root.rightPadding
        anchors.verticalCenter: parent.verticalCenter
        text: root.text
        color: Config.ui.hasSectionColor ? Config.ui.sectionColor : Theme.textMuted
        font.pointSize: (Config.ui.sectionFontSize > 0 ? Config.ui.sectionFontSize : Theme.smallerFontSize) + Config.ui.sectionFontDelta
        font.weight: Config.ui.sectionFontWeight
        elide: Text.ElideRight
    }
}

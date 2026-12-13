pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Vicinae

RowLayout {
    id: root
    property bool constrained: false
    readonly property color stateColor: {
        switch (Launcher.toastStyle) {
        case 0:
            return Theme.toastSuccess;
        case 2:
            return Theme.toastWarning;
        case 3:
            return Theme.toastDanger;
        case 1:
        default:
            return Theme.toastInfo;
        }
    }
    readonly property real naturalWidth: Config.ui.statusBarToastDotSize + spacing + title.implicitWidth + (message.visible ? spacing + message.implicitWidth : 0)
    spacing: Config.ui.statusBarToastSpacing

    onVisibleChanged: {
        if (visible) {
            opacity = 0;
            showAnim.restart();
        }
    }

    NumberAnimation {
        id: showAnim
        target: root
        property: "opacity"
        from: 0
        to: 1
        duration: 180
        easing.type: Easing.OutCubic
    }

    Rectangle {
        visible: Launcher.toastStyle !== 4
        Layout.preferredWidth: Config.ui.statusBarToastDotSize
        Layout.preferredHeight: Config.ui.statusBarToastDotSize
        Layout.alignment: Qt.AlignVCenter
        radius: width / 2
        color: root.stateColor
    }

    ViciSpinner {
        visible: Launcher.toastStyle === 4
        color: Config.withAlpha(Theme.textMuted, Config.windowOpacity)
        Layout.preferredWidth: 12
        Layout.preferredHeight: 12
        Layout.alignment: Qt.AlignVCenter
    }

    Text {
        id: title
        text: Launcher.toastTitle
        color: Theme.foreground
        font.family: Theme.fontFamily
        font.pointSize: Config.ui.statusBarTextSize > 0 ? Config.ui.statusBarTextSize : Theme.smallerFontSize
        font.weight: Config.ui.statusBarPrimaryTextWeight
        elide: root.constrained ? Text.ElideRight : Text.ElideNone
        Layout.maximumWidth: root.constrained ? Math.max(0, root.width - Config.ui.statusBarToastDotSize - root.spacing - (message.visible ? 64 : 0)) : Infinity
    }

    Text {
        id: message
        text: Launcher.toastMessage
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pointSize: Config.ui.statusBarTextSize > 0 ? Config.ui.statusBarTextSize : Theme.smallerFontSize
        font.weight: Config.ui.statusBarTextWeight
        visible: Launcher.toastMessage !== ""
        maximumLineCount: 1
        elide: Text.ElideRight
        Layout.fillWidth: true
    }

    Item {
        Layout.fillWidth: true
    }
}

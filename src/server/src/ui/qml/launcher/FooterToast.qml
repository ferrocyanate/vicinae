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
    readonly property real naturalWidth: 16 + title.implicitWidth + (message.visible ? spacing + message.implicitWidth : 0)
    spacing: 10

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
        Layout.preferredWidth: 8
        Layout.preferredHeight: 8
        Layout.alignment: Qt.AlignVCenter
        radius: 4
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
        font.pointSize: Theme.smallerFontSize
        elide: root.constrained ? Text.ElideRight : Text.ElideNone
        Layout.maximumWidth: root.constrained ? Math.max(0, root.width - 16 - (message.visible ? 64 : 0)) : Infinity
    }

    Text {
        id: message
        text: Launcher.toastMessage
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pointSize: Theme.smallerFontSize
        visible: Launcher.toastMessage !== ""
        maximumLineCount: 1
        elide: Text.ElideRight
        Layout.fillWidth: true
    }

    Item {
        Layout.fillWidth: true
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Item {
    id: root
    required property BrowserSessionsViewHost host

    function moveUp() {
        return listView.moveUp();
    }
    function moveDown() {
        return listView.moveDown();
    }
    function moveSectionUp() {
        return listView.moveSectionUp();
    }
    function moveSectionDown() {
        return listView.moveSectionDown();
    }

    CommandListView {
        id: listView
        anchors.fill: parent

        cmdModel: root.host.listModel
        emptyTitle: root.host.emptyTitle || qsTr("No recently closed sessions")
        emptyDescription: root.host.emptyDescription
        emptyIcon: root.host.emptyIcon.valid ? root.host.emptyIcon : Img.icon(BuiltinIcon.RotateAntiClockwise).withFillColor(Theme.foreground)
    }
}

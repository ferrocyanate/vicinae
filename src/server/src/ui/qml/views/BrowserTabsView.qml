pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Item {
    id: root
    required property BrowserTabsViewHost host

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

        cmdModel: root.host?.listModel ?? null
        emptyTitle: root.host?.emptyTitle || qsTr("No tabs")
        emptyDescription: root.host?.emptyDescription ?? ""
        emptyIcon: root.host?.emptyIcon.valid ? root.host.emptyIcon : Img.icon(BuiltinIcon.AppWindowSidebarLeft).withFillColor(Theme.foreground)
    }
}

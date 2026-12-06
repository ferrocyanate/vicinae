pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Item {
    id: root
    required property BrowserShortcutsViewHost host
    property int _recordingShortcutId: -1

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

    Item {
        id: recorderAnchor
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.round(parent.height * 0.35)
        width: 1
        height: 1
    }

    ShortcutRecorderField {
        id: recorder
        shortcutDisplayProvider: (key, mods) => root.host.shortcutDisplayTokens(key, mods)
        validateShortcut: (key, mods) => root._recordingShortcutId >= 0
            ? root.host.validateShortcut(root._recordingShortcutId, key, mods)
            : ""
        onShortcutCaptured: (key, modifiers) => {
            if (root._recordingShortcutId >= 0) {
                root.host.setShortcut(root._recordingShortcutId, key, modifiers);
            }
        }
    }

    Connections {
        target: recorder
        function onClosed() {
            root._recordingShortcutId = -1;
        }
    }

    Connections {
        target: root.host
        function onRecordShortcutRequested(shortcutId) {
            root._recordingShortcutId = shortcutId;
            if (!recorder.show(recorderAnchor, true)) {
                root._recordingShortcutId = -1;
            }
        }
    }

    CommandListView {
        id: listView
        anchors.fill: parent
        cmdModel: root.host.listModel
        emptyTitle: qsTr("No matching browser shortcuts")
        emptyDescription: qsTr("Try clearing your search filter or selecting All Browser Views.")
        emptyIcon: Img.icon(BuiltinIcon.Keyboard).withFillColor(Theme.foreground)
    }
}

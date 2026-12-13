pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Vicinae

RowLayout {
    id: root
    property var accessories: []
    property bool rowSelected: false

    visible: accessories instanceof Array && accessories.length > 0
    spacing: Config.ui.accessorySpacing

    Repeater {
        model: root.accessories

        ListAccessory {
            required property var modelData
            text: modelData["text"] || ""
            accentColor: modelData["color"] || ""
            fill: !!modelData["fill"]
            icon: modelData["icon"] || ""
            tooltip: modelData["tooltip"] || ""
            rowSelected: root.rowSelected
            Layout.alignment: Qt.AlignVCenter
        }
    }
}

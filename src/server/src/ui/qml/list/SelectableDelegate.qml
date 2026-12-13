pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

/// Reusable delegate base for list items.  Provides a Source-blended
/// rounded-rect background that highlights on selection/hover, a MouseArea
/// for click handling, and a content slot for view-specific layouts.
Item {
    id: root

    property bool selected: false
    property bool draggable: false
    property int quickAccessIndex: -1
    readonly property LauncherAppearance appearance: (root.Window.window as LauncherWindow)?.appearance ?? fallbackAppearance
    readonly property bool hovered: mouseArea.containsMouse && HoverActivation.active
    readonly property bool quickAccessActive: Launcher.commandHeld && quickAccessIndex >= 0 && !Launcher.alertModel.visible && !Launcher.actionPanel.open && !Launcher.footerPanel.open && !Launcher.hasOverlay

    LauncherAppearance {
        id: fallbackAppearance
    }

    default property alias contentData: contentItem.data

    signal clicked
    signal activated
    signal dragRequested(var source)

    DraggableMouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        draggable: root.draggable
        onItemClicked: {
            root.clicked();
            if (Config.activateOnSingleClick)
                root.activated();
        }
        onItemActivated: root.activated()
        onDragRequested: root.dragRequested(root)
    }

    SourceBlendRect {
        anchors.fill: parent
        anchors.leftMargin: root.appearance.rowInset
        anchors.rightMargin: root.appearance.rowInset
        radius: root.appearance.rowRadius
        backgroundColor: root.appearance.delegateBackdrop
        color: {
            if (root.selected)
                return root.appearance.selectionFill;
            if (root.hovered)
                return root.appearance.hoverFill;
            return root.appearance.delegateBackdrop;
        }
        borderWidth: root.selected ? Config.ui.selectionBorderWidth : root.hovered ? Config.ui.hoverBorderWidth : 0
        borderColor: {
            if (root.selected) {
                const base = Config.ui.hasSelectionBorderColor ? Config.ui.selectionBorderColor : Theme.foreground;
                return Config.withAlpha(base, Config.ui.selectionBorderOpacity);
            }
            if (root.hovered) {
                const base = Config.ui.hasHoverBorderColor ? Config.ui.hoverBorderColor : Theme.foreground;
                return Config.withAlpha(base, Config.ui.hoverBorderOpacity);
            }
            return "transparent";
        }
    }

    Item {
        id: contentItem
        anchors.fill: parent
    }
}

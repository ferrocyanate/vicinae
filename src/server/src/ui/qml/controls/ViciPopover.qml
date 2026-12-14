pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Vicinae

Popup {
    id: root

    property string surface: "popover"
    property bool nativeWindow: !Platform.preferItemPopup(surface)
    property bool nativeAnimationEnabled: true
    property bool itemAnimationEnabled: true
    property real animationAnchorX: 0.5
    property real animationAnchorY: 0.5
    property real backgroundOpacity: isNativeWindow ? Config.ui.popupOpacity : 1
    property real frostedOpacity: Config.ui.popupFrostedOpacity

    readonly property alias popupMaterial: materialImpl
    readonly property bool isNativeWindow: popupType === Popup.Window
    readonly property bool hasNativeAnimation: nativeAnimationEnabled && isNativeWindow && popupMaterial.macImpl !== null

    popupType: nativeWindow ? Popup.Window : Popup.Item
    padding: 1

    function _syncTransformOrigin(): void {
        const host = root.contentItem ? (root.contentItem.parent as Item) : null;
        if (!host)
            return;
        if (root.animationAnchorX <= 0.25)
            host.transformOrigin = root.animationAnchorY >= 0.75 ? Item.BottomLeft : (root.animationAnchorY <= 0.25 ? Item.TopLeft : Item.Left);
        else if (root.animationAnchorX >= 0.75)
            host.transformOrigin = root.animationAnchorY >= 0.75 ? Item.BottomRight : (root.animationAnchorY <= 0.25 ? Item.TopRight : Item.Right);
        else
            host.transformOrigin = root.animationAnchorY >= 0.75 ? Item.Bottom : (root.animationAnchorY <= 0.25 ? Item.Top : Item.Center);
    }

    onAboutToShow: {
        root._syncTransformOrigin();
        if (popupMaterial.macImpl)
            // qmllint disable missing-property
            popupMaterial.macImpl.animateIn(root.animationAnchorX, root.animationAnchorY);
            // qmllint enable missing-property
    }
    onAboutToHide: {
        root._syncTransformOrigin();
        if (popupMaterial.macImpl)
            // qmllint disable missing-property
            popupMaterial.macImpl.animateOut(root.animationAnchorX, root.animationAnchorY);
            // qmllint enable missing-property
    }

    enter: root.isNativeWindow || !root.itemAnimationEnabled || !Config.ui.popoverPopEnabled || Config.ui.popoverPopOpenDurationMs <= 0 ? null : _itemEnter
    exit: root.hasNativeAnimation ? _holdExit : (root.isNativeWindow || !root.itemAnimationEnabled || !Config.ui.popoverPopEnabled || Config.ui.popoverPopCloseDurationMs <= 0 ? null : _itemExit)

    property Transition _itemEnter: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                from: Config.ui.popoverPopStartOpacity
                to: 1
                duration: Math.max(1, Math.round(Config.ui.popoverPopOpenDurationMs * 0.75))
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                property: "scale"
                from: Config.ui.popoverPopStartScale
                to: 1
                duration: Config.ui.popoverPopOpenDurationMs
                easing.type: Easing.OutBack
                easing.overshoot: Config.ui.popoverPopOvershoot
            }
        }
    }

    property Transition _itemExit: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                from: 1
                to: Config.ui.popoverPopEndOpacity
                duration: Config.ui.popoverPopCloseDurationMs
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                property: "scale"
                from: 1
                to: Config.ui.popoverPopEndScale
                duration: Config.ui.popoverPopCloseDurationMs
                easing.type: Easing.OutCubic
            }
        }
    }

    property Transition _holdExit: Transition {
        PauseAnimation {
            duration: 110
        }
    }

    background: PopoverBackground {
        surfaceComponent: materialImpl.style.backgroundComponent
        popup: root
        backgroundOpacity: root.backgroundOpacity
        frostedOpacity: root.frostedOpacity

        PopupMaterial {
            id: materialImpl
        }
    }
}

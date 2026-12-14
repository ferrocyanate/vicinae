pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Effects
import Vicinae

/// Popover background with a frosted-glass effect for in-scene popups.
/// Assign to a Popup's `background` and bind `popup` to it. Falls back to the
/// regular opaque popover fill when the popup is a native window
/// (Popup.Window) or the host window exposes no `popupBackdrop` item.
Item {
    id: bg

    required property T.Popup popup
    property real backgroundOpacity: nativeWindow ? Config.ui.popupOpacity : 1
    property real frostedOpacity: Config.ui.popupFrostedOpacity
    property int customRadius: -1
    property Component surfaceComponent: null

    readonly property bool nativeWindow: popup.popupType === T.Popup.Window
    readonly property bool csd: !nativeWindow || Platform.supports("clientSideDecorations")
    readonly property real cornerRadius: csd ? (customRadius >= 0 ? customRadius : Config.ui.actionPanelRadius) : 0
    readonly property Item backdrop: (bg.Window.window as LauncherWindow)?.popupBackdrop ?? null
    readonly property bool frosted: !nativeWindow && backdrop !== null && Config.ui.popupBlurEnabled
    readonly property int backdropPad: 96

    // bg's origin in backdrop coordinates.
    property point _origin: Qt.point(0, 0)
    // Padded capture area, clamped to the backdrop bounds so the blur never
    // samples transparent void (it darkens into a halo).
    readonly property rect _captureRect: {
        if (!backdrop)
            return Qt.rect(0, 0, 1, 1);
        const x0 = Math.max(0, _origin.x - backdropPad);
        const y0 = Math.max(0, _origin.y - backdropPad);
        const x1 = Math.min(backdrop.width, _origin.x + bg.width + backdropPad);
        const y1 = Math.min(backdrop.height, _origin.y + bg.height + backdropPad);
        return Qt.rect(x0, y0, Math.max(1, x1 - x0), Math.max(1, y1 - y0));
    }

    function _updateOrigin() {
        if (!backdrop) {
            _origin = Qt.point(0, 0);
            return;
        }
        // Compute unscaled origin from popup.parent so scale open/close animations don't shift blur capture.
        _origin = bg.popup.parent ? bg.popup.parent.mapToItem(backdrop, bg.popup.x, bg.popup.y) : bg.mapToItem(backdrop, 0, 0);
    }

    onBackdropChanged: _updateOrigin()
    onWidthChanged: _updateOrigin()
    onHeightChanged: _updateOrigin()
    Component.onCompleted: _updateOrigin()

    Connections {
        target: bg.popup

        function onXChanged() {
            bg._updateOrigin();
        }

        function onYChanged() {
            bg._updateOrigin();
        }

        function onVisibleChanged() {
            if (bg.popup.visible)
                bg._updateOrigin();
        }
    }

    Rectangle {
        visible: bg.frosted && Config.ui.popupBackdropOpacity > 0
        anchors.fill: parent
        radius: bg.cornerRadius
        color: Config.withAlpha(Theme.background, Config.ui.popupBackdropOpacity)
    }

    ShaderEffectSource {
        id: backdropSource
        visible: false
        sourceItem: bg.frosted && bg.popup.visible ? bg.backdrop : null
        sourceRect: bg._captureRect
        textureSize: Qt.size(Math.max(1, Math.round(bg._captureRect.width / 16)), Math.max(1, Math.round(bg._captureRect.height / 16)))
    }

    MultiEffect {
        visible: bg.frosted
        x: bg._captureRect.x - bg._origin.x
        y: bg._captureRect.y - bg._origin.y
        width: bg._captureRect.width
        height: bg._captureRect.height
        source: backdropSource
        autoPaddingEnabled: false
        blurEnabled: true
        blur: 1.0
        blurMax: 64

        layer.enabled: bg.frosted
        layer.effect: MultiEffect {
            autoPaddingEnabled: false
            blurEnabled: true
            blur: 1.0
            blurMax: 64
            maskEnabled: true
            maskSource: popupBlurMask
        }
    }

    Item {
        id: popupBlurMask
        width: bg._captureRect.width
        height: bg._captureRect.height
        visible: false
        layer.enabled: true

        Rectangle {
            x: bg._origin.x - bg._captureRect.x
            y: bg._origin.y - bg._captureRect.y
            width: bg.width
            height: bg.height
            radius: bg.cornerRadius
            color: "white"
        }
    }

    Loader {
        id: nativeSurface
        anchors.fill: parent
        active: bg.nativeWindow && bg.surfaceComponent !== null
        sourceComponent: bg.surfaceComponent
    }

    Rectangle {
        visible: !nativeSurface.active
        anchors.fill: parent
        radius: bg.cornerRadius
        color: Config.withAlpha(Theme.popoverBackground, bg.frosted ? bg.frostedOpacity : bg.backgroundOpacity)
    }

    SourceBlendRect {
        z: 10
        visible: !nativeSurface.active && bg.csd
        anchors.fill: parent
        overlay: true
        color: "transparent"
        radius: bg.cornerRadius
        borderWidth: Config.ui.popupBorderInnerWidth
        borderColor: Config.withAlpha(Config.ui.hasBorderInnerColor ? Config.ui.borderInnerColor : Theme.popoverBorder, Config.ui.popupBorderInnerAlpha >= 0 ? Config.ui.popupBorderInnerAlpha : bg.backgroundOpacity)
        outerBorderWidth: Config.ui.popupBorderOuterWidth
        outerBorderColor: Config.withAlpha(Config.ui.hasBorderOuterColor ? Config.ui.borderOuterColor : Theme.mainWindowOuterBorder, Config.ui.popupBorderOuterAlpha >= 0 ? Config.ui.popupBorderOuterAlpha : Theme.mainWindowOuterBorder.a * bg.backgroundOpacity)
    }
}

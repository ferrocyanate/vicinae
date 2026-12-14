pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Shapes
import Vicinae

LauncherWindowBase {
    id: root

    LauncherAppearance {
        id: standardAppearance
    }
    LauncherAppearanceMacOSLinux {
        id: macOSLinuxAppearance
    }
    appearance: Config.ui.macOSStyle ? macOSLinuxAppearance : standardAppearance

    Component {
        id: standardStatusBarComponent
        LauncherStatusBar {
            backdrop: root.popupBackdrop
            windowRadius: root.cornerRadius
            windowHeight: root._h
            windowWidth: root._w
            inset: root.appearance.contentInset
        }
    }
    Component {
        id: macOSLinuxStatusBarComponent
        LauncherStatusBarMacOSLinux {
            backdrop: root.popupBackdrop
            windowRadius: root.cornerRadius
            windowHeight: root._h
            windowWidth: root._w
            inset: root.appearance.contentInset
            barTopY: (compactMorphAnim.running ? root._h : root._morphHInt) - floatingStatusBar.height - root.appearance.contentInset - (root.headerOverlap > 0 ? 0 : root.headerHeight)
            freezeBackdropCapture: root._closingHidePending
        }
    }
    Component {
        id: macOSScrollFadeComponent
        ScrollFadeMacOS {
            topInset: root.headerOverlap
            bottomInset: root.statusBarOverlap
        }
    }

    property int cornerRadius: Config.borderRounding
    property bool blurEnabled: Config.blurEnabled
    property bool shadowEnabled: shadowPadding > 0
    property color csdShadowColor: Config.withAlpha(Theme.csdShadowColor, Theme.csdShadowColor.a * Config.windowOpacity)
    property bool nativeChrome: false
    property bool autoPlaceOnShow: true
    property Component contentEffect: (!nativeChrome && Config.ui.macOSStyle && Config.ui.scrollFadeEnabled) ? macOSScrollFadeComponent : null
    property Component searchBarComponent: SearchBar {
        commandView: root.commandView
    }
    property Component statusBarComponent: (!nativeChrome && Config.ui.macOSStyle) ? macOSLinuxStatusBarComponent : standardStatusBarComponent
    readonly property Item commandView: (commandStack.currentItem as LauncherPage)?.view ?? null
    readonly property Item pageHeader: (commandView as LauncherView)?.header ?? null
    readonly property Item pageFooter: (commandView as LauncherView)?.footer ?? null
    headerVisible: pageHeader !== null || Launcher.searchVisible
    headerHeight: pageHeader?.implicitHeight ?? root.appearance.searchBarHeight
    statusBarOverlap: floatingStatusBar.visible && root.appearance.floatingStatusBar ? floatingStatusBar.height - root.appearance.contentInset : 0
    statusBarTop: shadowPadding + floatingStatusBar.y
    popupBackdrop: commandStack
    signal aboutToShow
    signal shown

    readonly property int _w: Launcher.overrideWidth || Config.windowWidth
    readonly property int _h: Launcher.overrideHeight || Config.windowHeight
    readonly property int _compactH: root.appearance.searchBarHeight + 2 * root.appearance.contentInset
    readonly property real _morphSpan: Math.max(0, root._h - root._compactH)
    property real _expandProgress: Launcher.compacted ? 0.0 : 1.0
    readonly property real _clampedProgress: Math.max(0, Math.min(1, _expandProgress))
    readonly property real morphContentH: Math.max(root._compactH, Math.min(root._h + Math.max(0, root.shadowPadding - 2), root._compactH + root._morphSpan * _expandProgress))
    readonly property int _morphHInt: Math.round(root.morphContentH)
    readonly property bool _showingBody: root._expandProgress > 0.01
    readonly property int expandedHeight: root._h + 2 * shadowPadding

    property real _openScale: 1.0
    property real _openY: 0
    property real _openOpacity: 1.0
    property real _bangScale: 1.0
    property real _bangGlow: 0.0
    property real _bangWave: 1.0
    property real _shakeX: 0
    property color _bangColor: Theme.accent
    property bool _expandMorphArmed: false
    property bool _closingHidePending: false
    property bool _openPopPending: false
    readonly property real _closeProgress: {
        if (!root._closingHidePending)
            return 0.0;
        const oSpan = 1.0 - Config.ui.closePopEndOpacity;
        if (oSpan > 0.05)
            return Math.max(0, Math.min(1, (1.0 - root._openOpacity) / oSpan));
        const sSpan = Math.abs(1.0 - Config.ui.closePopEndScale);
        if (sSpan > 0.004)
            return Math.max(0, Math.min(1, Math.abs(1.0 - root._openScale) / sSpan));
        return 0.0;
    }
    readonly property real _closeInnerFade: root._closingHidePending ? Math.max(0.25, 1.0 - root._closeProgress * 0.75) : 1.0

    function _startArmedOpenPop() {
        if (!root._openPopPending)
            return;
        root._openPopPending = false;
        openPopFallbackTimer.stop();
        if (root.visible && Config.ui.openPopEnabled)
            openPopAnim.restart();
    }

    readonly property real _totalScale: Math.max(0.5, root._openScale * root._bangScale)
    readonly property real _targetContentH: (Config.ui.compactMorphBlurSyncLive || !compactMorphAnim.running) ? root.morphContentH : (Launcher.compacted ? root._compactH : root._h)
    readonly property int _matW: Math.max(2, Math.min(root.width, Math.round(root._w * root._totalScale)))
    readonly property int _matH: Math.max(2, Math.min(root.height, Math.round(root._targetContentH * root._totalScale)))
    readonly property int _matX: Math.max(0, Math.min(root.width - root._matW, Math.round(root.shadowPadding + (root._w - root._matW) * 0.5 + root._shakeX)))
    readonly property int _matY: Math.max(0, Math.min(root.height - root._matH, Math.round(root.shadowPadding + (root._targetContentH - root._matH) * 0.5 + root._openY)))

    readonly property color _baseInnerBorder: Config.withAlpha(Config.ui.hasBorderInnerColor ? Config.ui.borderInnerColor : Theme.mainWindowBorder, Config.ui.borderInnerAlpha >= 0 ? Config.ui.borderInnerAlpha : Config.windowOpacity)
    readonly property color _baseOuterBorder: Config.withAlpha(Config.ui.hasBorderOuterColor ? Config.ui.borderOuterColor : Theme.mainWindowOuterBorder, Config.ui.borderOuterAlpha >= 0 ? Config.ui.borderOuterAlpha : Theme.mainWindowOuterBorder.a * Config.windowOpacity)

    function blendColor(baseColor, accentColor, amount) {
        const t = Math.max(0, Math.min(1, amount));
        if (t <= 0.001)
            return baseColor;
        return Qt.rgba(baseColor.r + (accentColor.r - baseColor.r) * t, baseColor.g + (accentColor.g - baseColor.g) * t, baseColor.b + (accentColor.b - baseColor.b) * t, Math.max(baseColor.a, Math.min(1.0, baseColor.a + (1.0 - baseColor.a) * t * 0.65)));
    }

    function syncCompactMorph(animate) {
        const target = Launcher.compacted ? 0.0 : 1.0;
        if (!animate || !Config.ui.compactMorphEnabled || !root.visible) {
            compactMorphAnim.stop();
            _expandProgress = target;
            return;
        }
        compactMorphAnim.stop();
        compactMorphAnim.from = _expandProgress;
        compactMorphAnim.to = target;
        compactMorphAnim.restart();
    }

    readonly property int _morphEasingType: {
        const e = Config.ui.compactMorphEasing;
        if (e === "out_back")
            return Easing.OutBack;
        if (e === "out_cubic")
            return Easing.OutCubic;
        return Easing.OutExpo;
    }

    width: root._w + 2 * shadowPadding
    height: expandedHeight
    minimumWidth: root._w + 2 * shadowPadding
    maximumWidth: root._w + 2 * shadowPadding
    minimumHeight: expandedHeight
    maximumHeight: expandedHeight
    title: qsTr("Vicinae Launcher")
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    color: "transparent"
    visible: false

    WindowMaterial.enabled: root.blurEnabled && !root.nativeChrome
    WindowMaterial.radius: Math.max(0, Math.round(root.cornerRadius * root._totalScale))
    WindowMaterial.region: Qt.rect(root._matX, root._matY, root._matW, root._matH)

    NumberAnimation {
        id: compactMorphAnim
        target: root
        property: "_expandProgress"
        duration: Config.ui.compactMorphDurationMs
        easing.type: root._morphEasingType
        easing.overshoot: Config.ui.compactMorphOvershoot
    }

    Timer {
        id: openPopFallbackTimer
        interval: 65
        onTriggered: root._startArmedOpenPop()
    }

    ParallelAnimation {
        id: openPopAnim
        NumberAnimation {
            target: root
            property: "_openScale"
            to: 1.0
            duration: Config.ui.openPopDurationMs
            easing.type: Easing.OutBack
            easing.overshoot: Config.ui.openPopOvershoot
        }
        NumberAnimation {
            target: root
            property: "_openY"
            to: 0
            duration: Config.ui.openPopDurationMs
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: root
            property: "_openOpacity"
            to: 1.0
            duration: Math.max(55, Math.round(Config.ui.openPopDurationMs * 0.72))
            easing.type: Easing.OutCubic
        }
    }

    ParallelAnimation {
        id: closePopAnim
        onFinished: {
            if (!root._closingHidePending)
                return;
            root._closingHidePending = false;
            Launcher.finishCloseHide();
        }
        NumberAnimation {
            target: root
            property: "_openScale"
            to: Config.ui.closePopEndScale
            duration: Config.ui.closePopDurationMs
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: root
            property: "_openY"
            to: Config.ui.closePopOffsetY
            duration: Config.ui.closePopDurationMs
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: root
            property: "_openOpacity"
            to: Config.ui.closePopEndOpacity
            duration: Config.ui.closePopDurationMs
            easing.type: Easing.OutCubic
        }
    }

    SequentialAnimation {
        id: bangScaleAnim
        NumberAnimation {
            target: root
            property: "_bangScale"
            to: Config.ui.bangPopMinScale
            duration: Config.ui.bangPopMinDurationMs
            easing.type: Easing.InQuad
        }
        NumberAnimation {
            target: root
            property: "_bangScale"
            to: root.shadowPadding >= 6 ? Config.ui.bangPopRebounceScale : 1.0
            duration: Math.max(40, Math.round(Config.ui.bangPopRebounceDurationMs * 0.45))
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: root
            property: "_bangScale"
            to: 1.0
            duration: Math.max(50, Math.round(Config.ui.bangPopRebounceDurationMs * 0.55))
            easing.type: Easing.OutCubic
        }
    }

    SequentialAnimation {
        id: bangGlowAnim
        NumberAnimation {
            target: root
            property: "_bangGlow"
            from: Math.max(0.15, root._bangGlow)
            to: 1.0
            duration: Math.max(45, Config.ui.bangPopMinDurationMs + Math.round(Config.ui.bangPopRebounceDurationMs * 0.3))
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: root
            property: "_bangGlow"
            to: 0.0
            duration: Math.max(80, Config.ui.bangPopDecayDurationMs)
            easing.type: Easing.OutCubic
        }
    }

    NumberAnimation {
        id: bangWaveAnim
        target: root
        property: "_bangWave"
        from: 0.0
        to: 1.0
        duration: Math.max(180, Config.ui.bangPopDecayDurationMs)
        easing.type: Easing.OutCubic
    }

    SequentialAnimation {
        id: bangShakeAnim
        NumberAnimation { target: root; property: "_shakeX"; to: -6; duration: 36; easing.type: Easing.OutQuad }
        NumberAnimation { target: root; property: "_shakeX"; to: 5; duration: 42; easing.type: Easing.InOutQuad }
        NumberAnimation { target: root; property: "_shakeX"; to: -4; duration: 42; easing.type: Easing.InOutQuad }
        NumberAnimation { target: root; property: "_shakeX"; to: 2; duration: 38; easing.type: Easing.InOutQuad }
        NumberAnimation { target: root; property: "_shakeX"; to: 0; duration: 36; easing.type: Easing.OutQuad }
    }

    Item {
        id: shadowCaster
        readonly property real outerHaloStartBlur: Math.min(20, Math.max(12, Config.ui.bangPopOuterSplashSpread * 0.28))
        readonly property real outerHaloEndBlur: Math.max(outerHaloStartBlur + 8, Config.ui.bangPopOuterSplashSpread * 0.88)
        readonly property bool outerHaloActive: bangWaveAnim.running && root._bangWave < 0.995 && Config.ui.bangPopShadowGlowAlpha > 0.001 && Config.ui.bangPopOuterSplashSpread > 0
        readonly property real outerHaloBlur: outerHaloActive ? outerHaloStartBlur + (outerHaloEndBlur - outerHaloStartBlur) * root._bangWave : 0
        readonly property int activePad: Math.min(root.shadowPadding, Math.max(Config.shadowSize > 0 ? Math.ceil(Config.shadowSize * 1.6) : 0, outerHaloActive ? Math.ceil(outerHaloBlur * 1.2) : 0))

        anchors.fill: parent
        visible: root.shadowEnabled && !root.nativeChrome && shadowCaster.activePad > 0
        opacity: root._openOpacity
        transform: [
            Scale {
                origin.x: root.shadowPadding + root._w / 2
                origin.y: root.shadowPadding + root._morphHInt / 2
                xScale: root._openScale * root._bangScale
                yScale: root._openScale * root._bangScale
            },
            Translate {
                x: root._shakeX
                y: root._openY
            }
        ]

        SourceBlendRect {
            x: root.shadowPadding - shadowCaster.activePad
            y: root.shadowPadding - shadowCaster.activePad
            width: root._w + 2 * shadowCaster.activePad
            height: root._morphHInt + 2 * shadowCaster.activePad
            radius: root.cornerRadius
            overlay: true
            cornerMask: true
            borderWidth: shadowCaster.activePad
            color: Config.shadowSize > 0 ? root.csdShadowColor : "transparent"
            outerBorderWidth: Config.shadowSize
            secondaryColor: shadowCaster.outerHaloActive ? Config.withAlpha(root.blendColor(root._bangColor, Theme.foreground, 0.20), (1.0 - root._bangWave) * Config.ui.bangPopShadowGlowAlpha) : "transparent"
            secondaryHeight: shadowCaster.outerHaloBlur
        }
    }

    Item {
        id: content
        x: root.shadowPadding
        y: root.shadowPadding
        width: root._w
        height: root._h
        opacity: root._openOpacity
        transform: [
            Scale {
                origin.x: root._w / 2
                origin.y: root._morphHInt / 2
                xScale: root._openScale * root._bangScale
                yScale: root._openScale * root._bangScale
            },
            Translate {
                x: root._shakeX
                y: root._openY
            }
        ]

        Rectangle {
            id: windowBg
            width: root._w
            height: root._morphHInt
            radius: root.cornerRadius
            color: root.appearance.windowBackground
        }

        // Inner chromatic wash: centered evenly across the panel by default ("center" | "top" | "zen").
        Shape {
            id: bangSplashShape
            preferredRendererType: Shape.CurveRenderer
            readonly property real splashW: Math.max(2, root._w - 2 * root.appearance.contentInset)
            readonly property real splashH: Math.max(2, root._morphHInt - 2 * root.appearance.contentInset)
            readonly property real r: Math.max(1, Math.min(Math.max(0, root.cornerRadius - root.appearance.contentInset), splashW * 0.5, splashH * 0.5))
            readonly property bool zenOrigin: Config.ui.bangPopSplashOrigin === "zen"
            readonly property bool topOrigin: Config.ui.bangPopSplashOrigin === "top"
            readonly property real spreadScale: Config.ui.bangPopSplashSpread
            readonly property real washReach: zenOrigin ? Math.max(splashW * 0.85, splashH * 0.95) * (spreadScale / 1.15) : Math.hypot(splashW * 0.5, splashH * 0.5) * spreadScale
            x: root.appearance.contentInset
            y: root.appearance.contentInset
            width: splashW
            height: splashH
            visible: root._bangGlow > 0.01 && Config.ui.bangPopSplashAlpha > 0.001
            opacity: root._bangGlow * Config.ui.bangPopSplashAlpha

            ShapePath {
                strokeWidth: -1
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: bangSplashShape.zenOrigin ? bangSplashShape.splashW * 0.35 : bangSplashShape.splashW * 0.5
                    centerY: bangSplashShape.zenOrigin ? bangSplashShape.splashH * 0.32 : (bangSplashShape.topOrigin ? Math.min(bangSplashShape.splashH * 0.45, root.appearance.searchBarHeight * 0.5) : bangSplashShape.splashH * 0.5)
                    centerRadius: bangSplashShape.washReach
                    focalX: bangSplashShape.zenOrigin ? bangSplashShape.splashW * 0.12 : bangSplashShape.splashW * 0.5
                    focalY: (bangSplashShape.zenOrigin || bangSplashShape.topOrigin) ? Math.min(bangSplashShape.splashH * 0.45, root.appearance.searchBarHeight * 0.5) : bangSplashShape.splashH * 0.5
                    focalRadius: 0

                    GradientStop { position: 0.0; color: Config.withAlpha(root._bangColor, bangSplashShape.zenOrigin ? 1.0 : 0.82) }
                    GradientStop { position: 0.28; color: Config.withAlpha(root._bangColor, bangSplashShape.zenOrigin ? 0.58 : 0.68) }
                    GradientStop { position: 0.58; color: Config.withAlpha(root._bangColor, bangSplashShape.zenOrigin ? 0.22 : 0.46) }
                    GradientStop { position: 0.84; color: Config.withAlpha(root._bangColor, bangSplashShape.zenOrigin ? 0.06 : 0.20) }
                    GradientStop { position: 1.0; color: Config.withAlpha(root._bangColor, 0.0) }
                }

                startX: bangSplashShape.r
                startY: 0
                PathLine { x: bangSplashShape.splashW - bangSplashShape.r; y: 0 }
                PathArc { x: bangSplashShape.splashW; y: bangSplashShape.r; radiusX: bangSplashShape.r; radiusY: bangSplashShape.r }
                PathLine { x: bangSplashShape.splashW; y: bangSplashShape.splashH - bangSplashShape.r }
                PathArc { x: bangSplashShape.splashW - bangSplashShape.r; y: bangSplashShape.splashH; radiusX: bangSplashShape.r; radiusY: bangSplashShape.r }
                PathLine { x: bangSplashShape.r; y: bangSplashShape.splashH }
                PathArc { x: 0; y: bangSplashShape.splashH - bangSplashShape.r; radiusX: bangSplashShape.r; radiusY: bangSplashShape.r }
                PathLine { x: 0; y: bangSplashShape.r }
                PathArc { x: bangSplashShape.r; y: 0; radiusX: bangSplashShape.r; radiusY: bangSplashShape.r }
            }
        }

        Item {
            id: morphBodyClipper
            x: 0
            y: 0
            width: root._w
            height: root._morphHInt
            clip: true
            visible: !Launcher.hasOverlay

            ColumnLayout {
                x: root.appearance.contentInset
                y: root.appearance.contentInset
                width: root._w - 2 * root.appearance.contentInset
                height: root._h - 2 * root.appearance.contentInset
                spacing: 0

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: root.headerOverlap > 0 ? 0 : root.headerHeight
                    visible: root.headerVisible
                }

                Item {
                    Layout.fillWidth: true
                    implicitHeight: (Launcher.searchVisible && root.appearance.searchDividerVisible && root.headerOverlap <= 0) ? Config.ui.searchBarDividerHeight : 0
                    visible: Launcher.searchVisible && root._showingBody && root.appearance.searchDividerVisible && root.headerOverlap <= 0 && Config.ui.searchBarDividerHeight > 0
                }

                Item {
                    id: contentViewport
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: root._showingBody
                    opacity: Math.max(0, Math.min(1, root._expandProgress * 5.0)) * root._closeInnerFade

                    readonly property LauncherStatusBarMacOSLinux _macBar: floatingStatusBar.item as LauncherStatusBarMacOSLinux
                    readonly property bool _pillCutoutCapable: Config.ui.macOSStyle && root.appearance.floatingStatusBar && root.contentEffect !== null
                    readonly property bool _pillCutoutActive: _pillCutoutCapable && !compactMorphAnim.running && root._expandProgress > 0.92 && !Launcher.hasOverlay && floatingStatusBar.visible && _macBar !== null && root.statusBarOverlap > 0

                // Mask items remain effectively visible (hidden in main pass via ShaderEffectSource.hideSource) so
                // live opacity/visibility transitions like menuPill always repaint the inverted cutout texture.
                Item {
                    id: statusBarCutoutMaskItems
                    width: Math.max(1, contentClipper.width)
                    height: Math.max(1, contentClipper.height)
                    z: -10
                    visible: contentViewport._pillCutoutCapable
                    enabled: false

                    readonly property real _barTopY: floatingStatusBar.visible ? Math.min(contentClipper.height - root.statusBarOverlap, floatingStatusBar.y - root.appearance.contentInset - (root.headerOverlap > 0 ? 0 : root.headerHeight)) : contentClipper.height - root.statusBarOverlap
                    readonly property int _cutInset: Config.ui.pillOuterWidth

                    Rectangle {
                        readonly property LauncherStatusBarMacOSLinux bar: contentViewport._macBar
                        readonly property bool active: contentViewport._pillCutoutActive && bar !== null && bar.menuPillVisible
                        x: (bar?.menuPillRect.x ?? 0) - root.appearance.contentInset + statusBarCutoutMaskItems._cutInset
                        y: statusBarCutoutMaskItems._barTopY + (bar?.menuPillRect.y ?? 0) + statusBarCutoutMaskItems._cutInset
                        width: active ? Math.max(0, (bar?.menuPillRect.width ?? 0) - 2 * statusBarCutoutMaskItems._cutInset) : 0
                        height: active ? Math.max(0, (bar?.menuPillRect.height ?? 0) - 2 * statusBarCutoutMaskItems._cutInset) : 0
                        radius: Math.max(0, (bar?.menuPillRadius ?? 0) - statusBarCutoutMaskItems._cutInset)
                        opacity: bar?.menuPillOpacity ?? 0
                        color: "white"
                    }

                    Rectangle {
                        readonly property LauncherStatusBarMacOSLinux bar: contentViewport._macBar
                        readonly property bool active: contentViewport._pillCutoutActive && bar !== null && bar.statusPillVisible
                        x: (bar?.statusPillRect.x ?? 0) - root.appearance.contentInset + statusBarCutoutMaskItems._cutInset
                        y: statusBarCutoutMaskItems._barTopY + (bar?.statusPillRect.y ?? 0) + statusBarCutoutMaskItems._cutInset
                        width: active ? Math.max(0, (bar?.statusPillRect.width ?? 0) - 2 * statusBarCutoutMaskItems._cutInset) : 0
                        height: active ? Math.max(0, (bar?.statusPillRect.height ?? 0) - 2 * statusBarCutoutMaskItems._cutInset) : 0
                        radius: Math.max(0, (bar?.statusPillRadius ?? 0) - statusBarCutoutMaskItems._cutInset)
                        color: "white"
                    }

                    Rectangle {
                        readonly property LauncherStatusBarMacOSLinux bar: contentViewport._macBar
                        readonly property bool active: contentViewport._pillCutoutActive && bar !== null && bar.actionPillVisible
                        x: (bar?.actionPillRect.x ?? 0) - root.appearance.contentInset + statusBarCutoutMaskItems._cutInset
                        y: statusBarCutoutMaskItems._barTopY + (bar?.actionPillRect.y ?? 0) + statusBarCutoutMaskItems._cutInset
                        width: active ? Math.max(0, (bar?.actionPillRect.width ?? 0) - 2 * statusBarCutoutMaskItems._cutInset) : 0
                        height: active ? Math.max(0, (bar?.actionPillRect.height ?? 0) - 2 * statusBarCutoutMaskItems._cutInset) : 0
                        radius: Math.max(0, (bar?.actionPillRadius ?? 0) - statusBarCutoutMaskItems._cutInset)
                        color: "white"
                    }
                }

                ShaderEffectSource {
                    id: statusBarCutoutMask
                    visible: false
                    live: contentViewport._pillCutoutActive && root.visible
                    hideSource: true
                    sourceItem: (contentViewport._pillCutoutActive && root.visible) ? statusBarCutoutMaskItems : null
                }

                Item {
                    id: contentClipper
                    anchors.fill: parent
                    anchors.bottomMargin: (root.contentEffect === null || !root.appearance.floatingStatusBar) && floatingStatusBar.visible ? floatingStatusBar.height - root.appearance.contentInset : 0
                    clip: true
                    layer.enabled: contentViewport._pillCutoutActive && root.visible
                    layer.effect: MultiEffect {
                        autoPaddingEnabled: false
                        maskEnabled: true
                        maskInverted: true
                        maskSource: statusBarCutoutMask
                    }

                    Item {
                        id: contentArea
                        objectName: "contentArea"
                        width: contentViewport.width
                        height: root.appearance.floatingStatusBar ? contentViewport.height : parent.height
                        layer.enabled: root.contentEffect !== null && root.visible
                        layer.effect: root.contentEffect

                        StackView {
                            id: commandStack
                            anchors.fill: parent
                            clip: true
                            visible: root._showingBody

                            pushEnter: Transition {
                                ParallelAnimation {
                                    NumberAnimation {
                                        property: "x"
                                        from: Config.ui.pageTransitionSlideDistance
                                        to: 0
                                        duration: Config.ui.pageTransitionDurationMs
                                        easing.type: Easing.OutCubic
                                    }
                                    NumberAnimation {
                                        property: "opacity"
                                        from: 0
                                        to: 1
                                        duration: Config.ui.pageTransitionDurationMs
                                        easing.type: Easing.OutCubic
                                    }
                                }
                            }
                            pushExit: Transition {
                                ParallelAnimation {
                                    NumberAnimation {
                                        property: "x"
                                        from: 0
                                        to: -Config.ui.pageTransitionSlideDistance * 0.45
                                        duration: Config.ui.pageTransitionDurationMs
                                        easing.type: Easing.OutCubic
                                    }
                                    NumberAnimation {
                                        property: "opacity"
                                        from: 1
                                        to: 0
                                        duration: Config.ui.pageTransitionDurationMs
                                        easing.type: Easing.OutCubic
                                    }
                                }
                            }
                            popEnter: Transition {
                                ParallelAnimation {
                                    NumberAnimation {
                                        property: "x"
                                        from: -Config.ui.pageTransitionSlideDistance * 0.45
                                        to: 0
                                        duration: Config.ui.pageTransitionDurationMs
                                        easing.type: Easing.OutCubic
                                    }
                                    NumberAnimation {
                                        property: "opacity"
                                        from: 0
                                        to: 1
                                        duration: Config.ui.pageTransitionDurationMs
                                        easing.type: Easing.OutCubic
                                    }
                                }
                            }
                            popExit: Transition {
                                ParallelAnimation {
                                    NumberAnimation {
                                        property: "x"
                                        from: 0
                                        to: Config.ui.pageTransitionSlideDistance
                                        duration: Config.ui.pageTransitionDurationMs
                                        easing.type: Easing.OutCubic
                                    }
                                    NumberAnimation {
                                        property: "opacity"
                                        from: 1
                                        to: 0
                                        duration: Config.ui.pageTransitionDurationMs
                                        easing.type: Easing.OutCubic
                                    }
                                }
                            }
                            replaceEnter: pushEnter
                            replaceExit: pushExit
                        }
                    }
                }
            }
        }
        }

        Loader {
            id: floatingStatusBar
            visible: root._expandProgress > 0.05 && !Launcher.hasOverlay && (root.pageFooter !== null || Launcher.statusBarVisible)
            opacity: Math.max(0, Math.min(1, root._expandProgress * 2.5)) * root._closeInnerFade
            x: 0
            y: root._morphHInt - height
            width: parent.width
            height: root.pageFooter?.implicitHeight ?? (item as Item)?.implicitHeight ?? 0
            active: Launcher.statusBarVisible && root.pageFooter === null
            sourceComponent: root.statusBarComponent

            Binding {
                target: root.pageFooter
                property: "parent"
                value: floatingStatusBar
                when: root.pageFooter !== null
                restoreMode: Binding.RestoreBindingOrValue
            }

            Binding {
                target: root.pageFooter
                property: "width"
                value: floatingStatusBar.width
                when: root.pageFooter !== null
                restoreMode: Binding.RestoreBindingOrValue
            }
        }

        Loader {
            id: searchBar
            x: root.appearance.contentInset
            y: root.appearance.contentInset
            width: parent.width - 2 * root.appearance.contentInset
            height: root.headerHeight
            visible: root.headerVisible && !Launcher.hasOverlay
            opacity: root._closeInnerFade
            enabled: !Launcher.alertModel.visible
            active: root.pageHeader === null
            sourceComponent: root.searchBarComponent

            Binding {
                target: root.pageHeader
                property: "parent"
                value: searchBar
                when: root.pageHeader !== null
                restoreMode: Binding.RestoreBindingOrValue
            }

            Binding {
                target: root.pageHeader
                property: "width"
                value: searchBar.width
                when: root.pageHeader !== null
                restoreMode: Binding.RestoreBindingOrValue
            }

            function focusInput() {
                if (Launcher.searchVisible)
                    (item as SearchBar)?.focusInput();
                else
                    (commandStack.currentItem as LauncherPage)?.restoreFocus();
            }
        }

        HorizontalLoadingBar {
            id: searchLoadingBar
            x: root.appearance.contentInset
            y: root.appearance.contentInset + root.headerHeight - Math.floor(height * 0.5)
            width: parent.width - 2 * root.appearance.contentInset
            visible: Launcher.searchVisible && root._showingBody && !Launcher.hasOverlay && (root.appearance.searchDividerVisible || searchLoadingBar.visualActive)
            opacity: Math.max(0, Math.min(1, root._expandProgress * 5.0)) * root._closeInnerFade
            loading: Launcher.isLoading
            dividerVisible: root.appearance.searchDividerVisible
        }

        SourceBlendRect {
            visible: !root.nativeChrome
            width: root._w
            height: root._morphHInt
            radius: root.cornerRadius
            overlay: true
            borderColor: root.blendColor(root._baseInnerBorder, root._bangColor, root._bangGlow * Config.ui.bangPopBorderGlowAlpha)
            borderWidth: root.appearance.innerBorderWidth
            outerBorderColor: root.blendColor(root._baseOuterBorder, root._bangColor, root._bangGlow * Config.ui.bangPopBorderGlowAlpha)
            outerBorderWidth: root.appearance.outerBorderWidth
        }

        Loader {
            id: overlayLoader
            anchors.fill: parent
            anchors.margins: root.appearance.contentInset
            visible: Launcher.hasOverlay

            onLoaded: (item as Item)?.forceActiveFocus()
        }

        ActionPanelPopover {
            id: actionPanelPopover
            parent: (floatingStatusBar.item as LauncherStatusBar)?.popupAnchor ?? (floatingStatusBar.item as LauncherStatusBarMacOSLinux)?.popupAnchor ?? floatingStatusBar
            controller: Launcher.actionPanel
            maxHeight: Math.round(root.height * Config.ui.actionPanelMaxHeightRatio)
        }

        ActionPanelPopover {
            id: footerMenuPopover
            parent: (floatingStatusBar.item as LauncherStatusBar)?.popupAnchor ?? (floatingStatusBar.item as LauncherStatusBarMacOSLinux)?.popupAnchor ?? floatingStatusBar
            controller: Launcher.footerPanel
            alignLeft: true
            maxHeight: Math.round(root.height * Config.ui.actionPanelMaxHeightRatio)
        }

        MouseArea {
            id: modalScrim
            anchors.fill: parent
            z: 200
            enabled: Launcher.alertModel.visible
            visible: dim.opacity > 0
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            onClicked: alertDialog.close()
            onWheel: function (wheel) {
                wheel.accepted = true;
            }

            Rectangle {
                id: dim
                anchors.fill: parent
                radius: Config.borderRounding
                color: Qt.rgba(Theme.background.r, Theme.background.g, Theme.background.b, 0.5)
                opacity: Launcher.alertModel.visible ? 1 : 0

                Behavior on opacity {
                    NumberAnimation {
                        duration: 150
                        easing.type: Easing.OutCubic
                    }
                }
            }
        }

        AlertDialog {
            id: alertDialog
        }

        MouseArea {
            anchors.fill: parent
            z: 300
            enabled: Launcher.canPositionWindow
            acceptedButtons: Qt.LeftButton
            readonly property int topGrabHeight: 12
            onPressed: mouse => {
                if ((mouse.modifiers & Qt.ControlModifier) || mouse.y < topGrabHeight) {
                    Launcher.beginWindowDrag();
                } else {
                    mouse.accepted = false;
                }
            }
            onPositionChanged: Launcher.updateWindowDrag()
            onReleased: Launcher.endWindowDrag()
            onCanceled: Launcher.endWindowDrag()
        }
    }

    SaveFileFallback {}

    Window {
        id: anchorOverlay
        visible: Launcher.dragOverlayVisible
        x: Launcher.dragOverlayGeometry.x
        y: Launcher.dragOverlayGeometry.y
        width: Launcher.dragOverlayGeometry.width
        height: Launcher.dragOverlayGeometry.height
        flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus
        color: "transparent"

        Component.onCompleted: Launcher.registerDragOverlay(anchorOverlay)

        readonly property var activeAnchor: Launcher.dragActiveAnchor >= 0 ? Launcher.dragAnchors[Launcher.dragActiveAnchor] : null

        Repeater {
            model: Launcher.dragGuideXs

            GuideLine {
                required property var modelData
                x: modelData
                vertical: true
                active: anchorOverlay.activeAnchor !== null && anchorOverlay.activeAnchor.x === modelData
            }
        }

        Repeater {
            model: Launcher.dragGuideYs

            GuideLine {
                required property var modelData
                y: modelData
                active: anchorOverlay.activeAnchor !== null && anchorOverlay.activeAnchor.y === modelData
            }
        }
    }

    component GuideLine: Shape {
        id: guide
        property bool active: false
        property bool vertical: false

        ShapePath {
            strokeStyle: ShapePath.DashLine
            dashPattern: [3, 3]
            strokeWidth: 2
            strokeColor: guide.active ? Theme.accent : Config.withAlpha(Theme.foreground, 0.45)
            fillColor: "transparent"
            startX: 0
            startY: 0

            PathLine {
                x: guide.vertical ? 0 : anchorOverlay.width
                y: guide.vertical ? anchorOverlay.height : 0
            }
        }
    }

    Connections {
        target: Launcher.alertModel
        function onVisibleChanged() {
            if (Launcher.alertModel.visible) {
                alertDialog.open();
            } else {
                if (alertDialog.visible)
                    alertDialog.close();
                searchBar.focusInput();
            }
        }
    }

    Component {
        id: pageComponent
        LauncherPage {
            headerInset: root.headerOverlap
        }
    }

    Connections {
        target: Launcher
        function onCompactedChanged() {
            if (root._closingHidePending)
                return;
            root.syncCompactMorph(root._expandMorphArmed);
        }
        function onBangPopRequested(kind, accentColor, errorShake) {
            if (!Config.ui.bangPopEnabled || !root.visible)
                return;
            const resolved = (accentColor.valid && accentColor.a > 0.01) ? accentColor : (Config.ui.hasBangPopFallbackColor ? Config.ui.bangPopFallbackColor : Theme.accent);
            root._bangColor = Config.withAlpha(resolved, 1.0);
            bangGlowAnim.restart();
            bangWaveAnim.restart();
            if (errorShake) {
                bangScaleAnim.stop();
                root._bangScale = 1.0;
                bangShakeAnim.restart();
            } else {
                bangShakeAnim.stop();
                root._shakeX = 0;
                bangScaleAnim.restart();
            }
        }
        function onSearchVisibleChanged() {
            if (!Launcher.searchVisible)
                Qt.callLater(searchBar.focusInput);
        }
        function onCommandViewPushed(componentUrl, properties, host) {
            const tr = (root.visible && Config.ui.pageTransitionEnabled) ? StackView.PushTransition : StackView.Immediate;
            commandStack.push(pageComponent, {
                viewUrl: componentUrl,
                viewProperties: properties,
                retainedHost: host
            }, tr);
        }
        function onCommandViewReplaced(componentUrl, properties, host) {
            const tr = (root.visible && Config.ui.pageTransitionEnabled) ? StackView.ReplaceTransition : StackView.Immediate;
            commandStack.replace(commandStack.currentItem, pageComponent, {
                viewUrl: componentUrl,
                viewProperties: properties,
                retainedHost: host
            }, tr);
        }
        function onCommandViewPopped() {
            if (commandStack.depth > 1) {
                const tr = (root.visible && Config.ui.pageTransitionEnabled) ? StackView.PopTransition : StackView.Immediate;
                commandStack.pop(tr);
            }
        }
        function onOverlayChanged() {
            if (Launcher.hasOverlay) {
                overlayLoader.setSource(Launcher.overlayUrl, {
                    host: Launcher.overlayHost
                });
            } else {
                overlayLoader.source = "";
                searchBar.focusInput();
            }
        }
    }

    Connections {
        target: Launcher
        function onOpenFrameSwapped() {
            root._startArmedOpenPop();
        }
    }

    Connections {
        target: Launcher.nav
        function onWindowVisiblityChanged(visible) {
            if (visible) {
                const wasClosing = root._closingHidePending;
                root._closingHidePending = false;
                root._openPopPending = false;
                openPopFallbackTimer.stop();
                closePopAnim.stop();
                root._expandMorphArmed = false;
                root.syncCompactMorph(false);
                root.aboutToShow();
                if (root.autoPlaceOnShow && !Launcher.restoreWindowPosition())
                    Launcher.positionOnCursorScreen();
                if (Config.ui.openPopEnabled) {
                    openPopAnim.stop();
                    if (!wasClosing) {
                        root._openScale = Config.ui.openPopStartScale;
                        root._openY = Config.ui.openPopOffsetY;
                        root._openOpacity = Config.ui.openPopStartOpacity;
                    }
                } else {
                    root._openScale = 1.0;
                    root._openY = 0;
                    root._openOpacity = 1.0;
                }
                const alreadyVisible = root.visible;
                if (Config.ui.openPopEnabled && !wasClosing && !alreadyVisible) {
                    root._openPopPending = true;
                    Launcher.armOpenPopAfterFrame();
                    openPopFallbackTimer.restart();
                }
                root.visible = true;
                Launcher.presentWindow();
                searchBar.focusInput();
                root._expandMorphArmed = true;
                if (Config.ui.openPopEnabled && (wasClosing || alreadyVisible))
                    openPopAnim.restart();
                root.shown();
            } else {
                root._openPopPending = false;
                openPopFallbackTimer.stop();
                root._expandMorphArmed = false;
                openPopAnim.stop();
                compactMorphAnim.stop();
                bangScaleAnim.stop();
                bangGlowAnim.stop();
                bangWaveAnim.stop();
                bangShakeAnim.stop();
                root._bangScale = 1.0;
                root._bangGlow = 0.0;
                root._bangWave = 1.0;
                root._shakeX = 0;
                if (root.visible && Config.ui.closePopEnabled) {
                    root._closingHidePending = true;
                    closePopAnim.restart();
                } else {
                    closePopAnim.stop();
                    root._closingHidePending = false;
                    Launcher.finishCloseHide();
                    root._openScale = 1.0;
                    root._openY = 0;
                    root._openOpacity = 1.0;
                }
            }
        }
    }

    onVisibleChanged: {
        if (!visible) {
            root._closingHidePending = false;
            root._openPopPending = false;
            openPopFallbackTimer.stop();
            root._expandMorphArmed = false;
            root.syncCompactMorph(false);
            bangWaveAnim.stop();
            root._bangWave = 1.0;
            root._openScale = 1.0;
            root._openY = 0;
            root._openOpacity = 1.0;
        }
    }

    Shortcut {
        sequence: "Escape"
        enabled: !root._closingHidePending && !Launcher.alertModel.visible && !Launcher.actionPanel.open && !Launcher.footerPanel.open && !Launcher.hasOverlay
        onActivated: Launcher.handleEscape()
    }

    Shortcut {
        sequence: "Shift+Escape"
        enabled: !root._closingHidePending && !Launcher.alertModel.visible
        onActivated: Launcher.popToRoot()
    }

    Shortcut {
        sequence: Keybinds.toggleActionPanelSequence
        enabled: !root._closingHidePending && !Launcher.alertModel.visible
        onActivated: {
            if (Launcher.compacted)
                Launcher.expand();
            Launcher.actionPanel.toggle();
        }
    }

    onWidthChanged: {
        if (Launcher.canPositionWindow && root.autoPlaceOnShow)
            root.x = Screen.virtualX + (Screen.width - root.width) / 2;
    }
    // platforms that shrink the window when compacted must keep the search bar in place
    onExpandedHeightChanged: {
        if (Launcher.canPositionWindow && root.autoPlaceOnShow)
            root.y = Screen.virtualY + (Screen.height - root.expandedHeight) / 3;
    }

    Component.onCompleted: {
        if (Launcher.canPositionWindow && root.autoPlaceOnShow) {
            root.x = Screen.virtualX + (Screen.width - root.width) / 2;
            root.y = Screen.virtualY + (Screen.height - root.expandedHeight) / 3;
            Launcher.positionOnCursorScreen();
        }
    }
}

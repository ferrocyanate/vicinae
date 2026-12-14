pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import QtQuick.Shapes
import Vicinae

Item {
    id: root
    required property Item backdrop
    required property int windowRadius
    required property int windowHeight
    required property int windowWidth
    required property int inset
    property real barTopY: -1
    property bool freezeBackdropCapture: false

    readonly property int pillHeight: Config.ui.statusBarPillHeight
    readonly property int pillRadius: Config.ui.statusBarPillRadius >= 0 ? Config.ui.statusBarPillRadius : Math.round(pillHeight / 2)
    readonly property int hInset: Config.ui.statusBarHorizontalInset
    readonly property int bInset: Config.ui.statusBarBottomInset
    readonly property int pillGap: Config.ui.statusBarPillGap
    readonly property int pillPadX: Config.ui.statusBarPillPaddingX
    readonly property int menuSize: Config.ui.statusBarMenuButtonSize
    readonly property int menuRadius: Config.ui.statusBarPillRadius >= 0 ? Config.ui.statusBarPillRadius : Math.round(menuSize / 2)
    readonly property int backdropPad: Config.ui.statusBarBackdropPad
    readonly property int downsample: Config.ui.statusBarBlurDownsample
    readonly property int morphMs: Config.ui.statusBarMorphDurationMs

    readonly property int borderInnerW: Config.ui.pillInnerWidth
    readonly property int borderOuterW: Config.ui.pillOuterWidth
    readonly property int innerPad: borderInnerW + borderOuterW
    readonly property color borderInnerColor: Config.withAlpha(
        Config.ui.hasPillInnerColor ? Config.ui.pillInnerColor : Theme.mainWindowBorder,
        Config.ui.pillInnerAlpha >= 0 ? Config.ui.pillInnerAlpha : Theme.mainWindowBorder.a * Config.windowOpacity)
    readonly property color borderOuterColor: Config.withAlpha(
        Config.ui.hasPillOuterColor ? Config.ui.pillOuterColor : Theme.mainWindowOuterBorder,
        Config.ui.pillOuterAlpha >= 0 ? Config.ui.pillOuterAlpha : Theme.mainWindowOuterBorder.a * Config.windowOpacity)
    readonly property color pillTint: Config.withAlpha(
        Config.ui.hasStatusBarTintColor ? Config.ui.statusBarTintColor : Theme.statusBarBackground,
        Config.ui.statusBarBackgroundOpacity * Config.windowOpacity)

    readonly property color keycapSurface: Config.withAlpha(
        Theme.foreground, Config.ui.keycapSurfaceAlpha >= 0 ? Config.ui.keycapSurfaceAlpha : 0.07)
    readonly property color keycapBorder: Config.withAlpha(
        Theme.foreground, Config.ui.keycapBorderAlpha >= 0 ? Config.ui.keycapBorderAlpha : (Theme.isDark ? 0.24 : 0.18))

    readonly property bool hasNavStatus: Launcher.navigationTitle !== "" || (!Launcher.atRoot && Launcher.navigationIcon.valid)
    // When clock/nav title is shown alongside the root menu button, render them as separate pills when not toasted.
    readonly property bool splitMenuAndNav: Launcher.atRoot && hasNavStatus
    readonly property bool showSeparateMenu: splitMenuAndNav

    readonly property alias popupAnchor: popupAnchorItem
    readonly property bool menuPillVisible: menuPill.shown || menuPill.opacity > 0.01
    readonly property real menuPillOpacity: menuPill.opacity
    readonly property rect menuPillRect: Qt.rect(menuPill.x, menuPill.y, menuPill.width, menuPill.height)
    readonly property real menuPillRadius: root.menuRadius

    readonly property bool statusPillVisible: statusPill.shown
    readonly property rect statusPillRect: Qt.rect(statusPill.x, statusPill.y, statusPill.width, statusPill.height)
    readonly property real statusPillRadius: statusPill.currentRadius

    readonly property bool actionPillVisible: actionPill.shown
    readonly property rect actionPillRect: Qt.rect(actionPill.x, actionPill.y, actionPill.width, actionPill.height)
    readonly property real actionPillRadius: root.pillRadius

    implicitHeight: Config.ui.statusBarHeight + root.inset

    readonly property bool _blurEnabled: Config.blurEnabled && Config.ui.statusBarBlurEnabled && root.backdrop !== null
    readonly property bool _blurActive: root._blurEnabled && root.visible && (root.Window.window?.visible ?? false) && root.backdrop.width > 0 && root.backdrop.height > 0

    // Constant capture height avoids reallocating GPU blur textures on every frame during compact morph.
    readonly property real _capW: root.backdrop ? Math.max(1, root.backdrop.width) : Math.max(1, root.width - 2 * root.inset)
    readonly property real _capTop: root.backdrop ? (root.barTopY >= 0 ? root.barTopY : root.backdrop.height - (root.height - root.inset)) : 0
    readonly property real _capH: root.backdrop ? Math.max(1, Math.min(root.backdrop.height, (root.height - root.inset) + root.backdropPad)) : Math.max(1, root.height + root.backdropPad)
    readonly property real _capY: root.backdrop ? Math.max(0, Math.min(root.backdrop.height - root._capH, _capTop - root.backdropPad)) : 0
    readonly property real _blurX: root.inset
    readonly property real _blurY: (root.height - root.inset) - root._capH

    Item {
        id: popupAnchorItem
        x: Math.max(0, root.hInset - Config.ui.actionPanelGap)
        y: root.height - root.inset - root.bInset - root.pillHeight
        width: Math.max(0, root.width - 2 * x)
        height: root.pillHeight
    }

    // Shared 1-FBO bottom backdrop capture matching standard LauncherStatusBar technique.
    ShaderEffectSource {
        id: statusBarBackdrop
        visible: false
        live: !root.freezeBackdropCapture
        sourceItem: root._blurActive ? root.backdrop : null
        sourceRect: Qt.rect(0, root._capY, root._capW, root._capH)
        textureSize: Qt.size(
            Math.max(1, Math.round(root._capW / root.downsample)),
            Math.max(1, Math.round(root._capH / root.downsample)))
    }

    // Mask source kept effectively visible (hidden in main pass via ShaderEffectSource.hideSource) so
    // live animated pills like menuPill never miss dirty updates inside a visible:false layer container.
    Item {
        id: statusBarBlurMaskItems
        x: blurArea.x
        y: blurArea.y
        width: Math.max(1, blurArea.width)
        height: Math.max(1, blurArea.height)
        z: -10
        visible: root._blurEnabled
        enabled: false

        Rectangle {
            readonly property bool active: root.menuPillVisible && menuPill.width > 2 * root.borderOuterW && menuPill.height > 2 * root.borderOuterW
            x: menuPill.x - blurArea.x + root.borderOuterW
            y: menuPill.y - blurArea.y + root.borderOuterW
            width: active ? Math.max(0, menuPill.width - 2 * root.borderOuterW) : 0
            height: active ? Math.max(0, menuPill.height - 2 * root.borderOuterW) : 0
            radius: Math.max(0, root.menuRadius - root.borderOuterW)
            color: "white"
            opacity: menuPill.opacity
        }

        Rectangle {
            readonly property bool active: statusPill.shown && statusPill.width > 2 * root.borderOuterW && statusPill.height > 2 * root.borderOuterW
            x: statusPill.x - blurArea.x + root.borderOuterW
            y: statusPill.y - blurArea.y + root.borderOuterW
            width: active ? Math.max(0, statusPill.width - 2 * root.borderOuterW) : 0
            height: active ? Math.max(0, statusPill.height - 2 * root.borderOuterW) : 0
            radius: Math.max(0, statusPill.currentRadius - root.borderOuterW)
            color: "white"
        }

        Rectangle {
            readonly property bool active: actionPill.shown && actionPill.width > 2 * root.borderOuterW && actionPill.height > 2 * root.borderOuterW
            x: actionPill.x - blurArea.x + root.borderOuterW
            y: actionPill.y - blurArea.y + root.borderOuterW
            width: active ? Math.max(0, actionPill.width - 2 * root.borderOuterW) : 0
            height: active ? Math.max(0, actionPill.height - 2 * root.borderOuterW) : 0
            radius: Math.max(0, root.pillRadius - root.borderOuterW)
            color: "white"
        }
    }

    ShaderEffectSource {
        id: statusBarBlurMask
        visible: false
        live: root._blurActive
        hideSource: true
        sourceItem: root._blurActive ? statusBarBlurMaskItems : null
    }

    // 2-pass blur matching standard LauncherStatusBar strength, cleanly masked inside pill outer borders.
    MultiEffect {
        id: blurArea
        visible: root._blurActive
        x: root._blurX
        y: root._blurY
        width: root._capW
        height: root._capH
        source: statusBarBackdrop
        autoPaddingEnabled: false
        blurEnabled: true
        blur: 1.0
        blurMax: 64

        layer.enabled: root._blurActive
        layer.effect: MultiEffect {
            autoPaddingEnabled: false
            blurEnabled: false
            maskEnabled: true
            maskSource: statusBarBlurMask
        }
    }

    // 1. Optional Separate Menu Pill (only when Root clock/navTitle is also shown alongside menu)
    Item {
        id: menuPill
        readonly property bool shown: root.showSeparateMenu && !Launcher.toastActive
        visible: opacity > 0.01
        opacity: shown ? 1 : 0
        x: root.hInset
        y: root.height - root.inset - root.bInset - root.menuSize
        width: root.menuSize
        height: root.menuSize

        Behavior on opacity {
            enabled: root.morphMs > 0
            NumberAnimation {
                duration: root.morphMs
                easing.type: Easing.OutCubic
            }
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: root.borderOuterW
            radius: Math.max(0, root.menuRadius - root.borderOuterW)
            color: root.pillTint
        }

        AbstractButton {
            id: separateMenuButton
            anchors.fill: parent
            enabled: menuPill.shown
            Accessible.name: qsTr("Vicinae menu")
            focusPolicy: Qt.NoFocus
            hoverEnabled: true
            onClicked: Launcher.openFooterMenu()

            background: Rectangle {
                anchors.fill: parent
                anchors.margins: root.innerPad
                radius: Math.max(0, root.menuRadius - root.innerPad)
                color: Config.withAlpha(Theme.foreground, separateMenuButton.down || Launcher.footerPanel.open ? 0.13 : separateMenuButton.hovered ? 0.08 : 0)
            }

            contentItem: Item {
                ViciImage {
                    anchors.centerIn: parent
                    width: Config.ui.statusBarMenuIconSize
                    height: Config.ui.statusBarMenuIconSize
                    sourceSize: Qt.size(width, height)
                    source: Img.icon(BuiltinIcon.Vicinae).withFillColor(Theme.textMuted)
                }
            }
        }

        SourceBlendRect {
            z: 10
            anchors.fill: parent
            overlay: true
            color: "transparent"
            radius: root.menuRadius
            borderWidth: root.borderInnerW
            borderColor: root.borderInnerColor
            outerBorderWidth: root.borderOuterW
            outerBorderColor: root.borderOuterColor
        }
    }

    // 2. Unified Left/Center Morphing Pill:
    //    - Root (no clock): seamlessly morphs Menu circle <-> Toast capsule both forward & back
    //    - Root (with clock) / Subpages: smoothly morphs NavStatus <-> Toast capsule both forward & back
    Item {
        id: statusPill
        readonly property bool asMenuCircle: Launcher.atRoot && !root.hasNavStatus && !Launcher.toastActive
        readonly property real targetX: (root.showSeparateMenu && !Launcher.toastActive) ? (root.hInset + root.menuSize + root.pillGap) : root.hInset
        readonly property real availableWidth: Math.max(0, (actionPill.visible ? actionPill.x - root.pillGap : root.width - root.hInset) - targetX)
        readonly property real contentNaturalWidth: Launcher.toastActive ? toast.naturalWidth : navStatus.naturalWidth
        readonly property real targetWidth: asMenuCircle ? root.menuSize : Math.min(Math.ceil(contentNaturalWidth + 2 * root.pillPadX), Math.floor(availableWidth))
        readonly property real targetHeight: asMenuCircle ? root.menuSize : root.pillHeight
        readonly property real targetRadius: asMenuCircle ? root.menuRadius : root.pillRadius
        readonly property bool shown: Launcher.atRoot || root.hasNavStatus || Launcher.toastActive || toastSlot.visible
        property real currentRadius: targetRadius

        visible: shown
        x: targetX
        y: root.height - root.inset - root.bInset - height
        width: Math.max(root.menuSize, targetWidth)
        height: targetHeight

        Behavior on x {
            enabled: root.morphMs > 0
            NumberAnimation {
                duration: root.morphMs
                easing.type: Easing.OutCubic
            }
        }

        Behavior on width {
            enabled: root.morphMs > 0
            NumberAnimation {
                duration: root.morphMs
                easing.type: Easing.OutCubic
            }
        }

        Behavior on height {
            enabled: root.morphMs > 0
            NumberAnimation {
                duration: root.morphMs
                easing.type: Easing.OutCubic
            }
        }

        Behavior on currentRadius {
            enabled: root.morphMs > 0
            NumberAnimation {
                duration: root.morphMs
                easing.type: Easing.OutCubic
            }
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: root.borderOuterW
            radius: Math.max(0, statusPill.currentRadius - root.borderOuterW)
            color: root.pillTint
        }

        // Clipped interior so toast glow and cross-fading text never protrude outside pill corners during shrink.
        Item {
            id: statusPillInterior
            anchors.fill: parent
            anchors.margins: root.innerPad
            clip: true

            // Soft elliptical toast bloom inset & feathered to 0 near every border so dual borders remain crisp.
            Item {
                id: toastBloom
                anchors.fill: parent
                anchors.margins: Config.ui.toastGlowInset
                opacity: Launcher.toastActive ? 1 : 0
                visible: opacity > 0.01 && width > 2 && height > 2
                clip: true

                Behavior on opacity {
                    enabled: root.morphMs > 0
                    NumberAnimation {
                        duration: Math.max(100, root.morphMs)
                        easing.type: Easing.OutCubic
                    }
                }

                Shape {
                    id: toastBloomShape
                    readonly property real glowW: Math.max(1, toastBloom.width * Config.ui.toastGlowFadeStop)
                    readonly property real glowH: Math.max(1, toastBloom.height)
                    x: 0
                    y: 0
                    width: glowH
                    height: glowH
                    visible: toastBloom.visible
                    transform: Scale {
                        origin.x: 0
                        origin.y: 0
                        xScale: toastBloomShape.glowW / toastBloomShape.glowH
                        yScale: 1
                    }

                    ShapePath {
                        strokeWidth: -1
                        strokeColor: "transparent"
                        fillGradient: RadialGradient {
                            centerX: toastBloomShape.glowH * 0.5
                            centerY: toastBloomShape.glowH * 0.5
                            centerRadius: toastBloomShape.glowH * 0.5
                            focalX: toastBloomShape.glowH * 0.32
                            focalY: toastBloomShape.glowH * 0.5
                            focalRadius: 0

                            GradientStop {
                                position: 0.0
                                color: Config.withAlpha(toast.stateColor, Config.ui.toastGlowPeakAlpha)
                            }
                            GradientStop {
                                position: 0.28
                                color: Config.withAlpha(toast.stateColor, Config.ui.toastGlowPeakAlpha * 0.72)
                            }
                            GradientStop {
                                position: 0.58
                                color: Config.withAlpha(toast.stateColor, Config.ui.toastGlowPeakAlpha * 0.28)
                            }
                            GradientStop {
                                position: 0.82
                                color: Config.withAlpha(toast.stateColor, Config.ui.toastGlowPeakAlpha * 0.06)
                            }
                            GradientStop {
                                position: 1.0
                                color: Config.withAlpha(toast.stateColor, 0.0)
                            }
                        }

                        startX: 0
                        startY: 0
                        PathLine {
                            x: toastBloomShape.glowH
                            y: 0
                        }
                        PathLine {
                            x: toastBloomShape.glowH
                            y: toastBloomShape.glowH
                        }
                        PathLine {
                            x: 0
                            y: toastBloomShape.glowH
                        }
                        PathLine {
                            x: 0
                            y: 0
                        }
                    }
                }
            }

            // Inline menu button state (at Root without clock when idle)
            AbstractButton {
                id: inlineMenuButton
                anchors.fill: parent
                enabled: statusPill.asMenuCircle
                visible: opacity > 0.01
                opacity: statusPill.asMenuCircle ? 1 : 0
                Accessible.name: qsTr("Vicinae menu")
                focusPolicy: Qt.NoFocus
                hoverEnabled: true
                onClicked: Launcher.openFooterMenu()

                Behavior on opacity {
                    enabled: root.morphMs > 0
                    NumberAnimation {
                        duration: Math.max(80, Math.round(root.morphMs * 0.75))
                        easing.type: Easing.OutCubic
                    }
                }

                background: Rectangle {
                    radius: Math.max(0, statusPill.currentRadius - root.innerPad)
                    color: Config.withAlpha(Theme.foreground, inlineMenuButton.down || Launcher.footerPanel.open ? 0.13 : inlineMenuButton.hovered ? 0.08 : 0)
                }

                contentItem: Item {
                    ViciImage {
                        anchors.centerIn: parent
                        width: Config.ui.statusBarMenuIconSize
                        height: Config.ui.statusBarMenuIconSize
                        sourceSize: Qt.size(width, height)
                        source: Img.icon(BuiltinIcon.Vicinae).withFillColor(Theme.textMuted)
                    }
                }
            }

            // Navigation title slot (Subpages or Root clock)
            Item {
                id: navSlot
                anchors.fill: parent
                anchors.leftMargin: Math.max(0, root.pillPadX - root.innerPad)
                anchors.rightMargin: Math.max(0, root.pillPadX - root.innerPad)
                opacity: (!Launcher.toastActive && root.hasNavStatus) ? 1 : 0
                visible: opacity > 0.01

                Behavior on opacity {
                    enabled: root.morphMs > 0
                    NumberAnimation {
                        duration: Math.max(80, Math.round(root.morphMs * 0.75))
                        easing.type: Easing.OutCubic
                    }
                }

                FooterNavStatus {
                    id: navStatus
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    availableWidth: Math.max(0, width)
                    clickable: false
                    showIcon: !root.showSeparateMenu
                    textColor: Theme.textMuted
                }
            }

            // Toast notification slot (cross-fades smoothly forward and back)
            Item {
                id: toastSlot
                anchors.fill: parent
                anchors.leftMargin: Math.max(0, root.pillPadX - root.innerPad)
                anchors.rightMargin: Math.max(0, root.pillPadX - root.innerPad)
                opacity: Launcher.toastActive ? 1 : 0
                visible: opacity > 0.01

                Behavior on opacity {
                    enabled: root.morphMs > 0
                    NumberAnimation {
                        duration: Math.max(80, Math.round(root.morphMs * 0.75))
                        easing.type: Easing.OutCubic
                    }
                }

                FooterToast {
                    id: toast
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    constrained: true
                }
            }
        }

        SourceBlendRect {
            z: 10
            anchors.fill: parent
            overlay: true
            color: "transparent"
            radius: statusPill.currentRadius
            borderWidth: root.borderInnerW
            borderColor: root.borderInnerColor
            outerBorderWidth: root.borderOuterW
            outerBorderColor: root.borderOuterColor
        }
    }

    // 3. Right Primary + Actions Pill
    Item {
        id: actionPill
        readonly property bool shown: Launcher.actionPanel.primaryActionTitle !== "" || Launcher.actionPanel.hasMultipleActions
        readonly property real maxActionWidth: root.width * 0.65
        readonly property int minBtnInset: root.innerPad + 1
        readonly property int btnH: Config.ui.statusBarPillButtonHeight > 0
            ? Math.min(Math.max(16, root.pillHeight - 2 * root.innerPad), Config.ui.statusBarPillButtonHeight)
            : Math.max(16, root.pillHeight - 2 * (Config.ui.statusBarPillButtonInset >= 0 ? Math.max(root.innerPad, Config.ui.statusBarPillButtonInset) : minBtnInset))
        readonly property int btnGapY: Math.max(root.innerPad, Math.floor((root.pillHeight - btnH) / 2))
        readonly property int btnGapX: Config.ui.statusBarPillButtonInset >= 0
            ? Math.max(root.innerPad, Config.ui.statusBarPillButtonInset)
            : btnGapY

        width: Math.min(Math.ceil(actionRow.implicitWidth + 2 * btnGapX), Math.floor(maxActionWidth))
        height: root.pillHeight
        x: root.width - root.hInset - width
        y: root.height - root.inset - root.bInset - root.pillHeight
        visible: shown

        Rectangle {
            anchors.fill: parent
            anchors.margins: root.borderOuterW
            radius: Math.max(0, root.pillRadius - root.borderOuterW)
            color: root.pillTint
        }

        RowLayout {
            id: actionRow
            z: 3
            anchors.fill: parent
            anchors.leftMargin: actionPill.btnGapX
            anchors.rightMargin: actionPill.btnGapX
            anchors.topMargin: actionPill.btnGapY
            anchors.bottomMargin: actionPill.btnGapY
            spacing: Config.ui.statusBarPillButtonDividerSpacing

            ActionButton {
                id: primaryButton
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                visible: Launcher.actionPanel.primaryActionTitle !== ""
                label: Launcher.actionPanel.primaryActionTitle
                tokens: Launcher.actionPanel.primaryActionShortcutTokens
                primary: true
                hasRightSibling: actionsButton.visible
                onClicked: Launcher.actionPanel.executePrimaryAction()
            }

            Rectangle {
                visible: primaryButton.visible && actionsButton.visible
                Layout.preferredWidth: 1
                Layout.preferredHeight: Math.min(12, Math.max(8, actionPill.btnH - 10))
                Layout.alignment: Qt.AlignVCenter
                color: Config.withAlpha(Theme.foreground, 0.14)
            }

            ActionButton {
                id: actionsButton
                Layout.alignment: Qt.AlignVCenter
                visible: Launcher.actionPanel.hasMultipleActions
                label: qsTr("Actions")
                tokens: Keybinds.toggleActionPanelTokens
                active: Launcher.actionPanel.open
                hasLeftSibling: primaryButton.visible
                onClicked: Launcher.actionPanel.toggle(true)
            }
        }

        SourceBlendRect {
            z: 10
            anchors.fill: parent
            overlay: true
            color: "transparent"
            radius: root.pillRadius
            borderWidth: root.borderInnerW
            borderColor: root.borderInnerColor
            outerBorderWidth: root.borderOuterW
            outerBorderColor: root.borderOuterColor
        }
    }

    component ActionButton: AbstractButton {
        id: button
        required property string label
        required property var tokens
        property bool primary: false
        property bool active: false
        property bool hasLeftSibling: false
        property bool hasRightSibling: false

        readonly property int btnH: actionPill.btnH
        readonly property int outerCornerR: Config.ui.statusBarPillButtonRadius >= 0
            ? Config.ui.statusBarPillButtonRadius
            : Math.max(0, root.pillRadius - Math.min(actionPill.btnGapX, actionPill.btnGapY))
        readonly property int innerCornerR: Config.ui.statusBarPillButtonInnerRadius >= 0
            ? Config.ui.statusBarPillButtonInnerRadius
            : outerCornerR

        implicitWidth: labelRow.implicitWidth + 2 * Config.ui.statusBarPillButtonPaddingX
        implicitHeight: btnH
        leftPadding: Config.ui.statusBarPillButtonPaddingX
        rightPadding: Config.ui.statusBarPillButtonPaddingX
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        Accessible.name: label

        background: Rectangle {
            topLeftRadius: button.hasLeftSibling ? button.innerCornerR : button.outerCornerR
            bottomLeftRadius: button.hasLeftSibling ? button.innerCornerR : button.outerCornerR
            topRightRadius: button.hasRightSibling ? button.innerCornerR : button.outerCornerR
            bottomRightRadius: button.hasRightSibling ? button.innerCornerR : button.outerCornerR
            color: Config.withAlpha(Theme.foreground, button.down || button.active ? 0.13 : button.hovered ? 0.08 : 0)
        }

        contentItem: RowLayout {
            id: labelRow
            spacing: Config.ui.statusBarPillButtonSpacing

            Text {
                Layout.fillWidth: true
                text: button.label
                font.family: Theme.fontFamily
                font.pointSize: Config.ui.statusBarTextSize > 0 ? Config.ui.statusBarTextSize : Theme.smallerFontSize
                font.weight: button.primary ? Config.ui.statusBarPrimaryTextWeight : Config.ui.statusBarTextWeight
                color: Theme.foreground
                elide: Text.ElideRight
            }

            ShortcutBadge {
                tokens: button.tokens
                contentColor: Config.withAlpha(Theme.foreground, 0.85)
                keycapSize: Config.ui.statusBarKeycapHeight
                keycapIconSize: Config.ui.statusBarKeycapIconSize
                surfaceColor: root.keycapSurface
                borderColor: root.keycapBorder
                transform: Translate {
                    x: Config.ui.statusBarKeycapOffsetX
                    y: Config.ui.statusBarKeycapOffsetY
                }
            }
        }
    }
}

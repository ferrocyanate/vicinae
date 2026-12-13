pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import Vicinae

Item {
    id: root
    required property Item backdrop
    required property int windowRadius
    required property int windowHeight
    required property int windowWidth
    required property int inset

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

    readonly property int borderInnerW: Config.ui.pillInnerWidth
    readonly property int borderOuterW: Config.ui.pillOuterWidth
    readonly property int glowInset: borderInnerW + borderOuterW + Config.ui.toastGlowInset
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

    readonly property alias popupAnchor: popupAnchorItem
    implicitHeight: Config.ui.statusBarHeight + root.inset

    readonly property bool _blurActive: root.visible && (root.Window.window?.visible ?? false) && Config.blurEnabled && Config.ui.statusBarBlurEnabled && !Launcher.compacted && root.backdrop !== null && root.backdrop.width > 0 && root.backdrop.height > 0

    Item {
        id: popupAnchorItem
        x: Math.max(0, root.hInset - Config.ui.actionPanelGap)
        y: root.height - root.inset - root.bInset - root.pillHeight
        width: Math.max(0, root.width - 2 * x)
        height: root.pillHeight
    }

    // Shared 1-FBO bottom backdrop capture matching inline LauncherStatusBar memory footprint.
    ShaderEffectSource {
        id: statusBarBackdrop
        visible: false
        sourceItem: root._blurActive ? root.backdrop : null
        sourceRect: Qt.rect(
            -root.inset,
            Math.max(0, (root.backdrop?.height ?? 0) - (root.height - root.inset) - root.backdropPad),
            Math.max(1, root.width),
            Math.max(1, root.height + root.backdropPad))
        textureSize: Qt.size(
            Math.max(1, Math.round(root.width / root.downsample)),
            Math.max(1, Math.round((root.height + root.backdropPad) / root.downsample)))
    }

    MultiEffect {
        visible: root._blurActive
        y: -root.backdropPad
        width: root.width
        height: root.height + root.backdropPad
        source: statusBarBackdrop
        autoPaddingEnabled: false
        blurEnabled: true
        blur: 1.0
        blurMax: 64

        layer.enabled: root._blurActive
        layer.effect: MultiEffect {
            autoPaddingEnabled: false
            blurEnabled: true
            blur: 1.0
            blurMax: 64
            maskEnabled: true
            maskSource: statusBarBlurMask
        }
    }

    // Anchor rectangles define pill positions/sizes (shared by both blur mask and foreground pills).
    Item {
        id: menuAnchor
        x: root.hInset
        y: root.height - root.inset - root.bInset - root.menuSize
        width: root.menuSize
        height: root.menuSize
        visible: Launcher.atRoot && !Launcher.toastActive
    }

    Item {
        id: statusAnchor
        x: menuAnchor.visible ? menuAnchor.x + menuAnchor.width + root.pillGap : root.hInset
        y: root.height - root.inset - root.bInset - root.pillHeight
        readonly property real availableWidth: Math.max(0, (actionAnchor.visible ? actionAnchor.x - root.pillGap : root.width - root.hInset) - x)
        readonly property real desiredWidth: (Launcher.toastActive ? toast.naturalWidth : navStatus.naturalWidth) + 2 * root.pillPadX
        width: Math.min(Math.ceil(desiredWidth), Math.floor(availableWidth))
        height: root.pillHeight
        visible: Launcher.toastActive || Launcher.navigationTitle !== "" || (!Launcher.atRoot && Launcher.navigationIcon.valid)

        Behavior on width {
            enabled: Config.ui.statusBarMorphDurationMs > 0
            NumberAnimation {
                duration: Config.ui.statusBarMorphDurationMs
                easing.type: Easing.OutCubic
            }
        }
    }

    Item {
        id: actionAnchor
        readonly property real maxActionWidth: root.width * 0.65
        width: Math.min(Math.ceil(actionRow.implicitWidth + 8), Math.floor(maxActionWidth))
        height: root.pillHeight
        x: root.width - root.hInset - width
        y: root.height - root.inset - root.bInset - root.pillHeight
        visible: Launcher.actionPanel.primaryActionTitle !== "" || Launcher.actionPanel.hasMultipleActions
    }

    // Shared mask matching the 3 live pill positions (including morphing status width).
    Item {
        id: statusBarBlurMask
        width: root.width
        height: root.height + root.backdropPad
        visible: false
        layer.enabled: root._blurActive

        Rectangle {
            visible: menuAnchor.visible
            x: menuAnchor.x
            y: root.backdropPad + menuAnchor.y
            width: menuAnchor.width
            height: menuAnchor.height
            radius: root.menuRadius
            color: "white"
        }

        Rectangle {
            visible: statusAnchor.visible
            x: statusAnchor.x
            y: root.backdropPad + statusAnchor.y
            width: statusAnchor.width
            height: statusAnchor.height
            radius: root.pillRadius
            color: "white"
        }

        Rectangle {
            visible: actionAnchor.visible
            x: actionAnchor.x
            y: root.backdropPad + actionAnchor.y
            width: actionAnchor.width
            height: actionAnchor.height
            radius: root.pillRadius
            color: "white"
        }
    }

    // 1. Left Menu Pill
    Item {
        id: menuPill
        visible: menuAnchor.visible
        x: menuAnchor.x
        y: menuAnchor.y
        width: menuAnchor.width
        height: menuAnchor.height

        Rectangle {
            anchors.fill: parent
            anchors.margins: root.borderOuterW
            radius: Math.max(0, root.menuRadius - root.borderOuterW)
            color: root.pillTint
        }

        AbstractButton {
            id: menuButton
            anchors.fill: parent
            Accessible.name: qsTr("Vicinae menu")
            focusPolicy: Qt.NoFocus
            hoverEnabled: true
            onClicked: Launcher.openFooterMenu()

            background: Rectangle {
                anchors.fill: parent
                anchors.margins: root.borderInnerW + root.borderOuterW
                radius: Math.max(0, root.menuRadius - root.borderInnerW - root.borderOuterW)
                color: Config.withAlpha(Theme.foreground, menuButton.down || Launcher.footerPanel.open ? 0.13 : menuButton.hovered ? 0.08 : 0)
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

    // 2. Center Morphing Status / Toast Pill
    Item {
        id: statusPill
        visible: statusAnchor.visible
        x: statusAnchor.x
        y: statusAnchor.y
        width: statusAnchor.width
        height: statusAnchor.height

        Rectangle {
            anchors.fill: parent
            anchors.margins: root.borderOuterW
            radius: Math.max(0, root.pillRadius - root.borderOuterW)
            color: root.pillTint
        }

        // Inward-fading toast bloom strictly padded inside borders so crisp dual borders stay 100% intact.
        Rectangle {
            id: toastBloom
            z: 1
            anchors.fill: parent
            anchors.margins: root.glowInset
            radius: Math.max(0, root.pillRadius - root.glowInset)
            opacity: Launcher.toastActive ? 1 : 0
            visible: opacity > 0

            Behavior on opacity {
                NumberAnimation {
                    duration: 180
                    easing.type: Easing.OutCubic
                }
            }

            gradient: Gradient {
                orientation: Gradient.Horizontal

                GradientStop {
                    position: 0.0
                    color: Config.withAlpha(toast.stateColor, Config.ui.toastGlowPeakAlpha * 0.45)
                }
                GradientStop {
                    position: 0.10
                    color: Config.withAlpha(toast.stateColor, Config.ui.toastGlowPeakAlpha)
                }
                GradientStop {
                    position: Math.min(0.45, Config.ui.toastGlowFadeStop * 0.55)
                    color: Config.withAlpha(toast.stateColor, Config.ui.toastGlowPeakAlpha * 0.35)
                }
                GradientStop {
                    position: Config.ui.toastGlowFadeStop
                    color: Config.withAlpha(toast.stateColor, 0)
                }
                GradientStop {
                    position: 1.0
                    color: "transparent"
                }
            }
        }

        // Subtle inner top haze kiss fading toward edges (kept strictly inside borders).
        Rectangle {
            z: 2
            anchors.top: parent.top
            anchors.topMargin: root.borderOuterW + root.borderInnerW
            anchors.left: parent.left
            anchors.leftMargin: Math.max(root.glowInset, Math.round(root.pillRadius * 0.45))
            width: Math.max(0, Math.round(parent.width * 0.48))
            height: 1
            opacity: Launcher.toastActive ? 0.55 : 0
            visible: opacity > 0 && width > 8

            Behavior on opacity {
                NumberAnimation {
                    duration: 180
                    easing.type: Easing.OutCubic
                }
            }

            gradient: Gradient {
                orientation: Gradient.Horizontal

                GradientStop {
                    position: 0.0
                    color: "transparent"
                }
                GradientStop {
                    position: 0.22
                    color: Config.withAlpha(toast.stateColor, 0.55)
                }
                GradientStop {
                    position: 1.0
                    color: "transparent"
                }
            }
        }

        FooterNavStatus {
            id: navStatus
            z: 3
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: root.pillPadX
            anchors.rightMargin: root.pillPadX
            anchors.verticalCenter: parent.verticalCenter
            availableWidth: Math.max(0, statusAnchor.width - 2 * root.pillPadX)
            clickable: false
            textColor: Theme.textMuted
            visible: !Launcher.toastActive
        }

        FooterToast {
            id: toast
            z: 3
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: root.pillPadX
            anchors.rightMargin: root.pillPadX
            anchors.verticalCenter: parent.verticalCenter
            constrained: true
            visible: Launcher.toastActive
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

    // 3. Right Primary + Actions Pill
    Item {
        id: actionPill
        visible: actionAnchor.visible
        x: actionAnchor.x
        y: actionAnchor.y
        width: actionAnchor.width
        height: actionAnchor.height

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
            anchors.margins: 4
            spacing: 0

            ActionButton {
                id: primaryButton
                Layout.fillWidth: true
                visible: Launcher.actionPanel.primaryActionTitle !== ""
                label: Launcher.actionPanel.primaryActionTitle
                tokens: Launcher.actionPanel.primaryActionShortcutTokens
                primary: true
                onClicked: Launcher.actionPanel.executePrimaryAction()
            }

            Rectangle {
                visible: primaryButton.visible && actionsButton.visible
                Layout.preferredWidth: 1
                Layout.preferredHeight: 12
                Layout.alignment: Qt.AlignVCenter
                color: Config.withAlpha(Theme.foreground, 0.14)
            }

            ActionButton {
                id: actionsButton
                visible: Launcher.actionPanel.hasMultipleActions
                label: qsTr("Actions")
                tokens: Keybinds.toggleActionPanelTokens
                active: Launcher.actionPanel.open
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

        readonly property int btnH: Math.min(root.pillHeight - 4, Config.ui.statusBarPillButtonHeight)
        readonly property int btnR: Config.ui.statusBarPillButtonRadius >= 0 ? Config.ui.statusBarPillButtonRadius : Math.round(btnH / 2)

        implicitWidth: labelRow.implicitWidth + 2 * Config.ui.statusBarPillButtonPaddingX
        implicitHeight: btnH
        leftPadding: Config.ui.statusBarPillButtonPaddingX
        rightPadding: Config.ui.statusBarPillButtonPaddingX
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        Accessible.name: label

        background: Rectangle {
            radius: button.btnR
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
            }
        }
    }
}

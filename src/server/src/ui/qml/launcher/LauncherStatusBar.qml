pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import Vicinae

Item {
    id: root
    required property Item backdrop
    required property int windowRadius
    required property int windowHeight
    required property int windowWidth
    required property int inset
    readonly property alias popupAnchor: footer
    implicitHeight: 41 + root.inset
    clip: true

    readonly property int backdropPad: 64

    ShaderEffectSource {
        id: statusBarBackdrop
        visible: false
        sourceItem: Config.floatingStatusBar ? root.backdrop : null
        sourceRect: Qt.rect(-root.inset, root.backdrop.height - (root.height - root.inset) - root.backdropPad, root.width, root.height + root.backdropPad)
        textureSize: Qt.size(Math.max(1, Math.round(root.width / 10)), Math.max(1, Math.round((root.height + root.backdropPad) / 10)))
    }

    MultiEffect {
        visible: Config.floatingStatusBar
        y: -root.backdropPad
        width: root.width
        height: root.height + root.backdropPad
        source: statusBarBackdrop
        autoPaddingEnabled: false
        blurEnabled: true
        blur: 1.0
        blurMax: 64

        layer.enabled: true
        layer.effect: MultiEffect {
            autoPaddingEnabled: false
            blurEnabled: true
            blur: 1.0
            blurMax: 64
            maskEnabled: true
            maskSource: statusBarBlurMask
        }
    }

    Rectangle {
        width: root.windowWidth
        height: root.windowHeight
        anchors.bottom: parent.bottom
        radius: root.windowRadius
        color: Config.withAlpha(Theme.statusBarBackground, (Config.floatingStatusBar ? 0.78 : 1.0) * Config.windowOpacity)
    }

    Rectangle {
        width: root.windowWidth
        height: root.windowHeight
        anchors.bottom: parent.bottom
        radius: root.windowRadius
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
                color: Config.withAlpha(footer.toastStateColor, Theme.isDark ? 0.24 : 0.16)
            }
            GradientStop {
                position: 0.14
                color: Config.withAlpha(footer.toastStateColor, Theme.isDark ? 0.14 : 0.09)
            }
            GradientStop {
                position: 0.40
                color: Config.withAlpha(footer.toastStateColor, Theme.isDark ? 0.05 : 0.03)
            }
            GradientStop {
                position: 0.74
                color: Config.withAlpha(footer.toastStateColor, 0)
            }
            GradientStop {
                position: 1.0
                color: "transparent"
            }
        }
    }

    ViciDivider {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.inset
        anchors.rightMargin: root.inset
    }

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.inset
        anchors.rightMargin: root.inset
        height: 1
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
                color: Config.withAlpha(footer.toastStateColor, 0.35)
            }
            GradientStop {
                position: 0.04
                color: Qt.rgba(1, 1, 1, Theme.isDark ? 0.36 : 0.48)
            }
            GradientStop {
                position: 0.12
                color: Config.withAlpha(footer.toastStateColor, 0.58)
            }
            GradientStop {
                position: 0.38
                color: Config.withAlpha(footer.toastStateColor, 0.16)
            }
            GradientStop {
                position: 0.72
                color: Config.withAlpha(footer.toastStateColor, 0)
            }
            GradientStop {
                position: 1.0
                color: "transparent"
            }
        }
    }

    Footer {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: root.inset
        anchors.rightMargin: root.inset
        anchors.bottomMargin: root.inset
        height: 40
    }

    Item {
        id: statusBarBlurMask
        width: root.width
        height: root.height + root.backdropPad
        visible: false
        layer.enabled: true

        Rectangle {
            width: root.windowWidth
            height: root.windowHeight
            anchors.bottom: parent.bottom
            radius: root.windowRadius
            color: "white"
        }
    }
}

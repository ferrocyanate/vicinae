pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Item {
    id: root
    property bool loading: false
    property bool dividerVisible: true
    property int showDelay: 110
    property int hideDelay: 120

    readonly property int glowHeight: Math.max(3, Config.ui.searchBarLoadingBarGlowHeight)
    readonly property real coreHeight: Config.ui.searchBarLoadingBarHeight
    readonly property real glowAlpha: Config.ui.searchBarLoadingBarGlowAlpha
    readonly property real beamW: Math.max(48, Math.round(root.width * Config.ui.searchBarLoadingBarBeamRatio))
    readonly property real _edgeFade: Math.min(0.18, 20 / Math.max(1, root.width))
    readonly property color _trackColor: Config.withAlpha(Theme.divider, Theme.isDark ? 0.24 : 0.16)
    readonly property color _activeTrackColor: Config.withAlpha(Theme.foreground, Theme.isDark ? 0.10 : 0.08)
    readonly property color _beamTint: Config.ui.hasSearchBarLoadingBarColor
        ? Config.ui.searchBarLoadingBarColor
        : (Theme.isDark ? Theme.foreground : Theme.loadingBar)
    readonly property color _beamCore: Config.ui.hasSearchBarLoadingBarColor
        ? Qt.lighter(Config.ui.searchBarLoadingBarColor, 1.32)
        : (Theme.isDark ? "#ffffff" : Theme.accent)

    property bool _active: false
    readonly property bool visualActive: _active || shimmerLayer.opacity > 0.01

    implicitHeight: glowHeight
    clip: true

    // Hairline search bar separator with soft feathered ends (Raycast macOS / Liquid Glass style).
    Rectangle {
        id: baseTrack
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        visible: root.dividerVisible || shimmerLayer.opacity > 0.01
        readonly property color lineColor: root._active ? root._activeTrackColor : root._trackColor

        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: root._edgeFade > 0 ? "transparent" : baseTrack.lineColor }
            GradientStop { position: root._edgeFade; color: baseTrack.lineColor }
            GradientStop { position: 1.0 - root._edgeFade; color: baseTrack.lineColor }
            GradientStop { position: 1.0; color: root._edgeFade > 0 ? "transparent" : baseTrack.lineColor }
        }
    }

    // Raycast-style sweeping luminous shimmer beam + subtle vertical glass glow along the divider axis.
    Item {
        id: shimmerLayer
        anchors.fill: parent
        opacity: root._active ? 1.0 : 0.0
        visible: opacity > 0.01

        Behavior on opacity {
            NumberAnimation {
                duration: root._active ? 140 : 200
                easing.type: Easing.OutCubic
            }
        }

        Item {
            id: beam
            width: root.beamW
            height: parent.height
            y: 0
            x: -width

            // Outer soft glass bloom.
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.right: parent.right
                height: root.glowHeight
                visible: root.glowAlpha > 0.005 && height > root.coreHeight + 1
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: Config.withAlpha(root._beamTint, 0.0) }
                    GradientStop { position: 0.28; color: Config.withAlpha(root._beamTint, root.glowAlpha * 0.18) }
                    GradientStop { position: 0.55; color: Config.withAlpha(root._beamCore, root.glowAlpha * 0.34) }
                    GradientStop { position: 0.78; color: Config.withAlpha(root._beamTint, root.glowAlpha * 0.16) }
                    GradientStop { position: 1.0; color: Config.withAlpha(root._beamTint, 0.0) }
                }
            }

            // Inner tighter glow tightly hugging the core hairline.
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.right: parent.right
                height: Math.max(2, Math.round(root.glowHeight * 0.45))
                visible: root.glowAlpha > 0.005 && height > root.coreHeight
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: Config.withAlpha(root._beamTint, 0.0) }
                    GradientStop { position: 0.25; color: Config.withAlpha(root._beamTint, root.glowAlpha * 0.36) }
                    GradientStop { position: 0.54; color: Config.withAlpha(root._beamCore, root.glowAlpha * 0.72) }
                    GradientStop { position: 0.80; color: Config.withAlpha(root._beamTint, root.glowAlpha * 0.30) }
                    GradientStop { position: 1.0; color: Config.withAlpha(root._beamTint, 0.0) }
                }
            }

            // Crisp shiny core line gliding directly across the divider track.
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.right: parent.right
                height: root.coreHeight
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: Config.withAlpha(root._beamTint, 0.0) }
                    GradientStop { position: 0.20; color: Config.withAlpha(root._beamTint, 0.42) }
                    GradientStop { position: 0.50; color: Config.withAlpha(root._beamCore, 0.94) }
                    GradientStop { position: 0.58; color: Config.withAlpha(root._beamCore, 1.0) }
                    GradientStop { position: 0.82; color: Config.withAlpha(root._beamTint, 0.28) }
                    GradientStop { position: 1.0; color: Config.withAlpha(root._beamTint, 0.0) }
                }
            }
        }

        NumberAnimation {
            id: slideAnimation
            target: beam
            property: "x"
            from: -beam.width
            to: root.width
            duration: Config.ui.searchBarLoadingBarDurationMs
            easing.type: Easing.InOutSine
            loops: Animation.Infinite
            running: shimmerLayer.visible && root.width > 0
        }
    }

    Timer {
        id: debounce
        onTriggered: {
            if (root.loading) {
                beam.x = -beam.width;
                root._active = true;
            } else {
                root._active = false;
            }
        }
    }

    onLoadingChanged: {
        debounce.interval = loading ? root.showDelay : root.hideDelay;
        debounce.restart();
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Vicinae

Item {
    id: root
    required property url viewUrl
    required property var viewProperties
    property QtObject retainedHost: null
    property real headerInset: 0
    property real topInset: headerInset
    readonly property alias view: loader.item
    readonly property bool pageDeactivating: StackView.status === StackView.Deactivating || StackView.status === StackView.Inactive
    property bool _hostRetained: false

    function releaseHostOnce() {
        if (!_hostRetained)
            return;
        _hostRetained = false;
        if (retainedHost)
            Launcher.releaseViewHost(retainedHost);
    }

    // Covered and exiting pages keep their geometry and scroll position.
    Binding {
        target: root
        property: "topInset"
        value: root.headerInset
        when: root.StackView.status === StackView.Active || root.StackView.status === StackView.Activating
        restoreMode: Binding.RestoreNone
    }

    Loader {
        id: loader
        y: root.topInset
        width: root.width
        height: Math.max(0, root.height - y)
    }

    Component.onCompleted: {
        if (retainedHost) {
            _hostRetained = true;
            Launcher.retainViewHost(retainedHost);
        }
        loader.setSource(viewUrl, viewProperties);
    }

    StackView.onRemoved: releaseHostOnce()
    Component.onDestruction: releaseHostOnce()

    function restoreFocus() {
        // qmllint disable missing-property
        if (loader.item && typeof loader.item.restoreFocus === "function")
            loader.item.restoreFocus();
        // qmllint enable missing-property
    }

    StackView.onActivated: Qt.callLater(restoreFocus)
}

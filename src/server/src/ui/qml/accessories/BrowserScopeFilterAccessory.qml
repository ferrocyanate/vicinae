pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

SearchableDropdown {
    id: root
    compact: true
    minimumWidth: 140
    popupMinimumWidth: 260
    visible: Boolean(root._host && root._host.showScopeAccessory)

    readonly property var _host: Launcher.commandViewHost

    model: _host?.scopeFilterModel ?? null

    currentItem: {
        const m = _host?.scopeFilterModel;
        const id = _host?.currentScopeId;
        if (!m || id === undefined)
            return null;
        return m.itemDataById(id);
    }

    onActivated: item => {
        if (root._host)
            root._host.setScopeFilter(item.id);
    }
}

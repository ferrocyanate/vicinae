pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

SearchableDropdown {
    id: root
    compact: true
    minimumWidth: 140

    readonly property var _host: Launcher.commandViewHost

    model: _host?.inputFilterModel ?? null

    currentItem: {
        const m = _host?.inputFilterModel;
        const id = _host?.currentInputId;
        if (!m || id === undefined)
            return null;
        return m.itemDataById(id);
    }

    onActivated: item => {
        if (root._host)
            root._host.setInputFilter(item.id);
    }
}

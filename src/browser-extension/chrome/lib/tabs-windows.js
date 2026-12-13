import { chromeCall, hasPermission } from './chrome-async.js';

export function serializeTab(tab) {
  return {
    id: tab.id,
    windowId: tab.windowId,
    index: tab.index,
    groupId: typeof tab.groupId === 'number' && tab.groupId >= 0 ? tab.groupId : -1,
    title: tab.title || tab.pendingUrl || tab.url || '',
    url: tab.url || tab.pendingUrl || '',
    active: Boolean(tab.active),
    incognito: Boolean(tab.incognito),
    muted: Boolean(tab.mutedInfo?.muted),
    mutedReason: tab.mutedInfo?.reason || undefined,
    audible: Boolean(tab.audible),
    lastAccessed: typeof tab.lastAccessed === 'number' ? tab.lastAccessed : 0,
    pinned: Boolean(tab.pinned),
    discarded: Boolean(tab.discarded),
    frozen: Boolean(tab.frozen),
    autoDiscardable: tab.autoDiscardable !== undefined ? Boolean(tab.autoDiscardable) : true,
    openerTabId: typeof tab.openerTabId === 'number' ? tab.openerTabId : undefined,
  };
}

export function serializeWindow(win) {
  const activeTab = Array.isArray(win.tabs) ? win.tabs.find((t) => t.active) : undefined;
  return {
    id: win.id,
    focused: Boolean(win.focused),
    incognito: Boolean(win.incognito),
    windowType: win.type || 'normal',
    state: win.state || 'normal',
    activeTabTitle: activeTab ? activeTab.title || activeTab.url || undefined : undefined,
  };
}

export function serializeTabGroup(group) {
  return {
    id: group.id,
    windowId: group.windowId,
    title: group.title || undefined,
    color: group.color || 'grey',
    collapsed: Boolean(group.collapsed),
  };
}

export async function getAllTabs() {
  const tabs = await chromeCall((q, cb) => chrome.tabs.query(q, cb), {});
  return tabs.filter((t) => t.id !== undefined).map(serializeTab);
}

export async function getAllWindows() {
  const wins = await chromeCall((q, cb) => chrome.windows.getAll(q, cb), { populate: true });
  return wins.filter((w) => w.id !== undefined).map(serializeWindow);
}

export async function getAllTabGroups() {
  if (!chrome.tabGroups?.query) return [];
  const groups = await chromeCall((q, cb) => chrome.tabGroups.query(q, cb), {});
  return groups.map(serializeTabGroup);
}

export async function focusTab({ tabId }) {
  const tab = await chromeCall((id, cb) => chrome.tabs.get(id, cb), tabId);
  await chromeCall((id, props, cb) => chrome.tabs.update(id, props, cb), tabId, { active: true });
  if (typeof tab.windowId === 'number') {
    await chromeCall((id, props, cb) => chrome.windows.update(id, props, cb), tab.windowId, {
      focused: true,
      drawAttention: false,
    });
  }
}

export async function activateTabOnly({ tabId }) {
  await chromeCall((id, props, cb) => chrome.tabs.update(id, props, cb), tabId, { active: true });
}

export async function navigateTab({ tabId, url, focus }) {
  await chromeCall((id, props, cb) => chrome.tabs.update(id, props, cb), tabId, {
    url,
    ...(focus ? { active: true } : {}),
  });
  if (focus) {
    const tab = await chromeCall((id, cb) => chrome.tabs.get(id, cb), tabId);
    if (typeof tab.windowId === 'number') {
      await chromeCall((id, props, cb) => chrome.windows.update(id, props, cb), tab.windowId, {
        focused: true,
      });
    }
  }
}

export async function toggleFocusPopup({ tabId }) {
  const tab = await chromeCall((id, cb) => chrome.tabs.get(id, cb), tabId);
  const currentWin = await chromeCall((id, cb) => chrome.windows.get(id, cb), tab.windowId);
  const isPopup = currentWin.type === 'popup' || currentWin.type === 'panel' || currentWin.type === 'app';

  if (isPopup) {
    const allWins = await chromeCall((q, cb) => chrome.windows.getAll(q, cb), {});
    const targetNormal =
      allWins.find((w) => w.type === 'normal' && w.incognito === tab.incognito && w.focused) ||
      allWins.find((w) => w.type === 'normal' && w.incognito === tab.incognito && w.id !== currentWin.id) ||
      allWins.find((w) => w.type === 'normal' && w.id !== currentWin.id);

    if (targetNormal) {
      await chromeCall(
        (id, p, cb) => chrome.tabs.move(id, p, cb),
        tabId,
        { windowId: targetNormal.id, index: -1 },
      );
      await chromeCall((id, p, cb) => chrome.tabs.update(id, p, cb), tabId, { active: true });
      await chromeCall((id, p, cb) => chrome.windows.update(id, p, cb), targetNormal.id, { focused: true });
    } else {
      await chromeCall((o, cb) => chrome.windows.create(o, cb), {
        tabId,
        type: 'normal',
        focused: true,
        incognito: Boolean(tab.incognito),
      });
    }
    return 'attached';
  }

  await chromeCall((o, cb) => chrome.windows.create(o, cb), {
    tabId,
    type: 'popup',
    focused: true,
    width: 1100,
    height: 750,
  });
  return 'focused';
}

export async function closeTab({ tabId }) {
  await chromeCall((id, cb) => chrome.tabs.remove(id, cb), tabId);
}

export async function closeTabs({ tabIds }) {
  if (!Array.isArray(tabIds) || tabIds.length === 0) return;
  await chromeCall((ids, cb) => chrome.tabs.remove(ids, cb), tabIds);
}

export async function createTab({ url, windowId, active }) {
  const opts = { url, active: active !== undefined ? active : true };
  if (typeof windowId === 'number' && windowId >= 0) {
    opts.windowId = windowId;
  }
  const tab = await chromeCall((o, cb) => chrome.tabs.create(o, cb), opts);
  return serializeTab(tab);
}

export async function updateTab({ tabId, pinned, muted, autoDiscardable }) {
  const props = {};
  if (typeof pinned === 'boolean') props.pinned = pinned;
  if (typeof muted === 'boolean') props.muted = muted;
  if (typeof autoDiscardable === 'boolean') props.autoDiscardable = autoDiscardable;
  if (Object.keys(props).length === 0) return;
  await chromeCall((id, p, cb) => chrome.tabs.update(id, p, cb), tabId, props);
}

export async function duplicateTab({ tabId }) {
  let tab = null;
  try {
    tab = await chromeCall((id, cb) => chrome.tabs.duplicate(id, cb), tabId);
  } catch {
    tab = null;
  }
  if (tab && typeof tab.id === 'number') {
    return serializeTab(tab);
  }

  const orig = await chromeCall((id, cb) => chrome.tabs.get(id, cb), tabId);
  if (!orig) {
    throw new Error('Could not find tab to duplicate');
  }

  const createOpts = {
    windowId: orig.windowId,
    index: typeof orig.index === 'number' ? orig.index + 1 : undefined,
    url: orig.pendingUrl || orig.url || undefined,
    pinned: Boolean(orig.pinned),
    active: true,
  };
  const created = await chromeCall((o, cb) => chrome.tabs.create(o, cb), createOpts);
  if (!created) {
    throw new Error('Failed to duplicate tab');
  }

  if (
    typeof orig.groupId === 'number' &&
    orig.groupId >= 0 &&
    typeof created.id === 'number' &&
    chrome.tabs.group
  ) {
    try {
      await chromeCall((o, cb) => chrome.tabs.group(o, cb), { tabIds: [created.id], groupId: orig.groupId });
      const refreshed = await chromeCall((id, cb) => chrome.tabs.get(id, cb), created.id);
      if (refreshed) return serializeTab(refreshed);
    } catch {}
  }

  return serializeTab(created);
}

export async function reloadTab({ tabId, bypassCache }) {
  await chromeCall((id, o, cb) => chrome.tabs.reload(id, o, cb), tabId, {
    bypassCache: Boolean(bypassCache),
  });
}

export async function discardTab({ tabId }) {
  const result = await chromeCall((id, cb) => chrome.tabs.discard(id, cb), tabId);
  return result ? serializeTab(result) : null;
}

export async function moveTab({ tabId, windowId, index }) {
  const props = { index: typeof index === 'number' ? index : -1 };
  if (typeof windowId === 'number' && windowId >= 0) {
    props.windowId = windowId;
  }
  await chromeCall((id, p, cb) => chrome.tabs.move(id, p, cb), tabId, props);
}

export async function setTabTitle({ tabId, title }) {
  // Always persist custom title alias locally in Vicinae; when <all_urls> is granted
  // also update document.title on standard web pages so Chrome's tab strip reflects it.
  const canScript = await hasPermission('<all_urls>');
  if (!canScript) return;

  const tab = await chromeCall((id, cb) => chrome.tabs.get(id, cb), tabId);
  if (!tab.url || !/^https?:\/\//.test(tab.url)) return;

  await chrome.scripting.executeScript({
    target: { tabId },
    args: [title],
    func: (newTitle) => {
      document.title = newTitle;
    },
  });
}

export async function createWindow({ urls, incognito, windowType, focused }) {
  const opts = {
    incognito: Boolean(incognito),
    type: windowType || 'normal',
    focused: focused !== undefined ? Boolean(focused) : true,
  };
  if (Array.isArray(urls) && urls.length > 0) {
    opts.url = urls.length === 1 ? urls[0] : urls;
  }
  const win = await chromeCall((o, cb) => chrome.windows.create(o, cb), opts);
  return serializeWindow(win);
}

export async function focusWindow({ windowId }) {
  await chromeCall((id, p, cb) => chrome.windows.update(id, p, cb), windowId, {
    focused: true,
    drawAttention: false,
  });
}

export async function closeWindow({ windowId }) {
  await chromeCall((id, cb) => chrome.windows.remove(id, cb), windowId);
}

export async function mergeWindows({ targetWindowId }) {
  const tabs = await chromeCall((q, cb) => chrome.tabs.query(q, cb), {});
  const toMove = tabs.filter((t) => t.id !== undefined && t.windowId !== targetWindowId && !t.incognito);
  if (toMove.length === 0) return;

  await chromeCall(
    (ids, p, cb) => chrome.tabs.move(ids, p, cb),
    toMove.map((t) => t.id),
    { windowId: targetWindowId, index: -1 },
  );
  await chromeCall((id, p, cb) => chrome.windows.update(id, p, cb), targetWindowId, { focused: true });
}

export async function groupTabs({ tabIds, groupId, title, color }) {
  if (!chrome.tabs.group) throw new Error('Tab groups are not supported by this browser');
  const opts = { tabIds };
  if (typeof groupId === 'number' && groupId >= 0) {
    opts.groupId = groupId;
  }
  const resultGroupId = await chromeCall((o, cb) => chrome.tabs.group(o, cb), opts);

  const updateProps = {};
  if (typeof title === 'string') updateProps.title = title;
  if (typeof color === 'string' && color.length > 0) updateProps.color = color;
  if (Object.keys(updateProps).length > 0 && chrome.tabGroups?.update) {
    await chromeCall((gid, p, cb) => chrome.tabGroups.update(gid, p, cb), resultGroupId, updateProps);
  }
  return resultGroupId;
}

export async function ungroupTabs({ tabIds }) {
  if (!chrome.tabs.ungroup) throw new Error('Tab groups are not supported by this browser');
  await chromeCall((ids, cb) => chrome.tabs.ungroup(ids, cb), tabIds);
}

export async function updateTabGroup({ groupId, title, color, collapsed }) {
  if (!chrome.tabGroups?.update) throw new Error('Tab groups are not supported by this browser');
  const props = {};
  if (typeof title === 'string') props.title = title;
  if (typeof color === 'string' && color.length > 0) props.color = color;
  if (typeof collapsed === 'boolean') props.collapsed = collapsed;
  if (Object.keys(props).length === 0) return;
  await chromeCall((gid, p, cb) => chrome.tabGroups.update(gid, p, cb), groupId, props);
}

export async function moveTabGroup({ groupId, windowId, index }) {
  if (!chrome.tabGroups?.move) throw new Error('Tab groups are not supported by this browser');
  const props = { index: typeof index === 'number' ? index : -1 };
  if (typeof windowId === 'number' && windowId >= 0) {
    props.windowId = windowId;
  }
  await chromeCall((gid, p, cb) => chrome.tabGroups.move(gid, p, cb), groupId, props);
}

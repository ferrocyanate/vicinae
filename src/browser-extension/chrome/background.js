import {
  chromeCall,
  detectBrowserIdentity,
  getGrantedPermissionsList,
  hasPermission,
  toPermissionObject,
} from './lib/chrome-async.js';
import {
  activateTabOnly,
  closeTab,
  closeTabs,
  closeWindow,
  createTab,
  createWindow,
  discardTab,
  duplicateTab,
  focusTab,
  focusWindow,
  getAllTabGroups,
  getAllTabs,
  getAllWindows,
  groupTabs,
  mergeWindows,
  moveTab,
  moveTabGroup,
  navigateTab,
  reloadTab,
  serializeTab,
  setTabTitle,
  toggleFocusPopup,
  ungroupTabs,
  updateTab,
  updateTabGroup,
} from './lib/tabs-windows.js';
import {
  clearHistory,
  clearHistoryRange,
  createBookmark,
  getBookmarks,
  moveBookmark,
  removeBookmark,
  removeHistoryUrl,
  searchHistory,
  updateBookmark,
} from './lib/bookmarks-history.js';
import {
  addReadingListEntry,
  cancelDownload,
  eraseDownload,
  getRecentlyClosed,
  openDownload,
  pauseDownload,
  queryReadingList,
  removeDownloadFile,
  removeReadingListEntry,
  restoreSession,
  resumeDownload,
  searchDownloads,
  showDownload,
  updateReadingListEntry,
} from './lib/downloads-sessions.js';
import {
  controlMedia,
  executePageSearch,
  focusTabAndSearch,
  getMediaSessions,
  scanPageInputs,
  searchDefault,
} from './lib/media-search.js';
import {
  isGoogleLuckyUrl,
  markLuckyFallbackWindow,
  maybeInterceptLuckyFallbackTab,
  registerLuckyListeners,
  resolveGoogleLucky,
  trackLuckyFallbackTab,
} from './lib/lucky-resolve.js';

const HOST_NAME = 'com.vicinae.vicinae';
const PROTOCOL_VERSION = 3;
const RECONNECT_ALARM_NAME = 'vicinae-reconnect';
const OPTIONAL_PERMISSIONS = [
  'bookmarks',
  'history',
  'downloads',
  'downloads.open',
  'sessions',
  'readingList',
  '<all_urls>',
];

const requestMap = new Map();
let port = null;
let connectionState = 'disconnected'; // disconnected | connecting | connected | error
let manuallyDisconnected = false;
let serial = 0;
let fastRetryTimer = null;
let tabsDebounceTimer = null;
let downloadsDebounceTimer = null;
let mediaDebounceTimer = null;

let bookmarksBound = false;
let downloadsBound = false;
let sessionsBound = false;

const knownTabSlots = new Map(); // tabId -> { windowId, index, url }
const discardingTabs = new Map(); // oldTabId -> { windowId, index, url } | null
const pendingReplacedTabs = new Map(); // addedTabId -> removedTabId

function trackTabSlot(tab) {
  if (tab && typeof tab.id === 'number') {
    knownTabSlots.set(tab.id, { windowId: tab.windowId, index: tab.index, url: tab.url });
  }
}

function consumeReplacementTarget(tab) {
  if (!tab || typeof tab.id !== 'number') return null;

  if (pendingReplacedTabs.has(tab.id)) {
    const oldId = pendingReplacedTabs.get(tab.id);
    pendingReplacedTabs.delete(tab.id);
    discardingTabs.delete(oldId);
    knownTabSlots.delete(oldId);
    return oldId;
  }

  if (tab.discarded && discardingTabs.size > 0) {
    for (const [oldId, slot] of discardingTabs.entries()) {
      if (oldId === tab.id) continue;
      if (slot && slot.windowId === tab.windowId && (slot.index === tab.index || slot.url === tab.url)) {
        discardingTabs.delete(oldId);
        knownTabSlots.delete(oldId);
        return oldId;
      }
    }
  }

  return null;
}

function buildTabUpsertDelta(tab) {
  const serialized = serializeTab(tab);
  const removeTabId = consumeReplacementTarget(tab);
  trackTabSlot(serialized);
  return removeTabId !== null ? { removeTabId, upsert: serialized } : { upsert: serialized };
}

function setConnectionState(state, error = null) {
  connectionState = state;

  if (state === 'connected') {
    chrome.action.setBadgeText({ text: '' }).catch(() => {});
  } else if (state === 'error') {
    chrome.action.setBadgeBackgroundColor({ color: '#ef4444' }).catch(() => {});
    chrome.action.setBadgeText({ text: ' ' }).catch(() => {});
  } else {
    chrome.action.setBadgeBackgroundColor({ color: '#f59e0b' }).catch(() => {});
    chrome.action.setBadgeText({ text: ' ' }).catch(() => {});
  }

  chrome.runtime
    .sendMessage({
      source: 'connection_state',
      state,
      manuallyDisconnected,
      ...(error && { error }),
    })
    .catch(() => {});
}

function sendToNativeHost(message) {
  if (!port) return;
  try {
    port.postMessage(message);
  } catch (err) {
    console.error('postMessage failed:', err);
  }
}

function notifyNative(method, data) {
  sendToNativeHost({ method, data });
}

function requestToNative(method, data, cb) {
  const id = serial++;
  requestMap.set(id, cb);
  sendToNativeHost({ id, method, data });
}

function replyToNative(id, result, error) {
  sendToNativeHost(error === undefined ? { id, result: result ?? null } : { id, error });
}

async function requirePerm(perm, label) {
  if (!(await hasPermission(perm))) {
    throw new Error(`${label} permission not granted`);
  }
}

async function openPermissionPage(permission) {
  const normalized = permission === 'media' ? '<all_urls>' : permission;
  if (!OPTIONAL_PERMISSIONS.includes(normalized)) {
    throw new Error(`Unknown permission: ${permission}`);
  }
  const url = chrome.runtime.getURL(`permissions.html?permission=${encodeURIComponent(normalized)}`);
  const tab = await chromeCall((o, cb) => chrome.tabs.create(o, cb), { url });
  if (typeof tab.windowId === 'number') {
    await chromeCall((id, p, cb) => chrome.windows.update(id, p, cb), tab.windowId, { focused: true });
  }
}

const REQUEST_HANDLERS = {
  'browser/focus-tab': (d) => focusTab(d),
  'browser/activate-tab-only': (d) => activateTabOnly(d),
  'browser/navigate-tab': (d) => {
    if (isGoogleLuckyUrl(d.url)) trackLuckyFallbackTab(d.tabId);
    return navigateTab(d);
  },
  'browser/toggle-focus-popup': (d) => toggleFocusPopup(d),
  'browser/close-tab': (d) => closeTab(d),
  'browser/close-tabs': (d) => closeTabs(d),
  'browser/create-tab': async (d) => {
    const lucky = isGoogleLuckyUrl(d.url);
    if (lucky) markLuckyFallbackWindow();
    const tab = await createTab(d);
    if (lucky && tab?.id !== undefined) trackLuckyFallbackTab(tab.id);
    return tab;
  },
  'browser/update-tab': (d) => updateTab(d),
  'browser/duplicate-tab': async (d) => {
    const duplicated = await duplicateTab(d);
    if (port && connectionState === 'connected' && duplicated) {
      trackTabSlot(duplicated);
      notifyNative('browser/tab-delta', { upsert: duplicated });
      scheduleTabsSnapshot(50);
    }
    return duplicated;
  },
  'browser/reload-tab': (d) => reloadTab(d),
  'browser/discard-tab': async (d) => {
    discardingTabs.set(d.tabId, knownTabSlots.get(d.tabId) ?? null);
    try {
      const replaced = await discardTab(d);
      if (port && connectionState === 'connected') {
        if (replaced && replaced.id !== d.tabId) {
          pendingReplacedTabs.delete(replaced.id);
          knownTabSlots.delete(d.tabId);
          trackTabSlot(replaced);
          notifyNative('browser/tab-delta', { removeTabId: d.tabId, upsert: replaced });
        } else if (replaced) {
          trackTabSlot(replaced);
          notifyNative('browser/tab-delta', { upsert: replaced });
        }
        scheduleTabsSnapshot(80);
      }
    } finally {
      discardingTabs.delete(d.tabId);
    }
  },
  'browser/move-tab': (d) => moveTab(d),
  'browser/set-tab-title': (d) => setTabTitle(d),

  'browser/create-window': (d) => {
    if (Array.isArray(d.urls) && d.urls.some(isGoogleLuckyUrl)) markLuckyFallbackWindow();
    return createWindow(d);
  },
  'browser/focus-window': (d) => focusWindow(d),
  'browser/close-window': (d) => closeWindow(d),
  'browser/merge-windows': (d) => mergeWindows(d),

  'browser/get-tab-groups': () => getAllTabGroups(),
  'browser/group-tabs': async (d) => {
    const res = await groupTabs(d);
    scheduleTabGroupsSnapshot();
    scheduleTabsSnapshot(20);
    return res;
  },
  'browser/ungroup-tabs': async (d) => {
    await ungroupTabs(d);
    scheduleTabGroupsSnapshot();
    scheduleTabsSnapshot(20);
  },
  'browser/update-tab-group': async (d) => {
    await updateTabGroup(d);
    scheduleTabGroupsSnapshot();
    scheduleTabsSnapshot(20);
  },
  'browser/move-tab-group': async (d) => {
    await moveTabGroup(d);
    scheduleTabGroupsSnapshot();
    scheduleTabsSnapshot(20);
  },

  'browser/get-bookmarks': async () => {
    await requirePerm('bookmarks', 'Bookmarks');
    return getBookmarks();
  },
  'browser/create-bookmark': async (d) => {
    await requirePerm('bookmarks', 'Bookmarks');
    return createBookmark(d);
  },
  'browser/update-bookmark': async (d) => {
    await requirePerm('bookmarks', 'Bookmarks');
    return updateBookmark(d);
  },
  'browser/move-bookmark': async (d) => {
    await requirePerm('bookmarks', 'Bookmarks');
    return moveBookmark(d);
  },
  'browser/remove-bookmark': async (d) => {
    await requirePerm('bookmarks', 'Bookmarks');
    return removeBookmark(d);
  },

  'browser/search-history': async (d) => {
    await requirePerm('history', 'History');
    return searchHistory(d);
  },
  'browser/remove-history-url': async (d) => {
    await requirePerm('history', 'History');
    return removeHistoryUrl(d);
  },
  'browser/clear-history': async () => {
    await requirePerm('history', 'History');
    return clearHistory();
  },
  'browser/clear-history-range': async (d) => {
    await requirePerm('history', 'History');
    return clearHistoryRange(d);
  },

  'browser/search-downloads': async (d) => {
    await requirePerm('downloads', 'Downloads');
    return searchDownloads(d);
  },
  'browser/pause-download': async (d) => {
    await requirePerm('downloads', 'Downloads');
    return pauseDownload(d);
  },
  'browser/resume-download': async (d) => {
    await requirePerm('downloads', 'Downloads');
    return resumeDownload(d);
  },
  'browser/cancel-download': async (d) => {
    await requirePerm('downloads', 'Downloads');
    return cancelDownload(d);
  },
  'browser/erase-download': async (d) => {
    await requirePerm('downloads', 'Downloads');
    return eraseDownload(d);
  },
  'browser/remove-download-file': async (d) => {
    await requirePerm('downloads', 'Downloads');
    return removeDownloadFile(d);
  },
  'browser/open-download': async (d) => {
    await requirePerm('downloads.open', 'Downloads open');
    return openDownload(d);
  },
  'browser/show-download': async (d) => {
    await requirePerm('downloads', 'Downloads');
    return showDownload(d);
  },

  'browser/get-recently-closed': async (d) => {
    await requirePerm('sessions', 'Recently closed sessions');
    return getRecentlyClosed(d);
  },
  'browser/restore-session': async (d) => {
    await requirePerm('sessions', 'Recently closed sessions');
    return restoreSession(d);
  },

  'browser/query-reading-list': async () => {
    await requirePerm('readingList', 'Reading list');
    return queryReadingList();
  },
  'browser/add-reading-list': async (d) => {
    await requirePerm('readingList', 'Reading list');
    return addReadingListEntry(d);
  },
  'browser/update-reading-list': async (d) => {
    await requirePerm('readingList', 'Reading list');
    return updateReadingListEntry(d);
  },
  'browser/remove-reading-list': async (d) => {
    await requirePerm('readingList', 'Reading list');
    return removeReadingListEntry(d);
  },

  'browser/get-media-sessions': () => getMediaSessions(),
  'browser/control-media': (d) => controlMedia(d),
  'browser/focus-tab-search': (d) => focusTabAndSearch(d),
  'browser/scan-page-inputs': (d) => scanPageInputs(d),
  'browser/execute-page-search': (d) => executePageSearch(d),
  'browser/search-default': (d) => searchDefault(d),
  'browser/resolve-lucky': (d) => resolveGoogleLucky(d.url),
  'browser/request-permission': ({ permission }) => openPermissionPage(permission),
};

function processNativeMessage(message) {
  if (message.method) {
    if (message.id === undefined) return;
    const handler = REQUEST_HANDLERS[message.method];
    if (!handler) {
      replyToNative(message.id, undefined, `Unknown method ${message.method}`);
      return;
    }
    Promise.resolve()
      .then(() => handler(message.data ?? {}))
      .then(
        (result) => replyToNative(message.id, result),
        (err) => replyToNative(message.id, undefined, err?.message ?? String(err)),
      );
    return;
  }

  const cb = requestMap.get(message.id);
  if (!cb) return;
  requestMap.delete(message.id);
  cb(message.result, message.error);
}

async function syncAllSnapshots() {
  if (!port || connectionState !== 'connected') return;
  try {
    const [tabs, windows, groups] = await Promise.all([getAllTabs(), getAllWindows(), getAllTabGroups()]);
    knownTabSlots.clear();
    for (const t of tabs) trackTabSlot(t);
    notifyNative('browser/tabs-changed', tabs);
    notifyNative('browser/windows-changed', windows);
    notifyNative('browser/tab-groups-changed', groups);

    if (await hasPermission('downloads')) {
      const downloads = await searchDownloads({ limit: 150 });
      notifyNative('browser/downloads-changed', downloads);
    }

    const media = await getMediaSessions();
    notifyNative('browser/media-changed', media);
  } catch (err) {
    console.error('Initial snapshot sync failed:', err);
  }
}

function scheduleTabsSnapshot(delayMs = 50) {
  clearTimeout(tabsDebounceTimer);
  tabsDebounceTimer = setTimeout(async () => {
    if (!port || connectionState !== 'connected') return;
    try {
      const tabs = await getAllTabs();
      knownTabSlots.clear();
      for (const t of tabs) trackTabSlot(t);
      notifyNative('browser/tabs-changed', tabs);
    } catch {}
  }, delayMs);
}

function scheduleWindowsSnapshot() {
  if (!port || connectionState !== 'connected') return;
  getAllWindows()
    .then((windows) => notifyNative('browser/windows-changed', windows))
    .catch(() => {});
}

function scheduleTabGroupsSnapshot() {
  if (!port || connectionState !== 'connected') return;
  getAllTabGroups()
    .then((groups) => notifyNative('browser/tab-groups-changed', groups))
    .catch(() => {});
}

function scheduleDownloadsSnapshot(delayMs = 250) {
  clearTimeout(downloadsDebounceTimer);
  downloadsDebounceTimer = setTimeout(async () => {
    if (!port || connectionState !== 'connected') return;
    if (!(await hasPermission('downloads'))) return;
    try {
      const downloads = await searchDownloads({ limit: 150 });
      notifyNative('browser/downloads-changed', downloads);
    } catch {}
  }, delayMs);
}

function scheduleMediaSnapshot(delayMs = 300) {
  clearTimeout(mediaDebounceTimer);
  mediaDebounceTimer = setTimeout(async () => {
    if (!port || connectionState !== 'connected') return;
    try {
      const media = await getMediaSessions();
      notifyNative('browser/media-changed', media);
    } catch {}
  }, delayMs);
}

function scheduleReconnectAlarm() {
  try {
    chrome.alarms.create(RECONNECT_ALARM_NAME, { delayInMinutes: 0.5, periodInMinutes: 0.5 });
  } catch {
    chrome.alarms.create(RECONNECT_ALARM_NAME, { periodInMinutes: 1 });
  }
}

function connectToNativeHost() {
  if (port || manuallyDisconnected) return;
  clearTimeout(fastRetryTimer);
  setConnectionState('connecting');

  try {
    port = chrome.runtime.connectNative(HOST_NAME);
    requestMap.clear();
    serial = 0;

    Promise.all([detectBrowserIdentity(), getGrantedPermissionsList()]).then(
      ([identity, permissions]) => {
        if (!port) return;
        requestToNative(
          'browser/init',
          {
            id: identity.id,
            name: identity.name,
            engine: 'chromium',
            version: identity.version || chrome.runtime.getManifest().version,
            permissions,
            optionalPermissions: OPTIONAL_PERMISSIONS,
            protocolVersion: PROTOCOL_VERSION,
          },
          (_res, error) => {
            if (!error) {
              chrome.alarms.clear(RECONNECT_ALARM_NAME).catch(() => {});
              setConnectionState('connected');
              syncAllSnapshots();
            } else {
              setConnectionState('error', error);
            }
          },
        );
      },
    );

    port.onMessage.addListener(processNativeMessage);

    port.onDisconnect.addListener(() => {
      const err = chrome.runtime.lastError;
      port = null;
      requestMap.clear();

      if (err) {
        setConnectionState('error', err.message);
      } else {
        setConnectionState('disconnected');
      }

      if (!manuallyDisconnected) {
        fastRetryTimer = setTimeout(() => connectToNativeHost(), 300);
        scheduleReconnectAlarm();
      }
    });
  } catch (err) {
    port = null;
    setConnectionState('error', err?.message || String(err));
    if (!manuallyDisconnected) {
      scheduleReconnectAlarm();
    }
  }
}

function wakeAndReconnectIfNeeded() {
  if (manuallyDisconnected) return;
  if (!port || connectionState === 'disconnected' || connectionState === 'error') {
    connectToNativeHost();
  }
}

function bindOptionalApiListeners() {
  if (!bookmarksBound && chrome.bookmarks) {
    bookmarksBound = true;
    const pushBookmarksDirty = () => {
      if (port && connectionState === 'connected') notifyNative('browser/bookmarks-changed', {});
    };
    chrome.bookmarks.onCreated.addListener(pushBookmarksDirty);
    chrome.bookmarks.onRemoved.addListener(pushBookmarksDirty);
    chrome.bookmarks.onChanged.addListener(pushBookmarksDirty);
    chrome.bookmarks.onMoved.addListener(pushBookmarksDirty);
  }

  if (!downloadsBound && chrome.downloads) {
    downloadsBound = true;
    chrome.downloads.onCreated.addListener(() => scheduleDownloadsSnapshot(100));
    chrome.downloads.onChanged.addListener((delta) => {
      // Final state transitions (complete/interrupted/exists) push fast; byte ticks throttle
      const delay = delta.state || delta.paused || delta.exists ? 50 : 300;
      scheduleDownloadsSnapshot(delay);
    });
    chrome.downloads.onErased.addListener(() => scheduleDownloadsSnapshot(50));
  }

  if (!sessionsBound && chrome.sessions?.onChanged) {
    sessionsBound = true;
    chrome.sessions.onChanged.addListener(() => {
      if (port && connectionState === 'connected') notifyNative('browser/sessions-changed', {});
    });
  }
}

// Top-level synchronous MV3 event registration

chrome.alarms.onAlarm.addListener((alarm) => {
  if (alarm.name === RECONNECT_ALARM_NAME) {
    wakeAndReconnectIfNeeded();
  }
});

chrome.tabs.onCreated.addListener((tab) => {
  wakeAndReconnectIfNeeded();
  if (port && connectionState === 'connected' && tab.id !== undefined) {
    notifyNative('browser/tab-delta', buildTabUpsertDelta(tab));
    if (typeof tab.groupId === 'number' && tab.groupId >= 0) {
      scheduleTabGroupsSnapshot();
      scheduleTabsSnapshot(30);
    }
  }
});

chrome.tabs.onUpdated.addListener((tabId, changeInfo, tab) => {
  if (changeInfo.url) {
    maybeInterceptLuckyFallbackTab(tabId, changeInfo.url);
  }
  if (port && connectionState === 'connected' && tab.id !== undefined) {
    notifyNative('browser/tab-delta', buildTabUpsertDelta(tab));
    if (changeInfo.audible !== undefined || changeInfo.mutedInfo !== undefined) {
      scheduleMediaSnapshot(250);
    }
    if (changeInfo.groupId !== undefined) {
      scheduleTabGroupsSnapshot();
      scheduleTabsSnapshot(30);
    }
  }
});

chrome.tabs.onRemoved.addListener((tabId) => {
  knownTabSlots.delete(tabId);
  discardingTabs.delete(tabId);
  if (port && connectionState === 'connected') {
    notifyNative('browser/tab-delta', { removeTabId: tabId });
    scheduleMediaSnapshot(200);
  }
});

chrome.tabs.onReplaced.addListener(async (addedTabId, removedTabId) => {
  knownTabSlots.delete(removedTabId);
  pendingReplacedTabs.set(addedTabId, removedTabId);
  if (port && connectionState === 'connected') {
    try {
      const tab = await chromeCall((id, cb) => chrome.tabs.get(id, cb), addedTabId);
      if (pendingReplacedTabs.get(addedTabId) === removedTabId) {
        pendingReplacedTabs.delete(addedTabId);
        const serialized = serializeTab(tab);
        trackTabSlot(serialized);
        notifyNative('browser/tab-delta', { removeTabId: removedTabId, upsert: serialized });
      }
    } catch {
      if (pendingReplacedTabs.get(addedTabId) === removedTabId) {
        pendingReplacedTabs.delete(addedTabId);
        notifyNative('browser/tab-delta', { removeTabId: removedTabId });
        scheduleTabsSnapshot(50);
      }
    }
  }
});

chrome.tabs.onActivated.addListener(({ tabId, windowId }) => {
  wakeAndReconnectIfNeeded();
  if (port && connectionState === 'connected') {
    notifyNative('browser/tab-delta', { activateTabId: tabId, activateWindowId: windowId });
    scheduleWindowsSnapshot();
  }
});

chrome.tabs.onMoved.addListener(() => scheduleTabsSnapshot());
chrome.tabs.onAttached.addListener(() => scheduleTabsSnapshot());
chrome.tabs.onDetached.addListener(() => scheduleTabsSnapshot());

chrome.windows.onCreated.addListener(() => {
  wakeAndReconnectIfNeeded();
  scheduleWindowsSnapshot();
});
chrome.windows.onRemoved.addListener(() => scheduleWindowsSnapshot());
chrome.windows.onFocusChanged.addListener(() => {
  wakeAndReconnectIfNeeded();
  scheduleWindowsSnapshot();
});

if (chrome.tabGroups) {
  const onTabGroupsChanged = () => {
    scheduleTabGroupsSnapshot();
    scheduleTabsSnapshot(30);
  };
  chrome.tabGroups.onCreated.addListener(onTabGroupsChanged);
  chrome.tabGroups.onUpdated.addListener(onTabGroupsChanged);
  chrome.tabGroups.onRemoved.addListener(onTabGroupsChanged);
  chrome.tabGroups.onMoved.addListener(onTabGroupsChanged);
}

chrome.permissions.onAdded.addListener(async () => {
  bindOptionalApiListeners();
  if (port && connectionState === 'connected') {
    const permissions = await getGrantedPermissionsList();
    notifyNative('browser/permissions-changed', permissions);
    syncAllSnapshots();
  }
});

chrome.permissions.onRemoved.addListener(async () => {
  if (port && connectionState === 'connected') {
    const permissions = await getGrantedPermissionsList();
    notifyNative('browser/permissions-changed', permissions);
  }
});

chrome.runtime.onMessage.addListener((message, _sender, sendResponse) => {
  if (message.type === 'get_connection_state') {
    sendResponse({ state: connectionState, manuallyDisconnected });
  } else if (message.type === 'retry_connection') {
    manuallyDisconnected = false;
    if (port) {
      try {
        port.disconnect();
      } catch {}
      port = null;
    }
    connectToNativeHost();
    sendResponse({ ok: true });
  } else if (message.type === 'disconnect_connection') {
    manuallyDisconnected = true;
    clearTimeout(fastRetryTimer);
    chrome.alarms.clear(RECONNECT_ALARM_NAME).catch(() => {});
    if (port) {
      port.disconnect();
      port = null;
    }
    setConnectionState('disconnected');
    sendResponse({ ok: true });
  } else if (message.type === 'profile_label_changed') {
    // Re-register with updated friendly profile name
    if (port) {
      try {
        port.disconnect();
      } catch {}
      port = null;
    }
    if (!manuallyDisconnected) connectToNativeHost();
    sendResponse({ ok: true });
  }
  return true;
});

registerLuckyListeners();
bindOptionalApiListeners();
setConnectionState('disconnected');
connectToNativeHost();

#include "ipc/browser-peer.hpp"
#include "ipc/ipc-command-server.hpp"

AbstractBrowserPeer::Future<void> IpcBrowserPeer::focusTab(int tabId) {
  return m_ipc.callbrowserFocusTab(tabId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::activateTabOnly(int tabId) {
  return m_ipc.callbrowserActivateTabOnly(tabId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::navigateTab(int tabId, const std::string &url,
                                                              std::optional<bool> focus) {
  return m_ipc.callbrowserNavigateTab(tabId, url, focus, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<std::string> IpcBrowserPeer::toggleFocusPopup(int tabId) {
  return m_ipc.callbrowserToggleFocusPopup(tabId, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::closeTab(int tabId) {
  return m_ipc.callbrowserCloseTab(tabId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::closeTabs(const std::vector<int> &tabIds) {
  return m_ipc.callbrowserCloseTabs(tabIds);
}

AbstractBrowserPeer::Future<ipc_gen::BrowserTabInfo>
IpcBrowserPeer::createTab(const std::string &url, std::optional<int> windowId, std::optional<bool> active) {
  return m_ipc.callbrowserCreateTab(url, windowId, active, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::updateTab(int tabId, std::optional<bool> pinned,
                                                            std::optional<bool> muted,
                                                            std::optional<bool> autoDiscardable) {
  return m_ipc.callbrowserUpdateTab(tabId, pinned, muted, autoDiscardable);
}

AbstractBrowserPeer::Future<ipc_gen::BrowserTabInfo> IpcBrowserPeer::duplicateTab(int tabId) {
  return m_ipc.callbrowserDuplicateTab(tabId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::reloadTab(int tabId, bool bypassCache) {
  return m_ipc.callbrowserReloadTab(tabId, bypassCache);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::discardTab(int tabId) {
  return m_ipc.callbrowserDiscardTab(tabId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::moveTab(int tabId, std::optional<int> windowId, int index) {
  return m_ipc.callbrowserMoveTab(tabId, windowId, index);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::setTabTitle(int tabId, const std::string &title) {
  return m_ipc.callbrowserSetTabTitle(tabId, title);
}

AbstractBrowserPeer::Future<ipc_gen::BrowserWindowInfo>
IpcBrowserPeer::createWindow(const std::vector<std::string> &urls, bool incognito,
                             const std::string &windowType, bool focused) {
  return m_ipc.callbrowserCreateWindow(urls, incognito, windowType, focused, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::focusWindow(int windowId) {
  return m_ipc.callbrowserFocusWindow(windowId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::closeWindow(int windowId) {
  return m_ipc.callbrowserCloseWindow(windowId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::mergeWindows(int targetWindowId) {
  return m_ipc.callbrowserMergeWindows(targetWindowId, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<std::vector<ipc_gen::BrowserTabGroupInfo>> IpcBrowserPeer::tabGroups() {
  return m_ipc.callbrowserGetTabGroups(FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<int> IpcBrowserPeer::groupTabs(const std::vector<int> &tabIds,
                                                           std::optional<int> groupId,
                                                           const std::optional<std::string> &title,
                                                           const std::optional<std::string> &color) {
  return m_ipc.callbrowserGroupTabs(tabIds, groupId, title, color);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::ungroupTabs(const std::vector<int> &tabIds) {
  return m_ipc.callbrowserUngroupTabs(tabIds);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::updateTabGroup(int groupId,
                                                                 const std::optional<std::string> &title,
                                                                 const std::optional<std::string> &color,
                                                                 std::optional<bool> collapsed) {
  return m_ipc.callbrowserUpdateTabGroup(groupId, title, color, collapsed);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::moveTabGroup(int groupId, std::optional<int> windowId,
                                                               int index) {
  return m_ipc.callbrowserMoveTabGroup(groupId, windowId, index);
}

AbstractBrowserPeer::Future<std::vector<ipc_gen::BrowserBookmarkInfo>> IpcBrowserPeer::bookmarks() {
  return m_ipc.callbrowserGetBookmarks(FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<ipc_gen::BrowserBookmarkInfo>
IpcBrowserPeer::createBookmark(const std::optional<std::string> &parentId, const std::string &title,
                               const std::optional<std::string> &url) {
  return m_ipc.callbrowserCreateBookmark(parentId, title, url);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::updateBookmark(const std::string &id,
                                                                 const std::string &title,
                                                                 const std::optional<std::string> &url) {
  return m_ipc.callbrowserUpdateBookmark(id, title, url);
}

AbstractBrowserPeer::Future<void>
IpcBrowserPeer::moveBookmark(const std::string &id, const std::string &parentId, std::optional<int> index) {
  return m_ipc.callbrowserMoveBookmark(id, parentId, index);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::removeBookmark(const std::string &bookmarkId) {
  return m_ipc.callbrowserRemoveBookmark(bookmarkId);
}

AbstractBrowserPeer::Future<std::vector<ipc_gen::BrowserHistoryItemInfo>>
IpcBrowserPeer::searchHistory(const std::string &query, int maxResults) {
  return m_ipc.callbrowserSearchHistory(query, maxResults, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::removeHistoryUrl(const std::string &url) {
  return m_ipc.callbrowserRemoveHistoryUrl(url);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::clearHistory() {
  return m_ipc.callbrowserClearHistory(CLEAR_HISTORY_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::clearHistoryRange(double startTime, double endTime) {
  return m_ipc.callbrowserClearHistoryRange(startTime, endTime, CLEAR_HISTORY_TIMEOUT);
}

AbstractBrowserPeer::Future<std::vector<ipc_gen::BrowserDownloadInfo>>
IpcBrowserPeer::searchDownloads(const std::string &query, int limit) {
  return m_ipc.callbrowserSearchDownloads(query, limit, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::pauseDownload(int downloadId) {
  return m_ipc.callbrowserPauseDownload(downloadId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::resumeDownload(int downloadId) {
  return m_ipc.callbrowserResumeDownload(downloadId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::cancelDownload(int downloadId) {
  return m_ipc.callbrowserCancelDownload(downloadId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::eraseDownload(int downloadId) {
  return m_ipc.callbrowserEraseDownload(downloadId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::removeDownloadFile(int downloadId) {
  return m_ipc.callbrowserRemoveDownloadFile(downloadId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::openDownload(int downloadId) {
  return m_ipc.callbrowserOpenDownload(downloadId);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::showDownload(int downloadId) {
  return m_ipc.callbrowserShowDownload(downloadId);
}

AbstractBrowserPeer::Future<std::vector<ipc_gen::BrowserSessionEntryInfo>>
IpcBrowserPeer::getRecentlyClosed(int maxResults) {
  return m_ipc.callbrowserGetRecentlyClosed(maxResults, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::restoreSession(const std::string &sessionId) {
  return m_ipc.callbrowserRestoreSession(sessionId, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<std::vector<ipc_gen::BrowserReadingListItemInfo>>
IpcBrowserPeer::queryReadingList() {
  return m_ipc.callbrowserQueryReadingList(FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::addReadingListEntry(const std::string &url,
                                                                      const std::string &title) {
  return m_ipc.callbrowserAddReadingListEntry(url, title);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::updateReadingListEntry(const std::string &url,
                                                                         bool hasBeenRead) {
  return m_ipc.callbrowserUpdateReadingListEntry(url, hasBeenRead);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::removeReadingListEntry(const std::string &url) {
  return m_ipc.callbrowserRemoveReadingListEntry(url);
}

AbstractBrowserPeer::Future<std::vector<ipc_gen::BrowserMediaItemInfo>> IpcBrowserPeer::getMediaSessions() {
  return m_ipc.callbrowserGetMediaSessions(FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<std::vector<ipc_gen::BrowserMediaItemInfo>>
IpcBrowserPeer::controlMedia(int tabId, const std::string &action, std::optional<double> value) {
  return m_ipc.callbrowserControlMedia(tabId, action, value, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::focusTabAndSearch(int tabId, const std::string &query,
                                                                    bool submit) {
  return m_ipc.callbrowserFocusTabAndSearch(tabId, query, submit);
}

AbstractBrowserPeer::Future<std::vector<ipc_gen::BrowserPageInputInfo>>
IpcBrowserPeer::scanPageInputs(int tabId) {
  return m_ipc.callbrowserScanPageInputs(tabId, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::executePageSearch(int tabId, const std::string &inputId,
                                                                    const std::string &query, bool submit) {
  return m_ipc.callbrowserExecutePageSearch(tabId, inputId, query, submit);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::searchDefault(const std::string &query,
                                                                const std::string &disposition) {
  return m_ipc.callbrowserSearchDefault(query, disposition);
}

AbstractBrowserPeer::Future<ipc_gen::BrowserLuckyResult>
IpcBrowserPeer::resolveLucky(const std::string &url) {
  return m_ipc.callbrowserResolveLucky(url, FETCH_TIMEOUT);
}

AbstractBrowserPeer::Future<void> IpcBrowserPeer::requestPermission(const std::string &permission) {
  return m_ipc.callbrowserRequestPermission(permission);
}

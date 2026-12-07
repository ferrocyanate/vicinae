#pragma once
#include "services/browser-extension-service.hpp"
#include <chrono>

class IpcService;

/**
 * Browser peer backed by a Figura IpcService connection.
 */
class IpcBrowserPeer : public AbstractBrowserPeer {
public:
  explicit IpcBrowserPeer(IpcService &ipc) : m_ipc(ipc) {}

  Future<void> focusTab(int tabId) override;
  Future<void> activateTabOnly(int tabId) override;
  Future<void> navigateTab(int tabId, const std::string &url, std::optional<bool> focus) override;
  Future<std::string> toggleFocusPopup(int tabId) override;
  Future<void> closeTab(int tabId) override;
  Future<void> closeTabs(const std::vector<int> &tabIds) override;
  Future<ipc_gen::BrowserTabInfo> createTab(const std::string &url, std::optional<int> windowId,
                                            std::optional<bool> active) override;
  Future<void> updateTab(int tabId, std::optional<bool> pinned, std::optional<bool> muted,
                         std::optional<bool> autoDiscardable) override;
  Future<ipc_gen::BrowserTabInfo> duplicateTab(int tabId) override;
  Future<void> reloadTab(int tabId, bool bypassCache) override;
  Future<void> discardTab(int tabId) override;
  Future<void> moveTab(int tabId, std::optional<int> windowId, int index) override;
  Future<void> setTabTitle(int tabId, const std::string &title) override;

  Future<ipc_gen::BrowserWindowInfo> createWindow(const std::vector<std::string> &urls, bool incognito,
                                                  const std::string &windowType, bool focused) override;
  Future<void> focusWindow(int windowId) override;
  Future<void> closeWindow(int windowId) override;
  Future<void> mergeWindows(int targetWindowId) override;

  Future<std::vector<ipc_gen::BrowserTabGroupInfo>> tabGroups() override;
  Future<int> groupTabs(const std::vector<int> &tabIds, std::optional<int> groupId,
                        const std::optional<std::string> &title,
                        const std::optional<std::string> &color) override;
  Future<void> ungroupTabs(const std::vector<int> &tabIds) override;
  Future<void> updateTabGroup(int groupId, const std::optional<std::string> &title,
                              const std::optional<std::string> &color,
                              std::optional<bool> collapsed) override;
  Future<void> moveTabGroup(int groupId, std::optional<int> windowId, int index) override;

  Future<std::vector<ipc_gen::BrowserBookmarkInfo>> bookmarks() override;
  Future<ipc_gen::BrowserBookmarkInfo> createBookmark(const std::optional<std::string> &parentId,
                                                      const std::string &title,
                                                      const std::optional<std::string> &url) override;
  Future<void> updateBookmark(const std::string &id, const std::string &title,
                              const std::optional<std::string> &url) override;
  Future<void> moveBookmark(const std::string &id, const std::string &parentId,
                            std::optional<int> index) override;
  Future<void> removeBookmark(const std::string &bookmarkId) override;

  Future<std::vector<ipc_gen::BrowserHistoryItemInfo>> searchHistory(const std::string &query,
                                                                     int maxResults) override;
  Future<void> removeHistoryUrl(const std::string &url) override;
  Future<void> clearHistory() override;
  Future<void> clearHistoryRange(double startTime, double endTime) override;

  Future<std::vector<ipc_gen::BrowserDownloadInfo>> searchDownloads(const std::string &query,
                                                                    int limit) override;
  Future<void> pauseDownload(int downloadId) override;
  Future<void> resumeDownload(int downloadId) override;
  Future<void> cancelDownload(int downloadId) override;
  Future<void> eraseDownload(int downloadId) override;
  Future<void> removeDownloadFile(int downloadId) override;
  Future<void> openDownload(int downloadId) override;
  Future<void> showDownload(int downloadId) override;

  Future<std::vector<ipc_gen::BrowserSessionEntryInfo>> getRecentlyClosed(int maxResults) override;
  Future<void> restoreSession(const std::string &sessionId) override;

  Future<std::vector<ipc_gen::BrowserReadingListItemInfo>> queryReadingList() override;
  Future<void> addReadingListEntry(const std::string &url, const std::string &title) override;
  Future<void> updateReadingListEntry(const std::string &url, bool hasBeenRead) override;
  Future<void> removeReadingListEntry(const std::string &url) override;

  Future<std::vector<ipc_gen::BrowserMediaItemInfo>> getMediaSessions() override;
  Future<std::vector<ipc_gen::BrowserMediaItemInfo>> controlMedia(int tabId, const std::string &action,
                                                                  std::optional<double> value) override;

  Future<void> focusTabAndSearch(int tabId, const std::string &query, bool submit) override;
  Future<std::vector<ipc_gen::BrowserPageInputInfo>> scanPageInputs(int tabId) override;
  Future<void> executePageSearch(int tabId, const std::string &inputId, const std::string &query,
                                 bool submit) override;
  Future<void> searchDefault(const std::string &query, const std::string &disposition) override;
  Future<ipc_gen::BrowserLuckyResult> resolveLucky(const std::string &url) override;

  Future<void> requestPermission(const std::string &permission) override;

private:
  // Queries over large collections can exceed Figura's default 1s call timeout
  static constexpr std::chrono::milliseconds FETCH_TIMEOUT{10'000};
  static constexpr std::chrono::milliseconds CLEAR_HISTORY_TIMEOUT{30'000};

  IpcService &m_ipc;
};

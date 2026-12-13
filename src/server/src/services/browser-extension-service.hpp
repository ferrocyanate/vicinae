#pragma once
#include <QDebug>
#include <QFileInfo>
#include <QObject>
#include <QTimer>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "generated/ipc-server.hpp"
#include "services/browser-extension/browser-preferences.hpp"
#include "services/browser-extension/local-state-store.hpp"
#include "ui/image/url.hpp"

class WindowManager;

/**
 * Connection to a single browser extension, through which the browser is asked to do things.
 */
class AbstractBrowserPeer {
public:
  template <typename T> using Future = ipc_gen::Result<T>::Future;

  virtual ~AbstractBrowserPeer() = default;

  virtual Future<void> focusTab(int tabId) = 0;
  virtual Future<void> activateTabOnly(int tabId) = 0;
  virtual Future<void> navigateTab(int tabId, const std::string &url,
                                   std::optional<bool> focus = std::nullopt) = 0;
  virtual Future<std::string> toggleFocusPopup(int tabId) = 0;
  virtual Future<void> closeTab(int tabId) = 0;
  virtual Future<void> closeTabs(const std::vector<int> &tabIds) = 0;
  virtual Future<ipc_gen::BrowserTabInfo> createTab(const std::string &url,
                                                    std::optional<int> windowId = std::nullopt,
                                                    std::optional<bool> active = std::nullopt) = 0;
  virtual Future<void> updateTab(int tabId, std::optional<bool> pinned, std::optional<bool> muted,
                                 std::optional<bool> autoDiscardable) = 0;
  virtual Future<ipc_gen::BrowserTabInfo> duplicateTab(int tabId) = 0;
  virtual Future<void> reloadTab(int tabId, bool bypassCache) = 0;
  virtual Future<void> discardTab(int tabId) = 0;
  virtual Future<void> moveTab(int tabId, std::optional<int> windowId, int index) = 0;
  virtual Future<void> setTabTitle(int tabId, const std::string &title) = 0;

  virtual Future<ipc_gen::BrowserWindowInfo> createWindow(const std::vector<std::string> &urls,
                                                          bool incognito, const std::string &windowType,
                                                          bool focused) = 0;
  virtual Future<void> focusWindow(int windowId) = 0;
  virtual Future<void> closeWindow(int windowId) = 0;
  virtual Future<void> mergeWindows(int targetWindowId) = 0;

  virtual Future<std::vector<ipc_gen::BrowserTabGroupInfo>> tabGroups() = 0;
  virtual Future<int> groupTabs(const std::vector<int> &tabIds, std::optional<int> groupId,
                                const std::optional<std::string> &title,
                                const std::optional<std::string> &color) = 0;
  virtual Future<void> ungroupTabs(const std::vector<int> &tabIds) = 0;
  virtual Future<void> updateTabGroup(int groupId, const std::optional<std::string> &title,
                                      const std::optional<std::string> &color,
                                      std::optional<bool> collapsed) = 0;
  virtual Future<void> moveTabGroup(int groupId, std::optional<int> windowId, int index) = 0;

  virtual Future<std::vector<ipc_gen::BrowserBookmarkInfo>> bookmarks() = 0;
  virtual Future<ipc_gen::BrowserBookmarkInfo> createBookmark(const std::optional<std::string> &parentId,
                                                              const std::string &title,
                                                              const std::optional<std::string> &url) = 0;
  virtual Future<void> updateBookmark(const std::string &id, const std::string &title,
                                      const std::optional<std::string> &url) = 0;
  virtual Future<void> moveBookmark(const std::string &id, const std::string &parentId,
                                    std::optional<int> index) = 0;
  virtual Future<void> removeBookmark(const std::string &bookmarkId) = 0;

  virtual Future<std::vector<ipc_gen::BrowserHistoryItemInfo>> searchHistory(const std::string &query,
                                                                             int maxResults) = 0;
  virtual Future<void> removeHistoryUrl(const std::string &url) = 0;
  virtual Future<void> clearHistory() = 0;
  virtual Future<void> clearHistoryRange(double startTime, double endTime) = 0;

  virtual Future<std::vector<ipc_gen::BrowserDownloadInfo>> searchDownloads(const std::string &query,
                                                                            int limit) = 0;
  virtual Future<void> pauseDownload(int downloadId) = 0;
  virtual Future<void> resumeDownload(int downloadId) = 0;
  virtual Future<void> cancelDownload(int downloadId) = 0;
  virtual Future<void> eraseDownload(int downloadId) = 0;
  virtual Future<void> removeDownloadFile(int downloadId) = 0;
  virtual Future<void> openDownload(int downloadId) = 0;
  virtual Future<void> showDownload(int downloadId) = 0;

  virtual Future<std::vector<ipc_gen::BrowserSessionEntryInfo>> getRecentlyClosed(int maxResults) = 0;
  virtual Future<void> restoreSession(const std::string &sessionId) = 0;

  virtual Future<std::vector<ipc_gen::BrowserReadingListItemInfo>> queryReadingList() = 0;
  virtual Future<void> addReadingListEntry(const std::string &url, const std::string &title) = 0;
  virtual Future<void> updateReadingListEntry(const std::string &url, bool hasBeenRead) = 0;
  virtual Future<void> removeReadingListEntry(const std::string &url) = 0;

  virtual Future<std::vector<ipc_gen::BrowserMediaItemInfo>> getMediaSessions() = 0;
  virtual Future<std::vector<ipc_gen::BrowserMediaItemInfo>>
  controlMedia(int tabId, const std::string &action, std::optional<double> value) = 0;

  virtual Future<void> focusTabAndSearch(int tabId, const std::string &query, bool submit) = 0;
  virtual Future<std::vector<ipc_gen::BrowserPageInputInfo>> scanPageInputs(int tabId) = 0;
  virtual Future<void> executePageSearch(int tabId, const std::string &inputId, const std::string &query,
                                         bool submit) = 0;
  virtual Future<void> searchDefault(const std::string &query, const std::string &disposition) = 0;
  virtual Future<ipc_gen::BrowserLuckyResult> resolveLucky(const std::string &url) = 0;

  // Ask the browser to show its permission page. Granting it requires user interaction in the browser.
  virtual Future<void> requestPermission(const std::string &permission) = 0;
};

class BrowserExtensionService : public QObject {
  Q_OBJECT

public:
  enum class PermissionAccess : std::uint8_t { Granted, NeedsPermission, NeedsUpdate, NoBrowser };
  template <typename T> using Future = ipc_gen::Result<T>::Future;

signals:
  void tabsChanged() const;
  void windowsChanged() const;
  void tabGroupsChanged() const;
  void bookmarksChanged() const;
  void historyChanged() const;
  void downloadsChanged() const;
  void sessionsChanged() const;
  void readingListChanged() const;
  void mediaChanged() const;
  void browsersChanged() const;
  void preferencesChanged() const;

public:
  static constexpr std::string_view BOOKMARKS_PERMISSION = "bookmarks";
  static constexpr std::string_view HISTORY_PERMISSION = "history";
  static constexpr std::string_view DOWNLOADS_PERMISSION = "downloads";
  static constexpr std::string_view DOWNLOADS_OPEN_PERMISSION = "downloads.open";
  static constexpr std::string_view SESSIONS_PERMISSION = "sessions";
  static constexpr std::string_view READING_LIST_PERMISSION = "readingList";
  static constexpr std::string_view ALL_URLS_PERMISSION = "<all_urls>";
  static constexpr std::string_view WEB_REQUEST_PERMISSION = "webRequest";
  static constexpr std::chrono::seconds BOOKMARKS_CACHE_TTL{300};
  static constexpr int HISTORY_MAX_RESULTS = 200;
  static constexpr int DOWNLOADS_MAX_RESULTS = 150;
  static constexpr int SESSIONS_MAX_RESULTS = 25;
  static constexpr auto OUTDATED_EXTENSION_ERROR = "The browser extension needs to be updated";

  static QString urlHost(const std::string &url);
  static ImageURL urlIcon(const std::string &url, BuiltinIcon fallback);

  struct BrowserTab : ipc_gen::BrowserTabInfo {
    std::string browserId;
    std::optional<std::string> customTitle;

    std::string runtimeKey() const { return std::format("{}:{}", browserId, id); }
    std::string uniqueId() const { return std::format("{}-{}", browserId, id); }
    std::string effectiveTitle() const {
      if (customTitle && !customTitle->empty()) return *customTitle;
      return title;
    }
    QString host() const { return urlHost(url); }
    ImageURL icon() const { return urlIcon(url, BuiltinIcon::AppWindowSidebarLeft); }
  };

  struct BrowserWindow : ipc_gen::BrowserWindowInfo {
    std::string browserId;

    std::string uniqueId() const { return std::format("{}-win-{}", browserId, id); }
  };

  struct BrowserTabGroup : ipc_gen::BrowserTabGroupInfo {
    std::string browserId;

    std::string uniqueId() const { return std::format("{}-grp-{}", browserId, id); }
  };

  struct BrowserBookmark : ipc_gen::BrowserBookmarkInfo {
    std::string browserId;

    std::string uniqueId() const { return std::format("{}-{}", browserId, id); }
    QString host() const { return urlHost(url); }
    ImageURL icon() const {
      return isFolder.value_or(false)
                 ? ImageURL::builtin(BuiltinIcon::Folder).setMask(OmniPainter::RoundedRectangleMask)
                 : urlIcon(url, BuiltinIcon::Bookmark);
    }
    bool isFolderNode() const { return isFolder.value_or(url.empty()); }

    bool isInFolder(std::span<const std::string> prefix) const;
    QString folderPath() const;
  };

  struct BrowserHistoryItem : ipc_gen::BrowserHistoryItemInfo {
    std::string browserId;

    std::string uniqueId() const { return std::format("{}-{}", browserId, id); }
    QString host() const { return urlHost(url); }
    ImageURL icon() const { return urlIcon(url, BuiltinIcon::Clock); }
  };

  struct BrowserDownload : ipc_gen::BrowserDownloadInfo {
    std::string browserId;

    std::string uniqueId() const { return std::format("{}-dl-{}", browserId, id); }
    QString baseName() const;
    QString host() const { return urlHost(finalUrl.value_or(url)); }
  };

  struct BrowserSessionEntry : ipc_gen::BrowserSessionEntryInfo {
    std::string browserId;

    std::string uniqueId() const { return std::format("{}-sess-{}", browserId, sessionId); }
  };

  struct BrowserMediaItem : ipc_gen::BrowserMediaItemInfo {
    std::string browserId;

    std::string uniqueId() const { return std::format("{}-media-{}", browserId, tabId); }
    QString host() const { return urlHost(pageUrl); }
    ImageURL icon() const { return urlIcon(pageUrl, BuiltinIcon::Music); }
    double
    estimatedPosition(int64_t nowMs = vicinae::browser::BrowserLocalStateStore::currentEpochMs()) const;
  };

  struct BrowserReadingListItem : ipc_gen::BrowserReadingListItemInfo {
    std::string browserId;

    std::string uniqueId() const { return std::format("{}-rl-{}", browserId, url); }
    QString host() const { return urlHost(url); }
    ImageURL icon() const { return urlIcon(url, BuiltinIcon::Book); }
  };

  struct BrowserInfo {
    std::string id;
    std::string name;
    std::string engine;
    std::optional<std::string> version;
    std::optional<std::string> executableHint;
    std::optional<int> hostPid;
    std::optional<std::vector<std::string>> permissions;
    std::optional<std::vector<std::string>> optionalPermissions;
    // null when the extension is too old to be talked to
    std::shared_ptr<AbstractBrowserPeer> peer;
    int protocolVersion = 2;
    std::vector<BrowserTab> tabs;
    std::vector<BrowserWindow> windows;
    std::vector<BrowserTabGroup> tabGroups;
    std::optional<std::vector<BrowserBookmark>> bookmarks;
    std::optional<int> pendingBookmarksRequest;
    std::vector<BrowserHistoryItem> history;
    bool historyTruncated = false;
    std::optional<int> pendingHistoryRequest;
    std::vector<BrowserDownload> downloads;
    std::vector<BrowserSessionEntry> sessions;
    std::optional<int> pendingSessionsRequest;
    std::vector<BrowserReadingListItem> readingList;
    std::optional<int> pendingReadingListRequest;
    std::vector<BrowserMediaItem> media;
    std::optional<int> pendingMediaRequest;

    bool isOutdated() const { return !peer; }
    bool supportsV3() const { return !isOutdated() && protocolVersion >= 3; }
    bool canRequestPermission(std::string_view permission) const;
    bool hasPermission(std::string_view permission) const;
  };

  explicit BrowserExtensionService(WindowManager *windowManager = nullptr,
                                   std::filesystem::path localStatePath = {});
  ~BrowserExtensionService() override;

  // Query getters
  const vicinae::browser::BrowserPreferences &preferences() const { return m_preferences; }
  void setPreferences(vicinae::browser::BrowserPreferences prefs) {
    m_preferences = std::move(prefs);
    emit preferencesChanged();
  }

  std::vector<BrowserTab> tabs() const;
  std::vector<BrowserWindow> windows() const;
  std::vector<BrowserTabGroup> tabGroups() const;
  std::optional<BrowserTab> findTab(const std::string &browserId, int tabId) const;
  std::optional<BrowserTabGroup> findTabGroup(const std::string &browserId, int groupId) const;
  const BrowserTab *findActiveTab() const;
  std::optional<std::string> preferredBrowserId() const;

  double frecencyBoost(std::string_view url) const;
  std::vector<std::pair<std::string, std::vector<int>>> duplicateTabGroups() const;

  // Browser connection & push updates
  void registerBrowser(BrowserInfo info);
  void unregisterBrowser(const std::string &id);
  std::span<const BrowserInfo> browsers() const { return m_browsers; }
  const BrowserInfo *browser(std::string_view id) const;
  PermissionAccess permissionAccess(std::string_view permission,
                                    std::string_view browserId = {}) const;

  void setTabs(const std::string &id, const std::vector<ipc_gen::BrowserTabInfo> &tabs);
  void applyTabDelta(const std::string &id, ipc_gen::BrowserTabDelta delta);
  void setWindows(const std::string &id, const std::vector<ipc_gen::BrowserWindowInfo> &windows);
  void setTabGroups(const std::string &id, const std::vector<ipc_gen::BrowserTabGroupInfo> &groups);
  void setDownloads(const std::string &id, const std::vector<ipc_gen::BrowserDownloadInfo> &downloads);
  void invalidateBookmarks(const std::string &id);
  void invalidateSessions(const std::string &id);
  void setMediaSessionsPush(const std::string &id, const std::vector<ipc_gen::BrowserMediaItemInfo> &items);
  void setPermissions(const std::string &browserId, std::vector<std::string> permissions);

  // Tab & window actions (+ compositor integration)
  Future<void> focusTab(const std::string &browserId, int tabId);
  Future<void> focusTab(const BrowserTab &tab) { return focusTab(tab.browserId, tab.id); }
  Future<void> activateTabOnly(const std::string &browserId, int tabId);
  Future<void> navigateTab(const std::string &browserId, int tabId, const std::string &url,
                           bool focus = true);
  Future<std::string> toggleFocusPopup(const BrowserTab &tab);
  Future<void> popOutTabAsWindow(const BrowserTab &tab, bool popupType);
  Future<void> closeTab(const std::string &browserId, int tabId);
  Future<void> closeTab(const BrowserTab &tab) { return closeTab(tab.browserId, tab.id); }
  Future<int> closeDuplicateTabs(const std::optional<std::string> &browserId = std::nullopt);
  Future<ipc_gen::BrowserTabInfo> createTab(const std::string &browserId, const std::string &url,
                                            std::optional<int> windowId = std::nullopt,
                                            std::optional<bool> active = std::nullopt);
  Future<void> openUrlInDefaultBrowser(const std::string &url, bool newWindow = false);
  Future<void> updateTab(const BrowserTab &tab, std::optional<bool> pinned, std::optional<bool> muted,
                         std::optional<bool> autoDiscardable);
  Future<ipc_gen::BrowserTabInfo> duplicateTab(const BrowserTab &tab);
  Future<void> reloadTab(const BrowserTab &tab, bool bypassCache = false);
  Future<void> discardTab(const BrowserTab &tab);
  Future<void> moveTab(const BrowserTab &tab, std::optional<int> windowId, int index = -1);
  Future<void> setTabTitle(const BrowserTab &tab, const std::string &title);

  Future<ipc_gen::BrowserWindowInfo>
  createWindow(const std::string &browserId, const std::vector<std::string> &urls, bool incognito = false,
               const std::string &windowType = "normal", bool focused = true);
  Future<void> focusWindow(const std::string &browserId, int windowId);
  Future<void> closeWindow(const std::string &browserId, int windowId);
  Future<void> mergeWindows(const std::string &browserId, int targetWindowId);

  // Tab groups
  Future<int> groupTabs(const std::string &browserId, const std::vector<int> &tabIds,
                        std::optional<int> groupId, const std::optional<std::string> &title,
                        const std::optional<std::string> &color);
  Future<void> ungroupTabs(const std::string &browserId, const std::vector<int> &tabIds);
  Future<void> updateTabGroup(const std::string &browserId, int groupId,
                              const std::optional<std::string> &title,
                              const std::optional<std::string> &color, std::optional<bool> collapsed);
  Future<void> moveTabGroup(const std::string &browserId, int groupId, std::optional<int> windowId,
                            int index = -1);

  // Bookmarks
  std::vector<BrowserBookmark> bookmarks(std::string_view browserId = {}) const;
  void fetchBookmarks();
  bool isFetchingBookmarks(std::string_view browserId = {}) const;
  Future<ipc_gen::BrowserBookmarkInfo> createBookmark(const std::string &browserId,
                                                      const std::optional<std::string> &parentId,
                                                      const std::string &title,
                                                      const std::optional<std::string> &url);
  Future<void> updateBookmark(const std::string &browserId, const std::string &id, const std::string &title,
                              const std::optional<std::string> &url);
  Future<void> moveBookmark(const std::string &browserId, const std::string &id, const std::string &parentId,
                            std::optional<int> index = std::nullopt);
  Future<void> removeBookmark(const BrowserBookmark &bookmark);

  // History
  std::vector<BrowserHistoryItem> history(std::string_view browserId = {}) const;
  void searchHistory(const std::string &query);
  bool isHistoryTruncated(std::string_view browserId = {}) const;
  bool isFetchingHistory(std::string_view browserId = {}) const;
  void clearHistoryResults();
  Future<void> removeHistoryUrl(const BrowserHistoryItem &item);
  Future<void> clearHistory(const std::string &browserId);
  Future<void> clearHistoryRange(const std::string &browserId, double startTime, double endTime);

  // Downloads
  std::vector<BrowserDownload> downloads(std::string_view browserId = {}) const;
  void fetchDownloads(const std::string &query = {});
  Future<void> pauseDownload(const BrowserDownload &item);
  Future<void> resumeDownload(const BrowserDownload &item);
  Future<void> cancelDownload(const BrowserDownload &item);
  Future<void> eraseDownload(const BrowserDownload &item);
  Future<void> removeDownloadFile(const BrowserDownload &item);
  Future<void> openDownload(const BrowserDownload &item);
  Future<void> showDownload(const BrowserDownload &item);

  // Sessions & Reading List
  std::vector<BrowserSessionEntry> sessions(std::string_view browserId = {}) const;
  void fetchSessions();
  bool isFetchingSessions(std::string_view browserId = {}) const;
  Future<void> restoreSession(const BrowserSessionEntry &entry);

  std::vector<BrowserReadingListItem> readingList(std::string_view browserId = {}) const;
  void fetchReadingList();
  bool isFetchingReadingList(std::string_view browserId = {}) const;
  Future<void> addReadingListEntry(const std::string &browserId, const std::string &url,
                                   const std::string &title);
  Future<void> updateReadingListEntry(const BrowserReadingListItem &item, bool hasBeenRead);
  Future<void> removeReadingListEntry(const BrowserReadingListItem &item);

  // Media & Search
  std::vector<BrowserMediaItem> mediaSessions(std::string_view browserId = {}) const;
  std::optional<BrowserMediaItem> mediaForTab(const std::string &browserId, int tabId) const;
  void fetchMediaSessions();
  bool isFetchingMediaSessions(std::string_view browserId = {}) const;
  Future<void> controlMedia(const BrowserMediaItem &item, const std::string &action,
                            std::optional<double> value = std::nullopt);
  Future<void> controlMediaForTab(const std::string &browserId, int tabId, const std::string &action,
                                  std::optional<double> value = std::nullopt);
  Future<void> focusTabAndSearch(const BrowserTab &tab, const std::string &query, bool submit);
  Future<std::vector<ipc_gen::BrowserPageInputInfo>> scanPageInputs(const BrowserTab &tab);
  Future<void> executePageSearch(const BrowserTab &tab, const std::string &inputId, const std::string &query,
                                 bool submit);
  Future<void> searchDefault(const std::string &browserId, const std::string &query,
                             const std::string &disposition = "newTab");
  Future<ipc_gen::BrowserLuckyResult> resolveLucky(const std::string &browserId, const std::string &url);

  // Permissions
  Future<void> requestPermission(const std::string &browserId, std::string_view permission);

private:
  using Void = ipc_gen::Result<void>;
  using BookmarksResult = ipc_gen::Result<std::vector<ipc_gen::BrowserBookmarkInfo>>::Type;
  using HistoryResult = ipc_gen::Result<std::vector<ipc_gen::BrowserHistoryItemInfo>>::Type;
  using DownloadsResult = ipc_gen::Result<std::vector<ipc_gen::BrowserDownloadInfo>>::Type;
  using SessionsResult = ipc_gen::Result<std::vector<ipc_gen::BrowserSessionEntryInfo>>::Type;
  using ReadingListResult = ipc_gen::Result<std::vector<ipc_gen::BrowserReadingListItemInfo>>::Type;
  using MediaResult = ipc_gen::Result<std::vector<ipc_gen::BrowserMediaItemInfo>>::Type;

  std::vector<BrowserInfo>::iterator findById(const std::string &id);
  void resolveCustomTitles(BrowserInfo &browser);
  void focusCompositorBrowserWindow(const BrowserInfo &browser, const std::string &titleHint = {}) const;

  void setBookmarks(const std::string &browserId, int requestId, BookmarksResult result);
  void refetchBookmarks(const std::string &browserId);
  void setHistory(const std::string &browserId, int requestId, HistoryResult result);
  void refreshHistory();
  void setSessionsResult(const std::string &browserId, int requestId, SessionsResult result);
  void setReadingListResult(const std::string &browserId, int requestId, ReadingListResult result);
  void setMediaResult(const std::string &browserId, int requestId, MediaResult result);

  struct RecentBookmarkResult {
    int64_t timestampMs = 0;
    ipc_gen::BrowserBookmarkInfo bookmark;
  };

  void updateFocusedBrowserFromCompositor();

  WindowManager *m_windowManager = nullptr;
  vicinae::browser::BrowserPreferences m_preferences;
  std::unique_ptr<vicinae::browser::BrowserLocalStateStore> m_localState;
  std::vector<BrowserInfo> m_browsers;
  std::string m_lastFocusedBrowserId;
  std::unordered_set<std::string> m_inFlightBookmarks;
  std::unordered_map<std::string, RecentBookmarkResult> m_recentBookmarks;
  QTimer m_bookmarksEviction;
  std::optional<std::string> m_historyQuery;
  int m_nextRequestId = 0;
};

#include "browser-extension-service.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/window-manager/window-manager.hpp"
#include "vicinae.hpp"
#include <QUrl>
#include <algorithm>
#include <ranges>
#include <unordered_map>

using namespace vicinae::browser;

namespace {

std::string classifyWmClassFamily(const QString &wmClass) {
  const QString lower = wmClass.toLower();
  if (lower.contains(QLatin1String("helium"))) return "helium";
  if (lower.contains(QLatin1String("brave"))) return "brave";
  if (lower.contains(QLatin1String("vivaldi"))) return "vivaldi";
  if (lower.contains(QLatin1String("thorium"))) return "thorium";
  if (lower.contains(QLatin1String("msedge")) || lower.contains(QLatin1String("microsoft-edge")) ||
      lower.contains(QLatin1String("edge"))) {
    return "edge";
  }
  if (lower.contains(QLatin1String("opera"))) return "opera";
  if (lower.contains(QLatin1String("google-chrome"))) return "chrome";
  if (lower.contains(QLatin1String("chromium"))) return "chromium";
  if (lower.contains(QLatin1String("chrome"))) return "chrome";
  if (lower.contains(QLatin1String("zen"))) return "zen";
  if (lower.contains(QLatin1String("librewolf"))) return "librewolf";
  if (lower.contains(QLatin1String("floorp"))) return "floorp";
  if (lower.contains(QLatin1String("waterfox"))) return "waterfox";
  if (lower.contains(QLatin1String("firefox"))) return "firefox";
  return {};
}

std::string classifyBrowserFamily(const BrowserExtensionService::BrowserInfo &browser) {
  if (browser.executableHint && !browser.executableHint->empty()) {
    const QString hint = QString::fromStdString(*browser.executableHint).toLower();
    if (const auto fam = classifyWmClassFamily(hint); !fam.empty()) return fam;
    return hint.toStdString();
  }
  const QString bName = QString::fromStdString(browser.name).toLower();
  if (const auto fam = classifyWmClassFamily(bName); !fam.empty()) return fam;
  return bName.section(u' ', 0, 0).toStdString();
}

int scoreCompositorWindowMatch(const AbstractWindowManager::AbstractWindow &win,
                               const BrowserExtensionService::BrowserInfo &browser,
                               const std::string &browserFamily, const QString &titleHint) {
  const auto winPid = win.pid();
  const bool pidMatch = (winPid && browser.hostPid && *browser.hostPid > 1 && *winPid == *browser.hostPid);

  const QString wmLower = win.wmClass().toLower();
  const std::string winFamily = classifyWmClassFamily(win.wmClass());

  bool familyMatch = false;
  if (!winFamily.empty() && !browserFamily.empty()) {
    familyMatch = (winFamily == browserFamily);
  } else {
    const QString bName = QString::fromStdString(browser.name).toLower();
    const QString firstWord = bName.section(u' ', 0, 0);
    familyMatch = !firstWord.isEmpty() && wmLower.contains(firstWord);
  }

  // If both PID and known families are present and disagree, never cross-match a different browser!
  if (!pidMatch && !familyMatch) return -1;
  if (!pidMatch && winPid && browser.hostPid && *winPid != *browser.hostPid && !winFamily.empty() &&
      winFamily != browserFamily) {
    return -1;
  }

  int score = pidMatch ? 10 : 0;
  if (familyMatch) score += 5;
  if (!titleHint.isEmpty() && win.title().contains(titleHint, Qt::CaseInsensitive)) score += 20;
  return score;
}

const AbstractWindowManager::AbstractWindow *
findCompositorWindow(WindowManager *wm, const BrowserExtensionService::BrowserInfo &browser,
                     const std::string &titleHint) {
  if (!wm || !wm->provider()) return nullptr;

  const auto &wins = wm->listWindows();
  const QString hint = QString::fromStdString(titleHint);
  const std::string family = classifyBrowserFamily(browser);

  const AbstractWindowManager::AbstractWindow *best = nullptr;
  int bestScore = -1;

  for (const auto &win : wins) {
    const int score = scoreCompositorWindowMatch(*win, browser, family, hint);
    if (score > bestScore) {
      bestScore = score;
      best = win.get();
    }
  }
  return best;
}

bool browserMatchesFilter(std::string_view candidateId, std::string_view filterId) {
  return filterId.empty() || candidateId == filterId;
}

} // namespace

QString BrowserExtensionService::urlHost(const std::string &url) {
  return QString::fromStdString(extractHost(url));
}

ImageURL BrowserExtensionService::urlIcon(const std::string &url, BuiltinIcon fallback) {
  using Id = vicinae::browser_ui::BrowserIconId;
  std::optional<Id> mapped;
  switch (fallback) {
  case BuiltinIcon::AppWindowSidebarLeft:
    mapped = Id::TabFallback;
    break;
  case BuiltinIcon::Bookmark:
    mapped = Id::BookmarkFallback;
    break;
  case BuiltinIcon::Clock:
    mapped = Id::HistoryFallback;
    break;
  case BuiltinIcon::Music:
    mapped = Id::MediaFallback;
    break;
  case BuiltinIcon::Book:
    mapped = Id::ReadingListFallback;
    break;
  case BuiltinIcon::RotateAntiClockwise:
    mapped = Id::SessionFallback;
    break;
  default:
    break;
  }
  if (mapped) { return vicinae::browser_ui::browserUrlIcon(url, *mapped, true); }

  if (QUrl qurl = QUrl(url.c_str());
      qurl.isValid() && std::ranges::contains(std::initializer_list{"https", "http"}, qurl.scheme())) {
    return ImageURL::favicon(qurl.host())
        .withFallback(ImageURL::builtin(fallback).setMask(OmniPainter::RoundedRectangleMask))
        .setMask(OmniPainter::RoundedRectangleMask);
  }
  return ImageURL::builtin(fallback).setMask(OmniPainter::RoundedRectangleMask);
}

bool BrowserExtensionService::BrowserBookmark::isInFolder(std::span<const std::string> prefix) const {
  return folder.size() >= prefix.size() &&
         std::ranges::equal(prefix, folder | std::views::take(prefix.size()));
}

QString BrowserExtensionService::BrowserBookmark::folderPath() const {
  return QString::fromStdString(folder | std::views::join_with(std::string_view{" / "}) |
                                std::ranges::to<std::string>());
}

QString BrowserExtensionService::BrowserDownload::baseName() const {
  if (filename.empty()) {
    QUrl qurl(QString::fromStdString(finalUrl.value_or(url)));
    const QString name = qurl.fileName();
    return name.isEmpty() ? QStringLiteral("Download") : name;
  }
  return QFileInfo(QString::fromStdString(filename)).fileName();
}

double BrowserExtensionService::BrowserMediaItem::estimatedPosition(int64_t nowMs) const {
  double pos = currentTime;
  if (!paused && updatedAtMs > 0) {
    const double elapsed = std::max(0.0, (static_cast<double>(nowMs) - updatedAtMs) / 1000.0);
    pos += elapsed * (playbackRate > 0.0 ? playbackRate : 1.0);
  }
  if (duration > 0.0) pos = std::min(pos, duration);
  return std::max(0.0, pos);
}

bool BrowserExtensionService::BrowserInfo::canRequestPermission(std::string_view permission) const {
  return !isOutdated() && optionalPermissions && std::ranges::contains(*optionalPermissions, permission);
}

bool BrowserExtensionService::BrowserInfo::hasPermission(std::string_view permission) const {
  return !isOutdated() && permissions && std::ranges::contains(*permissions, permission);
}

BrowserExtensionService::BrowserExtensionService(WindowManager *windowManager,
                                                 std::filesystem::path localStatePath)
    : m_windowManager(windowManager) {
  if (localStatePath.empty()) { localStatePath = Omnicast::dataDir() / "browser" / "local-state.json"; }
  m_localState = std::make_unique<BrowserLocalStateStore>(std::move(localStatePath));

  if (m_windowManager) {
    connect(m_windowManager, &WindowManager::focusChanged, this,
            &BrowserExtensionService::updateFocusedBrowserFromCompositor);
    updateFocusedBrowserFromCompositor();
  }

  m_bookmarksEviction.setSingleShot(true);
  m_bookmarksEviction.setInterval(BOOKMARKS_CACHE_TTL);
  connect(&m_bookmarksEviction, &QTimer::timeout, this, [this]() {
    for (auto &browser : m_browsers) {
      browser.bookmarks.reset();
    }
  });
}

BrowserExtensionService::~BrowserExtensionService() = default;

std::vector<BrowserExtensionService::BrowserInfo>::iterator
BrowserExtensionService::findById(const std::string &id) {
  return std::ranges::find_if(m_browsers, [&](auto &&browser) { return browser.id == id; });
}

void BrowserExtensionService::resolveCustomTitles(BrowserInfo &browser) {
  for (auto &tab : browser.tabs) {
    tab.customTitle = m_localState->tabAlias(tab.runtimeKey(), tab.url);
  }
}

std::vector<BrowserExtensionService::BrowserTab> BrowserExtensionService::tabs() const {
  auto allTabs = m_browsers | std::views::transform([](auto &&b) { return b.tabs; }) | std::views::join |
                 std::ranges::to<std::vector>();
  std::ranges::stable_sort(allTabs, std::greater{}, &BrowserTab::lastAccessed);
  return allTabs;
}

std::vector<BrowserExtensionService::BrowserWindow> BrowserExtensionService::windows() const {
  return m_browsers | std::views::transform([](auto &&b) { return b.windows; }) | std::views::join |
         std::ranges::to<std::vector>();
}

std::vector<BrowserExtensionService::BrowserTabGroup> BrowserExtensionService::tabGroups() const {
  return m_browsers | std::views::transform([](auto &&b) { return b.tabGroups; }) | std::views::join |
         std::ranges::to<std::vector>();
}

std::optional<BrowserExtensionService::BrowserTab>
BrowserExtensionService::findTab(const std::string &browserId, int tabId) const {
  const auto *b = browser(browserId);
  if (!b) return std::nullopt;
  auto it = std::ranges::find_if(b->tabs, [&](const BrowserTab &t) { return t.id == tabId; });
  return it == b->tabs.end() ? std::nullopt : std::optional{*it};
}

std::optional<BrowserExtensionService::BrowserTabGroup>
BrowserExtensionService::findTabGroup(const std::string &browserId, int groupId) const {
  if (groupId < 0) return std::nullopt;
  const auto *b = browser(browserId);
  if (!b) return std::nullopt;
  auto it = std::ranges::find_if(b->tabGroups, [&](const BrowserTabGroup &g) { return g.id == groupId; });
  return it == b->tabGroups.end() ? std::nullopt : std::optional{*it};
}

const BrowserExtensionService::BrowserTab *BrowserExtensionService::findActiveTab() const {
  for (const auto &browser : m_browsers) {
    if (auto it = std::ranges::find_if(browser.tabs, [](auto &&tab) { return tab.active; });
        it != browser.tabs.end()) {
      return &*it;
    }
  }
  return nullptr;
}

void BrowserExtensionService::updateFocusedBrowserFromCompositor() {
  if (!m_windowManager || !m_windowManager->provider()) return;
  const auto win = m_windowManager->getFocusedWindow();
  if (!win) return;

  const QString title = win->title();
  const BrowserInfo *best = nullptr;
  int bestScore = -1;
  for (const auto &b : m_browsers) {
    const int score = scoreCompositorWindowMatch(*win, b, classifyBrowserFamily(b), title);
    if (score > bestScore) {
      bestScore = score;
      best = &b;
    }
  }
  if (best && bestScore >= 0) { m_lastFocusedBrowserId = best->id; }
}

std::optional<std::string> BrowserExtensionService::preferredBrowserId() const {
  if (m_windowManager && m_windowManager->provider()) {
    if (const auto win = m_windowManager->getFocusedWindow()) {
      const QString title = win->title();
      const BrowserInfo *best = nullptr;
      int bestScore = -1;
      for (const auto &b : m_browsers) {
        const int score = scoreCompositorWindowMatch(*win, b, classifyBrowserFamily(b), title);
        if (score > bestScore) {
          bestScore = score;
          best = &b;
        }
      }
      if (best && bestScore >= 0) return best->id;
    }
  }

  for (const auto &b : m_browsers) {
    if (std::ranges::any_of(b.windows, [](const BrowserWindow &w) { return w.focused; })) { return b.id; }
  }
  if (!m_lastFocusedBrowserId.empty() && browser(m_lastFocusedBrowserId)) { return m_lastFocusedBrowserId; }
  if (!m_browsers.empty()) return m_browsers.front().id;
  return std::nullopt;
}

double BrowserExtensionService::frecencyBoost(std::string_view url) const {
  return m_localState->frecencyScore(url);
}

std::vector<std::pair<std::string, std::vector<int>>> BrowserExtensionService::duplicateTabGroups() const {
  std::vector<std::pair<std::string, std::vector<int>>> result;
  for (const auto &b : m_browsers) {
    std::unordered_map<std::string, std::vector<const BrowserTab *>> byCanonical;
    for (const auto &tab : b.tabs) {
      if (tab.pinned) continue;
      const std::string canon = canonicalizeUrl(tab.url, false);
      if (!canon.empty()) byCanonical[canon].push_back(&tab);
    }
    std::vector<int> dupIds;
    for (auto &[canon, group] : byCanonical) {
      if (group.size() <= 1) continue;
      std::ranges::sort(group, [](const BrowserTab *a, const BrowserTab *bTab) {
        if (a->active != bTab->active) return a->active > bTab->active;
        return a->lastAccessed > bTab->lastAccessed;
      });
      for (size_t i = 1; i < group.size(); ++i) {
        dupIds.push_back(group[i]->id);
      }
    }
    if (!dupIds.empty()) result.emplace_back(b.id, std::move(dupIds));
  }
  return result;
}

const BrowserExtensionService::BrowserInfo *BrowserExtensionService::browser(std::string_view id) const {
  auto it = std::ranges::find_if(m_browsers, [&](auto &&browser) { return browser.id == id; });
  return it == m_browsers.end() ? nullptr : &*it;
}

BrowserExtensionService::PermissionAccess
BrowserExtensionService::permissionAccess(std::string_view permission, std::string_view browserId) const {
  if (!browserId.empty()) {
    const auto *b = browser(browserId);
    if (!b) return PermissionAccess::NoBrowser;
    if (b->hasPermission(permission)) return PermissionAccess::Granted;
    if (b->canRequestPermission(permission)) return PermissionAccess::NeedsPermission;
    return PermissionAccess::NeedsUpdate;
  }
  if (m_browsers.empty()) return PermissionAccess::NoBrowser;
  if (std::ranges::any_of(m_browsers, [&](auto &&b) { return b.hasPermission(permission); }))
    return PermissionAccess::Granted;
  if (std::ranges::any_of(m_browsers, [&](auto &&b) { return b.canRequestPermission(permission); }))
    return PermissionAccess::NeedsPermission;
  return PermissionAccess::NeedsUpdate;
}

void BrowserExtensionService::registerBrowser(BrowserInfo info) {
  resolveCustomTitles(info);
  const std::string registeredId = info.id;
  if (auto it = findById(info.id); it != m_browsers.end()) {
    auto previousPeer = std::move(it->peer);
    *it = std::move(info);
  } else {
    m_browsers.emplace_back(std::move(info));
  }
  if (m_lastFocusedBrowserId.empty()) m_lastFocusedBrowserId = registeredId;
  emit browsersChanged();
}

void BrowserExtensionService::unregisterBrowser(const std::string &id) {
  if (auto it = findById(id); it != m_browsers.end()) {
    auto peer = std::move(it->peer);
    m_browsers.erase(it);
    if (m_lastFocusedBrowserId == id) m_lastFocusedBrowserId.clear();
    emit tabsChanged();
    emit windowsChanged();
    emit tabGroupsChanged();
    emit bookmarksChanged();
    emit historyChanged();
    emit downloadsChanged();
    emit sessionsChanged();
    emit readingListChanged();
    emit mediaChanged();
    emit browsersChanged();
  }
}

void BrowserExtensionService::setTabs(const std::string &id,
                                      const std::vector<ipc_gen::BrowserTabInfo> &tabs) {
  if (auto it = findById(id); it != m_browsers.end()) {
    it->tabs = tabs | std::views::transform([&](const ipc_gen::BrowserTabInfo &info) {
                 auto tab = BrowserTab(info);
                 tab.browserId = id;
                 return tab;
               }) |
               std::ranges::to<std::vector>();
    resolveCustomTitles(*it);
    emit tabsChanged();
  }
}

void BrowserExtensionService::applyTabDelta(const std::string &id, ipc_gen::BrowserTabDelta delta) {
  auto it = findById(id);
  if (it == m_browsers.end()) return;

  double removedLastAccessed = 0.0;
  if (delta.removeTabId) {
    const int tabId = *delta.removeTabId;
    m_localState->removeRuntimeTabAlias(std::format("{}:{}", id, tabId));
    for (const auto &t : it->tabs) {
      if (t.id == tabId) { removedLastAccessed = std::max(removedLastAccessed, t.lastAccessed); }
    }
    std::erase_if(it->tabs, [&](const BrowserTab &t) { return t.id == tabId; });
  }

  if (delta.upsert) {
    auto updated = BrowserTab(*delta.upsert);
    updated.browserId = id;
    updated.customTitle = m_localState->tabAlias(updated.runtimeKey(), updated.url);
    auto existing = std::ranges::find_if(it->tabs, [&](const BrowserTab &t) { return t.id == updated.id; });
    if (existing != it->tabs.end()) {
      if (updated.lastAccessed <= 0.0 && existing->lastAccessed > 0.0) {
        updated.lastAccessed = existing->lastAccessed;
      }
      *existing = std::move(updated);
    } else if (!delta.removeTabId && updated.discarded) {
      // Chrome/Brave discard can emit onUpdated for the replacement tab ID before onReplaced removes
      // the old ID; replace the matching live slot in-place to eliminate duplicate flicker.
      auto replacedSlot = std::ranges::find_if(it->tabs, [&](const BrowserTab &t) {
        return !t.discarded && t.id != updated.id && t.windowId == updated.windowId &&
               t.index == updated.index && t.url == updated.url;
      });
      if (replacedSlot != it->tabs.end()) {
        m_localState->removeRuntimeTabAlias(std::format("{}:{}", id, replacedSlot->id));
        if (updated.lastAccessed <= 0.0 && replacedSlot->lastAccessed > 0.0) {
          updated.lastAccessed = replacedSlot->lastAccessed;
        }
        *replacedSlot = std::move(updated);
      } else {
        if (updated.lastAccessed <= 0.0 && removedLastAccessed > 0.0) {
          updated.lastAccessed = removedLastAccessed;
        }
        it->tabs.push_back(std::move(updated));
      }
    } else {
      if (updated.lastAccessed <= 0.0 && removedLastAccessed > 0.0) {
        updated.lastAccessed = removedLastAccessed;
      }
      it->tabs.push_back(std::move(updated));
    }
  }

  if (delta.activateTabId) {
    const int activeId = *delta.activateTabId;
    const auto winId = delta.activateWindowId;
    const auto now = static_cast<double>(BrowserLocalStateStore::currentEpochMs());
    for (auto &t : it->tabs) {
      if (t.id == activeId) {
        t.active = true;
        t.lastAccessed = now;
        if (!t.url.empty()) m_localState->recordVisit(t.url, static_cast<int64_t>(now));
      } else if (!winId || t.windowId == *winId) {
        t.active = false;
      }
    }
  }

  emit tabsChanged();
}

void BrowserExtensionService::setWindows(const std::string &id,
                                         const std::vector<ipc_gen::BrowserWindowInfo> &windows) {
  if (auto it = findById(id); it != m_browsers.end()) {
    it->windows = windows | std::views::transform([&](const ipc_gen::BrowserWindowInfo &info) {
                    auto w = BrowserWindow(info);
                    w.browserId = id;
                    return w;
                  }) |
                  std::ranges::to<std::vector>();
    if (std::ranges::any_of(it->windows, [](const BrowserWindow &w) { return w.focused; })) {
      m_lastFocusedBrowserId = id;
    }
    emit windowsChanged();
  }
}

void BrowserExtensionService::setTabGroups(const std::string &id,
                                           const std::vector<ipc_gen::BrowserTabGroupInfo> &groups) {
  if (auto it = findById(id); it != m_browsers.end()) {
    it->tabGroups = groups | std::views::transform([&](const ipc_gen::BrowserTabGroupInfo &info) {
                      auto g = BrowserTabGroup(info);
                      g.browserId = id;
                      return g;
                    }) |
                    std::ranges::to<std::vector>();
    emit tabGroupsChanged();
  }
}

void BrowserExtensionService::setDownloads(const std::string &id,
                                           const std::vector<ipc_gen::BrowserDownloadInfo> &downloads) {
  if (auto it = findById(id); it != m_browsers.end()) {
    it->downloads = downloads | std::views::transform([&](const ipc_gen::BrowserDownloadInfo &info) {
                      auto d = BrowserDownload(info);
                      d.browserId = id;
                      return d;
                    }) |
                    std::ranges::to<std::vector>();
    emit downloadsChanged();
  }
}

void BrowserExtensionService::invalidateBookmarks(const std::string &id) {
  if (auto it = findById(id); it != m_browsers.end()) {
    it->bookmarks.reset();
    it->pendingBookmarksRequest.reset();
    emit bookmarksChanged();
  }
}

void BrowserExtensionService::invalidateSessions(const std::string &id) {
  if (auto it = findById(id); it != m_browsers.end()) {
    it->pendingSessionsRequest.reset();
    emit sessionsChanged();
  }
}

void BrowserExtensionService::setMediaSessionsPush(const std::string &id,
                                                   const std::vector<ipc_gen::BrowserMediaItemInfo> &items) {
  if (auto it = findById(id); it != m_browsers.end()) {
    it->media = items | std::views::transform([&](const ipc_gen::BrowserMediaItemInfo &info) {
                  auto m = BrowserMediaItem(info);
                  m.browserId = id;
                  return m;
                }) |
                std::ranges::to<std::vector>();
    emit mediaChanged();
  }
}

void BrowserExtensionService::setPermissions(const std::string &browserId,
                                             std::vector<std::string> permissions) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return;

  it->permissions = std::move(permissions);

  if (!it->hasPermission(BOOKMARKS_PERMISSION)) {
    it->bookmarks.reset();
    it->pendingBookmarksRequest.reset();
    emit bookmarksChanged();
  }
  if (!it->hasPermission(HISTORY_PERMISSION)) {
    it->history.clear();
    it->historyTruncated = false;
    it->pendingHistoryRequest.reset();
    emit historyChanged();
  }
  if (!it->hasPermission(DOWNLOADS_PERMISSION)) {
    it->downloads.clear();
    emit downloadsChanged();
  }
  if (!it->hasPermission(SESSIONS_PERMISSION)) {
    it->sessions.clear();
    it->pendingSessionsRequest.reset();
    emit sessionsChanged();
  }
  if (!it->hasPermission(READING_LIST_PERMISSION)) {
    it->readingList.clear();
    it->pendingReadingListRequest.reset();
    emit readingListChanged();
  }

  emit browsersChanged();
}

void BrowserExtensionService::focusCompositorBrowserWindow(const BrowserInfo &browser,
                                                           const std::string &titleHint) const {
  if (!m_windowManager || !m_windowManager->provider()) return;
  if (const auto *win = findCompositorWindow(m_windowManager, browser, titleHint)) {
    m_windowManager->provider()->focusWindowSync(*win);
  }
}

BrowserExtensionService::Future<void> BrowserExtensionService::focusTab(const std::string &browserId,
                                                                        int tabId) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (it->isOutdated()) return Void::fail(OUTDATED_EXTENSION_ERROR);

  m_lastFocusedBrowserId = browserId;

  std::string postTitleHint;
  std::string preTitleHint;
  if (auto tabIt = std::ranges::find_if(it->tabs, [&](const BrowserTab &t) { return t.id == tabId; });
      tabIt != it->tabs.end()) {
    postTitleHint = tabIt->title;
    if (!tabIt->url.empty()) m_localState->recordVisit(tabIt->url);
    if (auto wIt = std::ranges::find_if(it->windows,
                                        [&](const BrowserWindow &w) { return w.id == tabIt->windowId; });
        wIt != it->windows.end() && wIt->activeTabTitle && !wIt->activeTabTitle->empty()) {
      preTitleHint = *wIt->activeTabTitle;
    }
  }
  if (preTitleHint.empty()) preTitleHint = postTitleHint;

  focusCompositorBrowserWindow(*it, preTitleHint);
  auto fut = it->peer->focusTab(tabId);
  return fut.then(this, [this, browserId, postTitleHint](Void::Type res) {
    if (res) {
      if (auto bIt = findById(browserId); bIt != m_browsers.end()) {
        focusCompositorBrowserWindow(*bIt, postTitleHint);
      }
    }
    return res;
  });
}

BrowserExtensionService::Future<void> BrowserExtensionService::activateTabOnly(const std::string &browserId,
                                                                               int tabId) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->activateTabOnly(tabId);
}

BrowserExtensionService::Future<void> BrowserExtensionService::navigateTab(const std::string &browserId,
                                                                           int tabId, const std::string &url,
                                                                           bool focus) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  m_localState->recordVisit(url);
  if (focus) focusCompositorBrowserWindow(*it);
  return it->peer->navigateTab(tabId, url, focus);
}

BrowserExtensionService::Future<std::string>
BrowserExtensionService::toggleFocusPopup(const BrowserTab &tab) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return ipc_gen::Result<std::string>::fail("No such browser");
  if (!it->supportsV3()) return ipc_gen::Result<std::string>::fail(OUTDATED_EXTENSION_ERROR);
  m_localState->recordVisit(tab.url);
  return it->peer->toggleFocusPopup(tab.id).then(
      this, [this, browserId = tab.browserId, title = tab.title](ipc_gen::Result<std::string>::Type res) {
        if (res) {
          if (auto bIt = findById(browserId); bIt != m_browsers.end()) {
            focusCompositorBrowserWindow(*bIt, title);
          }
        }
        return res;
      });
}

BrowserExtensionService::Future<void> BrowserExtensionService::popOutTabAsWindow(const BrowserTab &tab,
                                                                                 bool popupType) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);

  m_localState->recordVisit(tab.url);
  const auto browserId = tab.browserId;
  const int tabId = tab.id;
  const bool incognito = tab.incognito.value_or(false);
  const std::string type = popupType ? "popup" : "normal";

  return it->peer->createWindow({tab.url}, incognito, type, true)
      .then(this, [this, browserId, tabId](ipc_gen::Result<ipc_gen::BrowserWindowInfo>::Type res) {
        if (!res) return Void::Type{std::unexpected(res.error())};
        if (auto bIt = findById(browserId); bIt != m_browsers.end() && !bIt->isOutdated()) {
          bIt->peer->closeTab(tabId);
        }
        return Void::Type{};
      });
}

BrowserExtensionService::Future<void> BrowserExtensionService::closeTab(const std::string &browserId,
                                                                        int tabId) {
  auto browserIt = findById(browserId);
  if (browserIt == m_browsers.end()) return Void::fail("No such browser");
  if (browserIt->isOutdated()) return Void::fail(OUTDATED_EXTENSION_ERROR);

  auto tabIt = std::ranges::find_if(browserIt->tabs, [&](auto &&tab) { return tab.id == tabId; });
  if (tabIt == browserIt->tabs.end()) return Void::fail("No such tab");

  m_localState->removeRuntimeTabAlias(tabIt->runtimeKey());
  browserIt->tabs.erase(tabIt);
  emit tabsChanged();

  return browserIt->peer->closeTab(tabId);
}

BrowserExtensionService::Future<int>
BrowserExtensionService::closeDuplicateTabs(const std::optional<std::string> &browserId) {
  auto groups = duplicateTabGroups();
  int totalClosed = 0;

  for (const auto &[bId, ids] : groups) {
    if (browserId && *browserId != bId) continue;
    auto it = findById(bId);
    if (it == m_browsers.end() || !it->supportsV3()) continue;

    for (int tid : ids) {
      std::erase_if(it->tabs, [&](const BrowserTab &t) { return t.id == tid; });
    }
    totalClosed += static_cast<int>(ids.size());
    it->peer->closeTabs(ids);
  }

  if (totalClosed > 0) emit tabsChanged();
  return ipc_gen::Result<int>::ok(totalClosed);
}

BrowserExtensionService::Future<ipc_gen::BrowserTabInfo>
BrowserExtensionService::createTab(const std::string &browserId, const std::string &url,
                                   std::optional<int> windowId, std::optional<bool> active) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return ipc_gen::Result<ipc_gen::BrowserTabInfo>::fail("No such browser");
  if (!it->supportsV3()) return ipc_gen::Result<ipc_gen::BrowserTabInfo>::fail(OUTDATED_EXTENSION_ERROR);
  m_localState->recordVisit(url);
  if (active.value_or(true)) {
    m_lastFocusedBrowserId = browserId;
    std::string hint;
    if (windowId) {
      if (auto wIt = std::ranges::find_if(it->windows,
                                          [&](const BrowserWindow &w) { return w.id == *windowId; });
          wIt != it->windows.end() && wIt->activeTabTitle) {
        hint = *wIt->activeTabTitle;
      }
    }
    focusCompositorBrowserWindow(*it, hint);
  }
  return it->peer->createTab(url, windowId, active);
}

BrowserExtensionService::Future<void> BrowserExtensionService::openUrlInDefaultBrowser(const std::string &url,
                                                                                       bool newWindow) {
  const auto target = preferredBrowserId();
  if (!target) return Void::fail("No browser connected");
  if (newWindow) {
    return createWindow(*target, {url}, false, "normal", true)
        .then(this, [](const ipc_gen::Result<ipc_gen::BrowserWindowInfo>::Type &res) {
          if (!res) return Void::Type{std::unexpected(res.error())};
          return Void::Type{};
        });
  }
  return createTab(*target, url, std::nullopt, true)
      .then(this, [](const ipc_gen::Result<ipc_gen::BrowserTabInfo>::Type &res) {
        if (!res) return Void::Type{std::unexpected(res.error())};
        return Void::Type{};
      });
}

BrowserExtensionService::Future<void>
BrowserExtensionService::updateTab(const BrowserTab &tab, std::optional<bool> pinned,
                                   std::optional<bool> muted, std::optional<bool> autoDiscardable) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->updateTab(tab.id, pinned, muted, autoDiscardable);
}

BrowserExtensionService::Future<ipc_gen::BrowserTabInfo>
BrowserExtensionService::duplicateTab(const BrowserTab &tab) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return ipc_gen::Result<ipc_gen::BrowserTabInfo>::fail("No such browser");
  if (!it->supportsV3()) return ipc_gen::Result<ipc_gen::BrowserTabInfo>::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->duplicateTab(tab.id);
}

BrowserExtensionService::Future<void> BrowserExtensionService::reloadTab(const BrowserTab &tab,
                                                                         bool bypassCache) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->reloadTab(tab.id, bypassCache);
}

BrowserExtensionService::Future<void> BrowserExtensionService::discardTab(const BrowserTab &tab) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->discardTab(tab.id);
}

BrowserExtensionService::Future<void>
BrowserExtensionService::moveTab(const BrowserTab &tab, std::optional<int> windowId, int index) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->moveTab(tab.id, windowId, index);
}

BrowserExtensionService::Future<void> BrowserExtensionService::setTabTitle(const BrowserTab &tab,
                                                                           const std::string &title) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");

  m_localState->setTabAlias(tab.runtimeKey(), tab.url, title);
  resolveCustomTitles(*it);
  emit tabsChanged();

  if (!it->supportsV3() || title.empty()) return Void::ok();
  return it->peer->setTabTitle(tab.id, title);
}

BrowserExtensionService::Future<ipc_gen::BrowserWindowInfo>
BrowserExtensionService::createWindow(const std::string &browserId, const std::vector<std::string> &urls,
                                      bool incognito, const std::string &windowType, bool focused) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return ipc_gen::Result<ipc_gen::BrowserWindowInfo>::fail("No such browser");
  if (!it->supportsV3()) return ipc_gen::Result<ipc_gen::BrowserWindowInfo>::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->createWindow(urls, incognito, windowType, focused);
}

BrowserExtensionService::Future<void> BrowserExtensionService::focusWindow(const std::string &browserId,
                                                                           int windowId) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);

  std::string hint;
  if (auto wIt = std::ranges::find_if(it->windows, [&](const BrowserWindow &w) { return w.id == windowId; });
      wIt != it->windows.end() && wIt->activeTabTitle) {
    hint = *wIt->activeTabTitle;
  }
  focusCompositorBrowserWindow(*it, hint);
  return it->peer->focusWindow(windowId);
}

BrowserExtensionService::Future<void> BrowserExtensionService::closeWindow(const std::string &browserId,
                                                                           int windowId) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->closeWindow(windowId);
}

BrowserExtensionService::Future<void> BrowserExtensionService::mergeWindows(const std::string &browserId,
                                                                            int targetWindowId) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->mergeWindows(targetWindowId);
}

BrowserExtensionService::Future<int>
BrowserExtensionService::groupTabs(const std::string &browserId, const std::vector<int> &tabIds,
                                   std::optional<int> groupId, const std::optional<std::string> &title,
                                   const std::optional<std::string> &color) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return ipc_gen::Result<int>::fail("No such browser");
  if (!it->supportsV3()) return ipc_gen::Result<int>::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->groupTabs(tabIds, groupId, title, color);
}

BrowserExtensionService::Future<void> BrowserExtensionService::ungroupTabs(const std::string &browserId,
                                                                           const std::vector<int> &tabIds) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->ungroupTabs(tabIds);
}

BrowserExtensionService::Future<void> BrowserExtensionService::updateTabGroup(
    const std::string &browserId, int groupId, const std::optional<std::string> &title,
    const std::optional<std::string> &color, std::optional<bool> collapsed) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->updateTabGroup(groupId, title, color, collapsed);
}

BrowserExtensionService::Future<void> BrowserExtensionService::moveTabGroup(const std::string &browserId,
                                                                            int groupId,
                                                                            std::optional<int> windowId,
                                                                            int index) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->moveTabGroup(groupId, windowId, index);
}

std::vector<BrowserExtensionService::BrowserBookmark>
BrowserExtensionService::bookmarks(std::string_view browserId) const {
  return m_browsers |
         std::views::filter(
             [&](auto &&b) { return browserMatchesFilter(b.id, browserId) && b.bookmarks.has_value(); }) |
         std::views::transform([](auto &&b) { return *b.bookmarks; }) | std::views::join |
         std::ranges::to<std::vector>();
}

void BrowserExtensionService::fetchBookmarks() {
  for (auto &browser : m_browsers) {
    if (!browser.hasPermission(BOOKMARKS_PERMISSION)) continue;
    if (browser.bookmarks || browser.pendingBookmarksRequest) continue;

    const int requestId = m_nextRequestId++;
    browser.pendingBookmarksRequest = requestId;
    browser.peer->bookmarks().then(this, [this, browserId = browser.id, requestId](BookmarksResult result) {
      setBookmarks(browserId, requestId, std::move(result));
    });
  }
}

bool BrowserExtensionService::isFetchingBookmarks(std::string_view browserId) const {
  return std::ranges::any_of(m_browsers, [&](auto &&b) {
    return browserMatchesFilter(b.id, browserId) && b.pendingBookmarksRequest.has_value();
  });
}

BrowserExtensionService::Future<ipc_gen::BrowserBookmarkInfo>
BrowserExtensionService::createBookmark(const std::string &browserId,
                                        const std::optional<std::string> &parentId, const std::string &title,
                                        const std::optional<std::string> &url) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return ipc_gen::Result<ipc_gen::BrowserBookmarkInfo>::fail("No such browser");
  if (!it->supportsV3()) return ipc_gen::Result<ipc_gen::BrowserBookmarkInfo>::fail(OUTDATED_EXTENSION_ERROR);

  const std::string dedupKey =
      std::format("{}|{}|{}|{}", browserId, parentId.value_or(""), url.value_or(""), url ? "" : title);
  const int64_t nowMs = BrowserLocalStateStore::currentEpochMs();
  std::erase_if(m_recentBookmarks,
                [nowMs](const auto &kv) { return (nowMs - kv.second.timestampMs) > 1500; });

  if (m_inFlightBookmarks.contains(dedupKey)) {
    return ipc_gen::Result<ipc_gen::BrowserBookmarkInfo>::fail("Bookmark creation already in progress");
  }
  if (auto recentIt = m_recentBookmarks.find(dedupKey); recentIt != m_recentBookmarks.end()) {
    return ipc_gen::Result<ipc_gen::BrowserBookmarkInfo>::ok(recentIt->second.bookmark);
  }

  m_inFlightBookmarks.insert(dedupKey);
  return it->peer->createBookmark(parentId, title, url)
      .then(this, [this, browserId, dedupKey](ipc_gen::Result<ipc_gen::BrowserBookmarkInfo>::Type res) {
        m_inFlightBookmarks.erase(dedupKey);
        if (res) {
          m_recentBookmarks[dedupKey] =
              RecentBookmarkResult{.timestampMs = BrowserLocalStateStore::currentEpochMs(), .bookmark = *res};
          refetchBookmarks(browserId);
        }
        return res;
      });
}

BrowserExtensionService::Future<void>
BrowserExtensionService::updateBookmark(const std::string &browserId, const std::string &id,
                                        const std::string &title, const std::optional<std::string> &url) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);

  return it->peer->updateBookmark(id, title, url).then(this, [this, browserId](Void::Type res) {
    refetchBookmarks(browserId);
    return res;
  });
}

BrowserExtensionService::Future<void> BrowserExtensionService::moveBookmark(const std::string &browserId,
                                                                            const std::string &id,
                                                                            const std::string &parentId,
                                                                            std::optional<int> index) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);

  return it->peer->moveBookmark(id, parentId, index).then(this, [this, browserId](Void::Type res) {
    refetchBookmarks(browserId);
    return res;
  });
}

BrowserExtensionService::Future<void>
BrowserExtensionService::removeBookmark(const BrowserBookmark &bookmark) {
  auto it = findById(bookmark.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (it->isOutdated()) return Void::fail(OUTDATED_EXTENSION_ERROR);

  if (it->bookmarks) {
    std::erase_if(*it->bookmarks, [&](auto &&b) { return b.id == bookmark.id; });
    emit bookmarksChanged();
  }

  return it->peer->removeBookmark(bookmark.id)
      .then(this, [this, browserId = bookmark.browserId](Void::Type result) {
        if (!result) refetchBookmarks(browserId);
        return result;
      });
}

std::vector<BrowserExtensionService::BrowserHistoryItem>
BrowserExtensionService::history(std::string_view browserId) const {
  auto items = m_browsers | std::views::filter([&](auto &&b) { return browserMatchesFilter(b.id, browserId); }) |
               std::views::transform([](auto &&b) { return b.history; }) | std::views::join |
               std::ranges::to<std::vector>();
  std::ranges::stable_sort(items, std::greater{}, &BrowserHistoryItem::lastVisitTime);
  return items;
}

void BrowserExtensionService::searchHistory(const std::string &query) {
  m_historyQuery = query;

  for (auto &browser : m_browsers) {
    if (!browser.hasPermission(HISTORY_PERMISSION)) continue;

    const int requestId = m_nextRequestId++;
    browser.pendingHistoryRequest = requestId;
    browser.peer->searchHistory(query, HISTORY_MAX_RESULTS)
        .then(this, [this, browserId = browser.id, requestId](HistoryResult result) {
          setHistory(browserId, requestId, std::move(result));
        });
  }
}

bool BrowserExtensionService::isHistoryTruncated(std::string_view browserId) const {
  return std::ranges::any_of(
      m_browsers, [&](auto &&b) { return browserMatchesFilter(b.id, browserId) && b.historyTruncated; });
}

bool BrowserExtensionService::isFetchingHistory(std::string_view browserId) const {
  return std::ranges::any_of(m_browsers, [&](auto &&b) {
    return browserMatchesFilter(b.id, browserId) && b.pendingHistoryRequest.has_value();
  });
}

void BrowserExtensionService::clearHistoryResults() {
  m_historyQuery.reset();
  for (auto &browser : m_browsers) {
    browser.history.clear();
    browser.historyTruncated = false;
    browser.pendingHistoryRequest.reset();
  }
}

BrowserExtensionService::Future<void>
BrowserExtensionService::removeHistoryUrl(const BrowserHistoryItem &item) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (it->isOutdated()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  if (!it->hasPermission(HISTORY_PERMISSION)) return Void::fail("History access not granted");

  std::erase_if(it->history, [&](auto &&entry) { return entry.url == item.url; });
  emit historyChanged();

  return it->peer->removeHistoryUrl(item.url).then(this, [this](Void::Type result) {
    if (!result) refreshHistory();
    return result;
  });
}

BrowserExtensionService::Future<void> BrowserExtensionService::clearHistory(const std::string &browserId) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (it->isOutdated()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  if (!it->hasPermission(HISTORY_PERMISSION)) return Void::fail("History access not granted");

  it->history.clear();
  it->historyTruncated = false;
  emit historyChanged();

  return it->peer->clearHistory().then(this, [this](Void::Type result) {
    if (!result) refreshHistory();
    return result;
  });
}

BrowserExtensionService::Future<void>
BrowserExtensionService::clearHistoryRange(const std::string &browserId, double startTime, double endTime) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  if (!it->hasPermission(HISTORY_PERMISSION)) return Void::fail("History access not granted");

  std::erase_if(it->history, [&](const BrowserHistoryItem &entry) {
    return entry.lastVisitTime >= startTime && entry.lastVisitTime <= endTime;
  });
  emit historyChanged();

  return it->peer->clearHistoryRange(startTime, endTime).then(this, [this](Void::Type result) {
    refreshHistory();
    return result;
  });
}

std::vector<BrowserExtensionService::BrowserDownload>
BrowserExtensionService::downloads(std::string_view browserId) const {
  auto items = m_browsers | std::views::filter([&](auto &&b) { return browserMatchesFilter(b.id, browserId); }) |
               std::views::transform([](auto &&b) { return b.downloads; }) | std::views::join |
               std::ranges::to<std::vector>();
  std::ranges::stable_sort(items, std::greater{}, &BrowserDownload::id);
  return items;
}

void BrowserExtensionService::fetchDownloads(const std::string &query) {
  for (auto &b : m_browsers) {
    if (!b.supportsV3() || !b.hasPermission(DOWNLOADS_PERMISSION)) continue;
    b.peer->searchDownloads(query, DOWNLOADS_MAX_RESULTS)
        .then(this, [this, browserId = b.id](DownloadsResult result) {
          if (!result) return;
          setDownloads(browserId, *result);
        });
  }
}

BrowserExtensionService::Future<void> BrowserExtensionService::pauseDownload(const BrowserDownload &item) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->pauseDownload(item.id);
}

BrowserExtensionService::Future<void> BrowserExtensionService::resumeDownload(const BrowserDownload &item) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->resumeDownload(item.id);
}

BrowserExtensionService::Future<void> BrowserExtensionService::cancelDownload(const BrowserDownload &item) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->cancelDownload(item.id);
}

BrowserExtensionService::Future<void> BrowserExtensionService::eraseDownload(const BrowserDownload &item) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  std::erase_if(it->downloads, [&](const BrowserDownload &d) { return d.id == item.id; });
  emit downloadsChanged();
  return it->peer->eraseDownload(item.id);
}

BrowserExtensionService::Future<void>
BrowserExtensionService::removeDownloadFile(const BrowserDownload &item) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->removeDownloadFile(item.id);
}

BrowserExtensionService::Future<void> BrowserExtensionService::openDownload(const BrowserDownload &item) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->openDownload(item.id);
}

BrowserExtensionService::Future<void> BrowserExtensionService::showDownload(const BrowserDownload &item) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->showDownload(item.id);
}

std::vector<BrowserExtensionService::BrowserSessionEntry>
BrowserExtensionService::sessions(std::string_view browserId) const {
  auto items = m_browsers | std::views::filter([&](auto &&b) { return browserMatchesFilter(b.id, browserId); }) |
               std::views::transform([](auto &&b) { return b.sessions; }) | std::views::join |
               std::ranges::to<std::vector>();
  std::ranges::stable_sort(items, std::greater{}, &BrowserSessionEntry::lastModified);
  return items;
}

void BrowserExtensionService::fetchSessions() {
  for (auto &b : m_browsers) {
    if (!b.supportsV3() || !b.hasPermission(SESSIONS_PERMISSION)) continue;
    const int requestId = m_nextRequestId++;
    b.pendingSessionsRequest = requestId;
    b.peer->getRecentlyClosed(SESSIONS_MAX_RESULTS)
        .then(this, [this, browserId = b.id, requestId](SessionsResult result) {
          setSessionsResult(browserId, requestId, std::move(result));
        });
  }
}

bool BrowserExtensionService::isFetchingSessions(std::string_view browserId) const {
  return std::ranges::any_of(m_browsers, [&](auto &&b) {
    return browserMatchesFilter(b.id, browserId) && b.pendingSessionsRequest.has_value();
  });
}

BrowserExtensionService::Future<void>
BrowserExtensionService::restoreSession(const BrowserSessionEntry &entry) {
  auto it = findById(entry.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->restoreSession(entry.sessionId).then(this, [this](Void::Type res) {
    fetchSessions();
    return res;
  });
}

std::vector<BrowserExtensionService::BrowserReadingListItem>
BrowserExtensionService::readingList(std::string_view browserId) const {
  auto items = m_browsers | std::views::filter([&](auto &&b) { return browserMatchesFilter(b.id, browserId); }) |
               std::views::transform([](auto &&b) { return b.readingList; }) | std::views::join |
               std::ranges::to<std::vector>();
  std::ranges::stable_sort(items, std::greater{}, &BrowserReadingListItem::creationTime);
  return items;
}

void BrowserExtensionService::fetchReadingList() {
  for (auto &b : m_browsers) {
    if (!b.supportsV3() || !b.hasPermission(READING_LIST_PERMISSION)) continue;
    const int requestId = m_nextRequestId++;
    b.pendingReadingListRequest = requestId;
    b.peer->queryReadingList().then(this, [this, browserId = b.id, requestId](ReadingListResult result) {
      setReadingListResult(browserId, requestId, std::move(result));
    });
  }
}

bool BrowserExtensionService::isFetchingReadingList(std::string_view browserId) const {
  return std::ranges::any_of(m_browsers, [&](auto &&b) {
    return browserMatchesFilter(b.id, browserId) && b.pendingReadingListRequest.has_value();
  });
}

BrowserExtensionService::Future<void>
BrowserExtensionService::addReadingListEntry(const std::string &browserId, const std::string &url,
                                             const std::string &title) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->addReadingListEntry(url, title).then(this, [this](Void::Type res) {
    fetchReadingList();
    return res;
  });
}

BrowserExtensionService::Future<void>
BrowserExtensionService::updateReadingListEntry(const BrowserReadingListItem &item, bool hasBeenRead) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->updateReadingListEntry(item.url, hasBeenRead).then(this, [this](Void::Type res) {
    fetchReadingList();
    return res;
  });
}

BrowserExtensionService::Future<void>
BrowserExtensionService::removeReadingListEntry(const BrowserReadingListItem &item) {
  auto it = findById(item.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->removeReadingListEntry(item.url).then(this, [this](Void::Type res) {
    fetchReadingList();
    return res;
  });
}

std::vector<BrowserExtensionService::BrowserMediaItem>
BrowserExtensionService::mediaSessions(std::string_view browserId) const {
  auto items = m_browsers | std::views::filter([&](auto &&b) { return browserMatchesFilter(b.id, browserId); }) |
               std::views::transform([](auto &&b) { return b.media; }) | std::views::join |
               std::ranges::to<std::vector>();
  std::ranges::stable_sort(items, [](const BrowserMediaItem &a, const BrowserMediaItem &b) {
    if (a.paused != b.paused) return !a.paused;
    return a.updatedAtMs > b.updatedAtMs;
  });
  return items;
}

std::optional<BrowserExtensionService::BrowserMediaItem>
BrowserExtensionService::mediaForTab(const std::string &browserId, int tabId) const {
  auto it = std::ranges::find_if(m_browsers, [&](const auto &b) { return b.id == browserId; });
  if (it == m_browsers.end()) return std::nullopt;
  auto mIt = std::ranges::find_if(it->media, [&](const auto &m) { return m.tabId == tabId; });
  if (mIt == it->media.end()) return std::nullopt;
  return *mIt;
}

void BrowserExtensionService::fetchMediaSessions() {
  for (auto &b : m_browsers) {
    if (!b.supportsV3()) continue;
    const int requestId = m_nextRequestId++;
    b.pendingMediaRequest = requestId;
    b.peer->getMediaSessions().then(this, [this, browserId = b.id, requestId](MediaResult result) {
      setMediaResult(browserId, requestId, std::move(result));
    });
  }
}

bool BrowserExtensionService::isFetchingMediaSessions(std::string_view browserId) const {
  return std::ranges::any_of(m_browsers, [&](auto &&b) {
    return browserMatchesFilter(b.id, browserId) && b.pendingMediaRequest.has_value();
  });
}

BrowserExtensionService::Future<void> BrowserExtensionService::controlMedia(const BrowserMediaItem &item,
                                                                            const std::string &action,
                                                                            std::optional<double> value) {
  return controlMediaForTab(item.browserId, item.tabId, action, value);
}

BrowserExtensionService::Future<void>
BrowserExtensionService::controlMediaForTab(const std::string &browserId, int tabId,
                                            const std::string &action, std::optional<double> value) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);

  return it->peer->controlMedia(tabId, action, value).then(this, [this, browserId](MediaResult result) {
    if (!result) return Void::Type{std::unexpected(result.error())};
    setMediaSessionsPush(browserId, *result);
    return Void::Type{};
  });
}

BrowserExtensionService::Future<void>
BrowserExtensionService::focusTabAndSearch(const BrowserTab &tab, const std::string &query, bool submit) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  focusCompositorBrowserWindow(*it, tab.title);
  return it->peer->focusTabAndSearch(tab.id, query, submit);
}

BrowserExtensionService::Future<std::vector<ipc_gen::BrowserPageInputInfo>>
BrowserExtensionService::scanPageInputs(const BrowserTab &tab) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end())
    return ipc_gen::Result<std::vector<ipc_gen::BrowserPageInputInfo>>::fail("No such browser");
  if (!it->supportsV3())
    return ipc_gen::Result<std::vector<ipc_gen::BrowserPageInputInfo>>::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->scanPageInputs(tab.id);
}

BrowserExtensionService::Future<void> BrowserExtensionService::executePageSearch(const BrowserTab &tab,
                                                                                 const std::string &inputId,
                                                                                 const std::string &query,
                                                                                 bool submit) {
  auto it = findById(tab.browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  focusCompositorBrowserWindow(*it, tab.title);
  return it->peer->executePageSearch(tab.id, inputId, query, submit);
}

BrowserExtensionService::Future<void> BrowserExtensionService::searchDefault(const std::string &browserId,
                                                                             const std::string &query,
                                                                             const std::string &disposition) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (!it->supportsV3()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  focusCompositorBrowserWindow(*it);
  return it->peer->searchDefault(query, disposition);
}

BrowserExtensionService::Future<ipc_gen::BrowserLuckyResult>
BrowserExtensionService::resolveLucky(const std::string &browserId, const std::string &url) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return ipc_gen::Result<ipc_gen::BrowserLuckyResult>::fail("No such browser");
  if (!it->supportsV3() || !it->hasPermission(WEB_REQUEST_PERMISSION)) {
    return ipc_gen::Result<ipc_gen::BrowserLuckyResult>::fail(OUTDATED_EXTENSION_ERROR);
  }
  return it->peer->resolveLucky(url);
}

BrowserExtensionService::Future<void>
BrowserExtensionService::requestPermission(const std::string &browserId, std::string_view permission) {
  auto it = findById(browserId);
  if (it == m_browsers.end()) return Void::fail("No such browser");
  if (it->isOutdated()) return Void::fail(OUTDATED_EXTENSION_ERROR);
  return it->peer->requestPermission(std::string{permission});
}

void BrowserExtensionService::setBookmarks(const std::string &browserId, int requestId,
                                           BookmarksResult result) {
  auto it = findById(browserId);
  if (it == m_browsers.end() || it->pendingBookmarksRequest != requestId) return;

  it->pendingBookmarksRequest.reset();

  if (!result) {
    qWarning() << "Failed to load bookmarks from browser" << it->name.c_str() << ":"
               << result.error().c_str();
    emit bookmarksChanged();
    return;
  }

  it->bookmarks = *result | std::views::transform([&](ipc_gen::BrowserBookmarkInfo &info) {
    auto bookmark = BrowserBookmark(std::move(info));
    bookmark.browserId = browserId;
    return bookmark;
  }) | std::ranges::to<std::vector>();

  if (!m_bookmarksEviction.isActive()) m_bookmarksEviction.start();
  emit bookmarksChanged();
}

void BrowserExtensionService::refetchBookmarks(const std::string &browserId) {
  if (auto it = findById(browserId); it != m_browsers.end()) {
    it->bookmarks.reset();
    it->pendingBookmarksRequest.reset();
  }
  fetchBookmarks();
  emit bookmarksChanged();
}

void BrowserExtensionService::setHistory(const std::string &browserId, int requestId, HistoryResult result) {
  auto it = findById(browserId);
  if (it == m_browsers.end() || it->pendingHistoryRequest != requestId) return;

  it->pendingHistoryRequest.reset();

  if (!result) {
    qWarning() << "Failed to load history from browser" << it->name.c_str() << ":" << result.error().c_str();
    emit historyChanged();
    return;
  }

  it->history = *result | std::views::transform([&](ipc_gen::BrowserHistoryItemInfo &info) {
    auto item = BrowserHistoryItem(std::move(info));
    item.browserId = browserId;
    return item;
  }) | std::ranges::to<std::vector>();
  it->historyTruncated = it->history.size() >= HISTORY_MAX_RESULTS;
  emit historyChanged();
}

void BrowserExtensionService::refreshHistory() {
  if (m_historyQuery) searchHistory(*m_historyQuery);
}

void BrowserExtensionService::setSessionsResult(const std::string &browserId, int requestId,
                                                SessionsResult result) {
  auto it = findById(browserId);
  if (it == m_browsers.end() || it->pendingSessionsRequest != requestId) return;
  it->pendingSessionsRequest.reset();
  if (!result) {
    emit sessionsChanged();
    return;
  }
  it->sessions = *result | std::views::transform([&](ipc_gen::BrowserSessionEntryInfo &info) {
    auto s = BrowserSessionEntry(std::move(info));
    s.browserId = browserId;
    return s;
  }) | std::ranges::to<std::vector>();
  emit sessionsChanged();
}

void BrowserExtensionService::setReadingListResult(const std::string &browserId, int requestId,
                                                   ReadingListResult result) {
  auto it = findById(browserId);
  if (it == m_browsers.end() || it->pendingReadingListRequest != requestId) return;
  it->pendingReadingListRequest.reset();
  if (!result) {
    emit readingListChanged();
    return;
  }
  it->readingList = *result | std::views::transform([&](ipc_gen::BrowserReadingListItemInfo &info) {
    auto r = BrowserReadingListItem(std::move(info));
    r.browserId = browserId;
    return r;
  }) | std::ranges::to<std::vector>();
  emit readingListChanged();
}

void BrowserExtensionService::setMediaResult(const std::string &browserId, int requestId,
                                             MediaResult result) {
  auto it = findById(browserId);
  if (it == m_browsers.end() || it->pendingMediaRequest != requestId) return;
  it->pendingMediaRequest.reset();
  if (!result) {
    emit mediaChanged();
    return;
  }
  setMediaSessionsPush(browserId, *result);
}

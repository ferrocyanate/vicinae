#include "builtins/browser/browser-tabs-view-host.hpp"
#include "builtins/browser/browser-extension.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "builtins/browser/lucky-resolver.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include "ui/views/view-utils.hpp"
#include <QJsonObject>
#include <QKeyEvent>
#include <QSet>
#include <algorithm>
#include <ranges>
#include <set>
#include <unordered_map>

using namespace vicinae::browser;
using namespace vicinae::browser_ui;

namespace {

constexpr QStringView ALL_BROWSERS_SCOPE = u"browser:all";
constexpr QStringView ALL_WINDOWS_SCOPE = u"window:all";
constexpr QStringView BROWSER_SCOPE_PREFIX = u"browser:";
constexpr QStringView BROWSER_ALL_SUFFIX = u":all";
constexpr QStringView WINDOW_SCOPE_PREFIX = u"window:";
constexpr QStringView SEARCH_MODE_STORAGE_KEY = u"switchTabsSearchMode";
constexpr QStringView COLLAPSE_GROUPS_STORAGE_KEY = u"switchTabsCollapsed";
constexpr QStringView BROWSER_SCOPE_STORAGE_KEY = u"switchTabsBrowserScope";
constexpr QStringView WINDOW_SCOPE_STORAGE_KEY = u"switchTabsWindowScope";
constexpr QStringView WINDOW_FILTERS_STORAGE_KEY = u"switchTabsWindowFilters";

QString formatWindowLabel(const BrowserExtensionService::BrowserWindow &w, int ordinal,
                          bool includeTabHint) {
  QString title =
      (w.windowType == "popup") ? QCoreApplication::translate("BrowserTabsViewHost", "Popup #%1").arg(ordinal)
                                : QCoreApplication::translate("BrowserTabsViewHost", "Window %1").arg(ordinal);
  if (w.focused) { title += QCoreApplication::translate("BrowserTabsViewHost", " (Active)"); }
  if (includeTabHint && w.activeTabTitle && !w.activeTabTitle->empty()) {
    const QString tabHint = QString::fromStdString(*w.activeTabTitle).simplified();
    if (!tabHint.isEmpty()) { title += QStringLiteral(" • %1").arg(tabHint); }
  }
  return title;
}

} // namespace

QUrl BrowserTabsViewHost::qmlComponentUrl() const { return qml::componentUrl(u"BrowserTabsView"); }

QUrl BrowserTabsViewHost::qmlSearchAccessoryUrl() const {
  return qml::componentUrl(u"BrowserScopeFilterAccessory");
}

QVariantMap BrowserTabsViewHost::qmlProperties() {
  return {{QStringLiteral("host"), QVariant::fromValue(this)}};
}

bool BrowserTabsViewHost::showScopeAccessory() const { return true; }

void BrowserTabsViewHost::initialize() {
  BaseView::initialize();
  initModel();

  attachSources({&m_tabsSection});

  auto *browser = context()->services->browserExtension();

  if (const auto savedMode = command()->storage().getItem(SEARCH_MODE_STORAGE_KEY.toString());
      savedMode.isString()) {
    m_searchMode =
        (savedMode.toString() == QLatin1String("filter")) ? SearchMode::Filter : SearchMode::WebSearch;
  } else {
    m_searchMode = SearchMode::WebSearch;
  }

  if (const auto savedCollapsed = command()->storage().getItem(COLLAPSE_GROUPS_STORAGE_KEY.toString());
      savedCollapsed.isBool()) {
    m_collapseGroups = savedCollapsed.toBool();
    m_explicitExpandGroups = !m_collapseGroups;
  } else {
    m_collapseGroups = false;
    m_explicitExpandGroups = false;
  }

  if (const auto savedFilters = command()->storage().getItem(WINDOW_FILTERS_STORAGE_KEY.toString());
      savedFilters.isObject()) {
    const QJsonObject obj = savedFilters.toObject();
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
      if (it.value().isDouble()) {
        m_windowFilters[it.key().toStdString()] = it.value().toInt(ALL_WINDOWS_SENTINEL);
      }
    }
  }

  if (const auto savedBrowser = command()->storage().getItem(BROWSER_SCOPE_STORAGE_KEY.toString());
      savedBrowser.isString()) {
    m_selectedBrowserId = savedBrowser.toString().toStdString();
  }
  if (const auto savedWin = command()->storage().getItem(WINDOW_SCOPE_STORAGE_KEY.toString());
      savedWin.isString()) {
    const QString winVal = savedWin.toString();
    if (winVal == ALL_WINDOWS_SCOPE) {
      m_selectedWindowId.reset();
      m_selectedWindowBrowserId.reset();
    } else if (const qsizetype sep = winVal.lastIndexOf(u':'); sep > 0) {
      bool ok = false;
      const int wid = winVal.mid(sep + 1).toInt(&ok);
      if (ok) {
        m_selectedWindowBrowserId = winVal.left(sep).toStdString();
        m_selectedWindowId = wid;
        if (m_windowFilters.find(*m_selectedWindowBrowserId) == m_windowFilters.end()) {
          m_windowFilters[*m_selectedWindowBrowserId] = wid;
        }
      }
    } else {
      bool ok = false;
      const int wid = winVal.toInt(&ok);
      if (ok) { m_selectedWindowId = wid; }
    }
  }

  auto syncTabCallbacks = [this]() {
    BrowserTabActionOptions opts;
    opts.onToggleCollapseGroups = [this]() { toggleCollapseGroups(); };
    opts.onAfterTabAction = [this]() {
      if (!m_currentQuery.isEmpty()) clearSearchText();
    };
    opts.appendHubNavActions = [this](ActionPanelState *panel) {
      appendHubNavigationActions(panel, makeHubCallbacks());
    };
    m_tabsSection.setTabActionOptions(opts);

    m_groupsSection.setOnToggleCollapse([this]() { toggleCollapseGroups(); });
    m_groupsSection.setAppendHubNavActions(opts.appendHubNavActions);
    m_webSection.setOnFillQuery([this](const QString &q) { setSearchText(q); });
    m_webSection.setOnAfterOpen([this]() {
      if (!m_currentQuery.isEmpty()) clearSearchText();
    });
  };
  syncTabCallbacks();

  m_mediaTimer.setInterval(1000);
  connect(&m_mediaTimer, &QTimer::timeout, this, [this]() {
    if (m_isViewActive && context()->navigation->isWindowOpened()) { model()->refreshVisibleAccessories(); }
  });
  connect(context()->navigation.get(), &NavigationController::windowVisiblityChanged, this,
          [this](bool visible) {
    updateMediaTimer();
    if (visible && m_isViewActive) {
      context()->services->browserExtension()->fetchMediaSessions();
      model()->refreshVisibleAccessories();
    }
  });

  m_reloadTimer.setSingleShot(true);
  m_reloadTimer.setInterval(16);
  connect(&m_reloadTimer, &QTimer::timeout, this, [this]() { reload(true); });

  connect(browser, &BrowserExtensionService::tabsChanged, this, &BrowserTabsViewHost::scheduleReload);
  connect(browser, &BrowserExtensionService::windowsChanged, this, &BrowserTabsViewHost::scheduleReload);
  connect(browser, &BrowserExtensionService::tabGroupsChanged, this, &BrowserTabsViewHost::scheduleReload);
  connect(browser, &BrowserExtensionService::mediaChanged, this, &BrowserTabsViewHost::scheduleReload);
  connect(browser, &BrowserExtensionService::browsersChanged, this, [this]() {
    m_reloadTimer.stop();
    reload(true);
  });
  connect(browser, &BrowserExtensionService::preferencesChanged, this, [this]() {
    emit emptyStateChanged();
    m_reloadTimer.stop();
    reload(true);
  });

  connect(&m_suggestClient, &WebSuggestClient::suggestionsReady, this,
          [this](const QString &q, const std::vector<WebSuggestion> &suggestions) {
            if (m_searchMode == SearchMode::WebSearch && q == m_currentQuery.trimmed()) {
              m_lastSuggestions = suggestions;
              syncSections(suggestions, !m_currentQuery.trimmed().isEmpty());
            }
          });

  updatePlaceholder();
}

void BrowserTabsViewHost::loadInitialData() {
  m_isViewActive = true;
  m_reloadTimer.stop();
  auto *browser = context()->services->browserExtension();
  browser->fetchMediaSessions();
  browser->fetchBookmarks();
  if (m_searchMode == SearchMode::WebSearch) prewarmGoogleLucky(browser);
  reload(false);
}

void BrowserTabsViewHost::onReactivated() {
  ListViewHost::onReactivated();
  m_isViewActive = true;
  m_reloadTimer.stop();
  auto *browser = context()->services->browserExtension();
  browser->fetchMediaSessions();
  browser->fetchBookmarks();
  if (m_searchMode == SearchMode::WebSearch) prewarmGoogleLucky(browser);
  reload(true);
}

void BrowserTabsViewHost::onActivate() {
  m_isViewActive = true;
  updateMediaTimer();
  if (m_searchMode == SearchMode::WebSearch) prewarmGoogleLucky(context()->services->browserExtension());
  model()->refreshVisibleAccessories();
}

void BrowserTabsViewHost::onDeactivate() {
  m_isViewActive = false;
  m_reloadTimer.stop();
  cancelGoogleLuckyPrefetch();
  updateMediaTimer();
}

void BrowserTabsViewHost::beforePop() {
  ListViewHost::beforePop();
  m_isViewActive = false;
  m_reloadTimer.stop();
  m_mediaTimer.stop();
  cancelGoogleLuckyPrefetch();
}

void BrowserTabsViewHost::attachSources(const std::vector<SectionSource *> &sources) {
  if (sources == m_attachedSources) return;
  model()->clearSources();
  for (auto *src : sources) {
    model()->addSource(src);
  }
  m_attachedSources = sources;
}

void BrowserTabsViewHost::detachAllSources() {
  if (m_attachedSources.empty()) return;
  model()->clearSources();
  m_attachedSources.clear();
}

void BrowserTabsViewHost::updateMediaTimer() {
  const bool shouldRun = m_isViewActive && m_hasActiveUnpausedMedia && context() && context()->navigation &&
                         context()->navigation->isWindowOpened();
  if (shouldRun) {
    if (!m_mediaTimer.isActive()) m_mediaTimer.start();
  } else {
    if (m_mediaTimer.isActive()) m_mediaTimer.stop();
  }
}

bool BrowserTabsViewHost::inputFilter(QKeyEvent *event) {
  if (handleSearchAndClearKeyPress(
          event, true, m_currentQuery,
          m_searchMode == SearchMode::Filter ? tr("Filter cleared") : tr("Search cleared"),
          [this]() { toggleSearchMode(); }, [this]() { clearSearchWithToast(); })) {
    return true;
  }

  if (event && event->type() == QEvent::KeyPress && !event->isAutoRepeat()) {
    const Keyboard::KeyPress press(*event);
    const auto *reg = BrowserShortcutsRegistry::instance();
    if (const auto winSc = reg->shortcutFor(BrowserShortcutId::HubCycleWindow);
        winSc && press.matches(*winSc)) {
      if (cycleableWindowTargets().size() > 1) {
        cycleWindow();
        return true;
      }
    }
    if (const auto browserSc = reg->shortcutFor(BrowserShortcutId::HubCycleBrowser);
        browserSc && press.matches(*browserSc)) {
      if (context()->services->browserExtension()->browsers().size() > 1) {
        cycleBrowser();
        return true;
      }
    }
  }

  return ListViewHost::inputFilter(event);
}

void BrowserTabsViewHost::toggleSearchMode() {
  m_searchMode = (m_searchMode == SearchMode::Filter) ? SearchMode::WebSearch : SearchMode::Filter;
  command()->storage().setItem(SEARCH_MODE_STORAGE_KEY.toString(), m_searchMode == SearchMode::Filter
                                                                       ? QStringLiteral("filter")
                                                                       : QStringLiteral("search"));
  m_lastSuggestions.clear();

  const bool nextOnboarding = (m_searchMode == SearchMode::WebSearch && !m_currentQuery.isEmpty() &&
                               m_currentQuery.trimmed().isEmpty());
  if (nextOnboarding != m_isLuckyOnboarding) { m_isLuckyOnboarding = nextOnboarding; }

  updatePlaceholder();
  emit emptyStateChanged();
  context()->services->toastService()->success(m_searchMode == SearchMode::Filter
                                                   ? tr("Switched to Filter Mode")
                                                   : tr("Switched to Web Search Mode"));

  if (m_searchMode == SearchMode::WebSearch) {
    prewarmGoogleLucky(context()->services->browserExtension());
    updateGoogleLuckyQueryPrefetch(context()->services->browserExtension(), effectiveBrowserId(),
                                   m_currentQuery);
  } else {
    cancelGoogleLuckyPrefetch();
  }

  if (m_searchMode == SearchMode::WebSearch && !m_currentQuery.trimmed().isEmpty()) {
    m_suggestClient.requestSuggestions(m_currentQuery);
  } else {
    m_suggestClient.clear();
  }

  m_reloadTimer.stop();
  syncSections(m_lastSuggestions, false);
  if (model()->rowCount() == 0) { setActions(emptyActionPanel()); }
  if (auto *nav = context() ? context()->navigation.get() : nullptr) {
    nav->requestVisualEffect(
        QStringLiteral("bang"),
        m_searchMode == SearchMode::WebSearch
            ? browserIconImage(BrowserIconId::WebSearch, true)
            : ImageURL(BuiltinIcon::AppWindowSidebarLeft).setBackgroundTint(SemanticColor::Red));
  }
}

void BrowserTabsViewHost::clearSearchWithToast() {
  const bool hadText = !m_currentQuery.isEmpty();
  clearSearchText();
  if (hadText) {
    context()->services->toastService()->success(m_searchMode == SearchMode::Filter ? tr("Filter cleared")
                                                                                    : tr("Search cleared"));
  }
}

void BrowserTabsViewHost::toggleCollapseGroups() {
  m_collapseGroups = !m_collapseGroups;
  m_explicitExpandGroups = !m_collapseGroups;
  command()->storage().setItem(COLLAPSE_GROUPS_STORAGE_KEY.toString(), m_collapseGroups);
  context()->services->toastService()->success(m_collapseGroups ? tr("Tab groups collapsed")
                                                                : tr("Tab groups expanded"));
  m_reloadTimer.stop();
  syncSections(m_lastSuggestions, true);
}

std::string BrowserTabsViewHost::effectiveBrowserId() const {
  const auto *service = context()->services->browserExtension();
  if (!m_selectedBrowserId.empty() && service->browser(m_selectedBrowserId)) { return m_selectedBrowserId; }
  if (const auto pref = service->preferredBrowserId()) { return *pref; }
  return {};
}

QString BrowserTabsViewHost::effectiveBrowserName() const {
  const auto *service = context()->services->browserExtension();
  const auto id = effectiveBrowserId();
  if (const auto *b = service->browser(id)) { return QString::fromStdString(b->name); }
  return tr("Browser");
}

QString BrowserTabsViewHost::scopeLabel() const {
  const auto *service = context()->services->browserExtension();
  const bool allowAllWindows = service->preferences().includeAllWindows;

  const std::string displayBrowserId =
      m_selectedWindowId && m_selectedWindowBrowserId && !m_selectedWindowBrowserId->empty()
          ? *m_selectedWindowBrowserId
          : m_selectedBrowserId;

  if (displayBrowserId.empty()) { return tr("All Browsers"); }

  QString base = tr("Browser");
  if (const auto *b = service->browser(displayBrowserId)) { base = QString::fromStdString(b->name); }

  std::vector<BrowserExtensionService::BrowserWindow> browserWindows;
  for (const auto &w : service->windows()) {
    if (w.browserId == displayBrowserId) browserWindows.push_back(w);
  }
  std::ranges::sort(browserWindows, [](const auto &a, const auto &b) { return a.id < b.id; });

  if (m_selectedWindowId) {
    if (!allowAllWindows && browserWindows.size() <= 1) { return base; }
    for (int i = 0; std::cmp_less(i, browserWindows.size()); ++i) {
      if (browserWindows[i].id == *m_selectedWindowId) {
        return (browserWindows[i].windowType == "popup") ? tr("%1 • Popup #%2").arg(base).arg(i + 1)
                                                       : tr("%1 • Window %2").arg(base).arg(i + 1);
      }
    }
    return tr("%1 • Window %2").arg(base).arg(*m_selectedWindowId);
  }

  if (allowAllWindows && browserWindows.size() > 1) { return tr("%1 • All Windows").arg(base); }
  if (allowAllWindows && browserWindows.size() == 1) { return tr("%1 • All Windows").arg(base); }
  return base;
}

void BrowserTabsViewHost::updatePlaceholder() {
  const QString scope = scopeLabel();
  if (m_searchMode == SearchMode::WebSearch) {
    if (m_currentQuery.startsWith(u' ')) {
      setSearchPlaceholderText(tr("Lucky Search | %1").arg(scope));
    } else {
      setSearchPlaceholderText(tr("Web Search | %1").arg(scope));
    }
  } else {
    setSearchPlaceholderText(tr("Filter Tabs | %1").arg(scope));
  }
}

void BrowserTabsViewHost::textChanged(const QString &text) {
  const bool wasLuckyLeading = (m_searchMode == SearchMode::WebSearch) && m_currentQuery.startsWith(u' ');
  m_currentQuery = text;
  const bool nextLuckyOnboarding =
      (m_searchMode == SearchMode::WebSearch && !text.isEmpty() && text.trimmed().isEmpty());
  const bool nextLuckyLeading = (m_searchMode == SearchMode::WebSearch) && text.startsWith(u' ');
  const bool nextExplicitBang =
      (m_searchMode == SearchMode::WebSearch) && text.trimmed().startsWith(u'!');
  const bool enteredBang = (nextLuckyLeading && !wasLuckyLeading) || (nextExplicitBang && !m_wasExplicitBang);
  m_wasExplicitBang = nextExplicitBang;

  if (nextLuckyOnboarding != m_isLuckyOnboarding) {
    m_isLuckyOnboarding = nextLuckyOnboarding;
    emit emptyStateChanged();
  }

  if (enteredBang) {
    if (auto *nav = context() ? context()->navigation.get() : nullptr) {
      nav->requestVisualEffect(QStringLiteral("bang"),
                               browserIconImage(nextLuckyLeading ? BrowserIconId::LuckySearch
                                                                 : BrowserIconId::WebOpenUrl,
                                                true));
    }
  }

  updatePlaceholder();

  if (m_searchMode == SearchMode::WebSearch) {
    prewarmGoogleLucky(context()->services->browserExtension());
    updateGoogleLuckyQueryPrefetch(context()->services->browserExtension(), effectiveBrowserId(), text);
  } else {
    cancelGoogleLuckyPrefetch();
  }

  if (m_searchMode == SearchMode::WebSearch && !text.trimmed().isEmpty()) {
    const QString trimmed = text.trimmed();
    std::vector<WebSuggestion> prefixMatches;
    for (const auto &s : m_lastSuggestions) {
      if (s.text.contains(trimmed, Qt::CaseInsensitive)) prefixMatches.push_back(s);
    }
    m_reloadTimer.stop();
    syncSections(prefixMatches, false);
    m_suggestClient.requestSuggestions(text);
  } else {
    m_lastSuggestions.clear();
    m_suggestClient.clear();
    m_reloadTimer.stop();
    syncSections({}, false);
  }
}

std::vector<BrowserTabsViewHost::WindowTarget> BrowserTabsViewHost::cycleableWindowTargets() const {
  if (m_selectedBrowserId.empty()) return {};
  const auto *service = context()->services->browserExtension();
  std::vector<WindowTarget> targets;
  for (const auto &w : service->windows()) {
    if (w.browserId == m_selectedBrowserId) { targets.push_back({.browserId = w.browserId, .windowId = w.id}); }
  }
  std::ranges::sort(targets, [](const auto &a, const auto &b) { return a.windowId < b.windowId; });
  return targets;
}

void BrowserTabsViewHost::saveScopeSelection() {
  if (!command()) return;
  command()->storage().setItem(BROWSER_SCOPE_STORAGE_KEY.toString(),
                               QString::fromStdString(m_selectedBrowserId));
  QJsonObject filtersObj;
  for (const auto &[bId, wId] : m_windowFilters) {
    filtersObj.insert(QString::fromStdString(bId), wId);
  }
  command()->storage().setItem(WINDOW_FILTERS_STORAGE_KEY.toString(), filtersObj);
  if (m_selectedWindowId) {
    const std::string bId = m_selectedWindowBrowserId.value_or(
        m_selectedBrowserId.empty() ? effectiveBrowserId() : m_selectedBrowserId);
    command()->storage().setItem(WINDOW_SCOPE_STORAGE_KEY.toString(),
                                 QStringLiteral("%1:%2").arg(QString::fromStdString(bId)).arg(*m_selectedWindowId));
  } else {
    command()->storage().setItem(WINDOW_SCOPE_STORAGE_KEY.toString(), ALL_WINDOWS_SCOPE.toString());
  }
}

void BrowserTabsViewHost::cycleBrowser() {
  const auto *service = context()->services->browserExtension();
  const auto browsers = service->browsers();
  if (browsers.size() <= 1) return;

  const bool allowAll = service->preferences().includeAllWindows;
  std::vector<std::string> cycleOrder;
  cycleOrder.reserve(browsers.size() + 1);
  if (allowAll) cycleOrder.emplace_back();
  for (const auto &b : browsers) {
    cycleOrder.push_back(b.id);
  }

  auto it = std::ranges::find(cycleOrder, m_selectedBrowserId);
  if (it == cycleOrder.end() || std::next(it) == cycleOrder.end()) {
    m_selectedBrowserId = cycleOrder.front();
  } else {
    m_selectedBrowserId = *std::next(it);
  }

  m_selectedWindowId.reset();
  m_selectedWindowBrowserId.reset();

  if (!m_selectedBrowserId.empty()) {
    if (auto wIt = m_windowFilters.find(m_selectedBrowserId);
        wIt != m_windowFilters.end() && wIt->second >= 0) {
      m_selectedWindowId = wIt->second;
      m_selectedWindowBrowserId = m_selectedBrowserId;
    }
  }

  m_reloadTimer.stop();
  rebuildScopeModel();
  saveScopeSelection();
  updatePlaceholder();
  syncSections(m_lastSuggestions, false);
  context()->services->toastService()->success(tr("Switched to %1").arg(scopeLabel()));
}

void BrowserTabsViewHost::cycleWindow() {
  const auto *service = context()->services->browserExtension();
  auto targets = cycleableWindowTargets();
  if (targets.size() <= 1) return;

  const bool allowAllWindows = service->preferences().includeAllWindows;
  if (!m_selectedWindowId) {
    m_selectedWindowBrowserId = targets.front().browserId;
    m_selectedWindowId = targets.front().windowId;
  } else {
    auto it = std::ranges::find_if(targets, [&](const WindowTarget &t) {
      return t.windowId == *m_selectedWindowId && t.browserId == m_selectedBrowserId;
    });
    if (it == targets.end() || std::next(it) == targets.end()) {
      if (allowAllWindows) {
        m_selectedWindowId.reset();
        m_selectedWindowBrowserId.reset();
      } else {
        m_selectedWindowBrowserId = targets.front().browserId;
        m_selectedWindowId = targets.front().windowId;
      }
    } else {
      const auto &next = *std::next(it);
      m_selectedWindowBrowserId = next.browserId;
      m_selectedWindowId = next.windowId;
    }
  }

  if (!m_selectedBrowserId.empty()) {
    m_windowFilters[m_selectedBrowserId] = m_selectedWindowId.value_or(ALL_WINDOWS_SENTINEL);
  }

  m_reloadTimer.stop();
  rebuildScopeModel();
  saveScopeSelection();
  updatePlaceholder();
  syncSections(m_lastSuggestions, false);
  context()->services->toastService()->success(tr("Switched to %1").arg(scopeLabel()));
}

void BrowserTabsViewHost::setScopeFilter(const QString &id) {
  const bool allowAllWindows = context()->services->browserExtension()->preferences().includeAllWindows;

  if (id == ALL_BROWSERS_SCOPE) {
    m_selectedBrowserId.clear();
    m_selectedWindowId.reset();
    m_selectedWindowBrowserId.reset();
  } else if (id == ALL_WINDOWS_SCOPE) {
    m_selectedWindowId.reset();
    m_selectedWindowBrowserId.reset();
    if (!m_selectedBrowserId.empty() && allowAllWindows) {
      m_windowFilters[m_selectedBrowserId] = ALL_WINDOWS_SENTINEL;
    }
  } else if (id.startsWith(BROWSER_SCOPE_PREFIX)) {
    QString bIdStr = id.mid(BROWSER_SCOPE_PREFIX.size());
    if (bIdStr.endsWith(BROWSER_ALL_SUFFIX)) bIdStr.chop(BROWSER_ALL_SUFFIX.size());
    m_selectedBrowserId = bIdStr.toStdString();
    m_selectedWindowId.reset();
    m_selectedWindowBrowserId.reset();
    if (!m_selectedBrowserId.empty()) { m_windowFilters[m_selectedBrowserId] = ALL_WINDOWS_SENTINEL; }
  } else if (id.startsWith(WINDOW_SCOPE_PREFIX)) {
    const QString rest = id.mid(WINDOW_SCOPE_PREFIX.size());
    const qsizetype sep = rest.lastIndexOf(u':');
    if (sep > 0) {
      m_selectedBrowserId = rest.left(sep).toStdString();
      m_selectedWindowBrowserId = m_selectedBrowserId;
      bool ok = false;
      const int wid = rest.mid(sep + 1).toInt(&ok);
      if (ok) {
        m_selectedWindowId = wid;
        m_windowFilters[m_selectedBrowserId] = wid;
      }
    }
  }

  m_reloadTimer.stop();
  rebuildScopeModel();
  saveScopeSelection();
  updatePlaceholder();
  syncSections(m_lastSuggestions, false);
}

void BrowserTabsViewHost::rebuildScopeModel() {
  const auto *service = context()->services->browserExtension();
  const auto browsers = service->browsers();
  const auto allWindows = service->windows();
  const bool allowAllWindows = service->preferences().includeAllWindows;

  std::unordered_map<std::string, std::vector<BrowserExtensionService::BrowserWindow>> windowsByBrowser;
  for (const auto &w : allWindows) {
    windowsByBrowser[w.browserId].push_back(w);
  }
  for (auto &[_, wins] : windowsByBrowser) {
    std::ranges::sort(wins, [](const auto &a, const auto &b) { return a.id < b.id; });
  }

  if (browsers.empty()) {
    m_selectedBrowserId.clear();
    m_selectedWindowId.reset();
    m_selectedWindowBrowserId.reset();
  } else {
    if (!m_selectedBrowserId.empty() && !service->browser(m_selectedBrowserId)) {
      m_selectedBrowserId.clear();
      m_selectedWindowId.reset();
      m_selectedWindowBrowserId.reset();
    }

    if (browsers.size() == 1) {
      m_selectedBrowserId = browsers.front().id;
    } else if (m_selectedBrowserId.empty() && !allowAllWindows) {
      m_selectedBrowserId = effectiveBrowserId();
      if (m_selectedBrowserId.empty()) m_selectedBrowserId = browsers.front().id;
    }

    if (!m_selectedBrowserId.empty()) {
      const auto &wins = windowsByBrowser[m_selectedBrowserId];

      // Restore per-browser remembered window if switching browser or normalizing state
      if (m_selectedWindowId && m_selectedWindowBrowserId &&
          *m_selectedWindowBrowserId != m_selectedBrowserId) {
        m_selectedWindowId.reset();
        m_selectedWindowBrowserId.reset();
      }
      if (!m_selectedWindowId) {
        if (auto fIt = m_windowFilters.find(m_selectedBrowserId);
            fIt != m_windowFilters.end() && fIt->second >= 0) {
          m_selectedWindowId = fIt->second;
          m_selectedWindowBrowserId = m_selectedBrowserId;
        }
      }

      if (m_selectedWindowId) {
        const bool exists = std::ranges::any_of(
            wins, [&](const auto &w) { return w.id == *m_selectedWindowId; });
        if (!exists) {
          m_selectedWindowId.reset();
          m_selectedWindowBrowserId.reset();
          if (allowAllWindows && wins.size() > 1) {
            m_windowFilters[m_selectedBrowserId] = ALL_WINDOWS_SENTINEL;
          }
        }
      }

      if (!m_selectedWindowId && !wins.empty()) {
        const bool rememberedAll =
            allowAllWindows &&
            m_windowFilters.contains(m_selectedBrowserId) &&
            m_windowFilters.at(m_selectedBrowserId) == ALL_WINDOWS_SENTINEL;
        if (!allowAllWindows || !rememberedAll) {
          if (!allowAllWindows) {
            const auto focusedIt =
                std::ranges::find_if(wins, [](const auto &w) { return w.focused; });
            const auto &picked = (focusedIt != wins.end()) ? *focusedIt : wins.front();
            m_selectedWindowId = picked.id;
            m_selectedWindowBrowserId = picked.browserId;
          }
        }
      }

      if (m_selectedWindowId) {
        m_selectedWindowBrowserId = m_selectedBrowserId;
        m_windowFilters[m_selectedBrowserId] = *m_selectedWindowId;
      } else if (allowAllWindows) {
        m_selectedWindowBrowserId.reset();
        m_windowFilters[m_selectedBrowserId] = ALL_WINDOWS_SENTINEL;
      }
    } else {
      // All Browsers active
      m_selectedWindowId.reset();
      m_selectedWindowBrowserId.reset();
    }
  }

  QVariantList sections;

  if (browsers.size() > 1 && allowAllWindows) {
    QVariantList allItems;
    allItems.push_back(QVariantMap{
        {QStringLiteral("id"), ALL_BROWSERS_SCOPE.toString()},
        {QStringLiteral("title"), tr("All Browsers")},
        {QStringLiteral("displayName"), tr("All Browsers")},
    });
    sections.push_back(QVariantMap{
        {QStringLiteral("title"), QString()},
        {QStringLiteral("items"), allItems},
    });
  }

  for (const auto &b : browsers) {
    const QString bName = QString::fromStdString(b.name);
    const QString bIdQt = QString::fromStdString(b.id);
    const auto &wins = windowsByBrowser[b.id];

    QVariantList bItems;
    QString sectionTitle;

    if (wins.empty()) {
      bItems.push_back(QVariantMap{
          {QStringLiteral("id"), QStringLiteral("browser:%1:all").arg(bIdQt)},
          {QStringLiteral("title"), bName},
          {QStringLiteral("displayName"), bName},
      });
    } else if (wins.size() == 1 && !allowAllWindows) {
      const auto &w = wins.front();
      bItems.push_back(QVariantMap{
          {QStringLiteral("id"), QStringLiteral("window:%1:%2").arg(bIdQt).arg(w.id)},
          {QStringLiteral("title"), bName},
          {QStringLiteral("displayName"), bName},
      });
    } else {
      sectionTitle = bName;
      if (allowAllWindows) {
        bItems.push_back(QVariantMap{
            {QStringLiteral("id"), QStringLiteral("browser:%1:all").arg(bIdQt)},
            {QStringLiteral("title"), tr("All Windows")},
            {QStringLiteral("displayName"),
             browsers.size() == 1 ? tr("All Windows") : tr("%1 • All Windows").arg(bName)},
        });
      }
      for (int i = 0; std::cmp_less(i, wins.size()); ++i) {
        const auto &w = wins[i];
        const QString winShort = (w.windowType == "popup") ? tr("Popup #%1").arg(i + 1)
                                                           : tr("Window %1").arg(i + 1);
        bItems.push_back(QVariantMap{
            {QStringLiteral("id"), QStringLiteral("window:%1:%2").arg(bIdQt).arg(w.id)},
            {QStringLiteral("title"), formatWindowLabel(w, i + 1, true)},
            {QStringLiteral("displayName"),
             browsers.size() == 1 ? winShort : QStringLiteral("%1 • %2").arg(bName, winShort)},
        });
      }
    }

    sections.push_back(QVariantMap{
        {QStringLiteral("title"), sectionTitle},
        {QStringLiteral("items"), bItems},
    });
  }

  m_scopeFilterModel.setSections(sections);

  if (m_selectedBrowserId.empty()) {
    m_currentScopeId = ALL_BROWSERS_SCOPE.toString();
  } else if (m_selectedWindowId) {
    m_currentScopeId =
        QStringLiteral("window:%1:%2").arg(QString::fromStdString(m_selectedBrowserId)).arg(*m_selectedWindowId);
  } else {
    m_currentScopeId = QStringLiteral("browser:%1:all").arg(QString::fromStdString(m_selectedBrowserId));
  }

  emit scopeChanged();
}

HubNavCallbacks BrowserTabsViewHost::makeHubCallbacks() const {
  const auto *service = context()->services->browserExtension();
  const auto browsers = service->browsers();
  const auto targets = cycleableWindowTargets();
  auto *self = const_cast<BrowserTabsViewHost *>(this);

  return HubNavCallbacks{
      .activeBrowserId = m_selectedBrowserId,
      .canCycleBrowser = browsers.size() > 1,
      .canCycleWindow = targets.size() > 1,
      .canToggleCollapse = true,
      .groupsCollapsed = m_collapseGroups,
      .canToggleSearchMode = true,
      .inWebSearchMode = (m_searchMode == SearchMode::WebSearch),
      .canClearSearch = !m_currentQuery.isEmpty(),
      .onCycleBrowser = [self]() { self->cycleBrowser(); },
      .onCycleWindow = [self]() { self->cycleWindow(); },
      .onToggleCollapseGroups = [self]() { self->toggleCollapseGroups(); },
      .onToggleSearchMode = [self]() { self->toggleSearchMode(); },
      .onClearSearch = [self]() { self->clearSearchWithToast(); },
  };
}

void BrowserTabsViewHost::scheduleReload() {
  if (!m_isViewActive) return;
  if (!m_reloadTimer.isActive()) m_reloadTimer.start();
}

void BrowserTabsViewHost::reload(bool preserveSelection) {
  rebuildScopeModel();
  updatePlaceholder();
  syncSections(m_lastSuggestions, preserveSelection);
}

void BrowserTabsViewHost::syncSections(const std::vector<WebSuggestion> &suggestions, bool preserveSelection) {
  const auto *service = context()->services->browserExtension();
  const auto &prefs = service->preferences();
  const auto hubCb = makeHubCallbacks();

  const bool restoreSelection = preserveSelection && !model()->awaitingData();
  const bool savedSelectFirst = model()->selectFirstOnReset();
  if (restoreSelection) model()->setSelectFirstOnReset(false);

  BrowserTabActionOptions tabOpts;
  tabOpts.onToggleCollapseGroups = [this]() { toggleCollapseGroups(); };
  tabOpts.onAfterTabAction = [this]() {
    if (!m_currentQuery.isEmpty()) clearSearchText();
  };
  tabOpts.appendHubNavActions = [this](ActionPanelState *panel) {
    appendHubNavigationActions(panel, makeHubCallbacks());
  };
  m_tabsSection.setTabActionOptions(tabOpts);
  m_groupsSection.setAppendHubNavActions(tabOpts.appendHubNavActions);
  m_webSection.setHubCallbacks(hubCb);
  m_webSection.setScope(effectiveBrowserId(), effectiveBrowserName(), m_selectedWindowId);

  const bool inWebSearch = (m_searchMode == SearchMode::WebSearch && !m_currentQuery.isEmpty());
  if (inWebSearch) {
    m_hasActiveUnpausedMedia = false;
    updateMediaTimer();

    if (m_attachedSources != std::vector<SectionSource *>{&m_webSection}) {
      detachAllSources();
      m_domainSections.clear();
      m_groupsSection.setItems({}, false);
      m_tabsSection.setItems({}, false);
      attachSources({&m_webSection});
    }

    if (m_currentQuery.trimmed().isEmpty()) {
      m_webSection.clear();
      emit emptyStateChanged();
      ListViewHost::textChanged(QString());
      setActions(emptyActionPanel());
    } else {
      m_webSection.setQueryAndSuggestions(m_currentQuery, suggestions);
      ListViewHost::textChanged(QString());
      if (restoreSelection && model()->rowCount() > 0) model()->refreshActionPanel();
    }

    if (restoreSelection) model()->setSelectFirstOnReset(savedSelectFirst);
    return;
  }

  m_webSection.clear();

  const auto browsers = service->browsers();
  const bool multiBrowser = browsers.size() > 1;

  std::unordered_map<std::string, QString> browserNames;
  for (const auto &b : browsers) {
    browserNames.emplace(b.id, QString::fromStdString(b.name));
  }

  std::unordered_map<std::string, BrowserExtensionService::BrowserMediaItem> mediaByKey;
  for (const auto &m : service->mediaSessions()) {
    mediaByKey.emplace(std::format("{}:{}", m.browserId, m.tabId), m);
  }

  std::unordered_map<std::string, BrowserExtensionService::BrowserWindow> windowByKey;
  for (const auto &w : service->windows()) {
    windowByKey.emplace(std::format("{}:{}", w.browserId, w.id), w);
  }

  std::vector<BrowserTabEntry> allTabs;
  struct GroupBucket {
    BrowserExtensionService::BrowserTabGroup group;
    QString browserName;
    std::vector<int> tabIds;
    QSet<QString> hosts;
    double maxLastAccessed = 0.0;
    bool hasCurrentTab = false;
  };
  std::unordered_map<std::string, GroupBucket> groupBuckets;

  const bool searching = !m_currentQuery.trimmed().isEmpty();

  // Identify the single highest-priority active tab (focused window first, otherwise highest lastAccessed
  // active tab) so the current tab is always at the top with a blue active dot.
  std::string currentTabKey;
  double bestActiveScore = -1.0;
  for (const auto &tab : service->tabs()) {
    if (!m_selectedBrowserId.empty() && tab.browserId != m_selectedBrowserId) continue;
    if (m_selectedWindowId &&
        (tab.windowId != *m_selectedWindowId ||
         (m_selectedWindowBrowserId && tab.browserId != *m_selectedWindowBrowserId))) {
      continue;
    }
    if (!tab.active) continue;

    bool isPopup = false;
    bool isWinFocused = false;
    if (auto wIt = windowByKey.find(std::format("{}:{}", tab.browserId, tab.windowId));
        wIt != windowByKey.end()) {
      isPopup = (wIt->second.windowType == "popup" || wIt->second.windowType == "panel" ||
                 wIt->second.windowType == "app");
      isWinFocused = wIt->second.focused;
    }
    if (isPopup && !isWinFocused) continue;

    const double score = (isWinFocused ? 1e18 : 0.0) + tab.lastAccessed;
    if (score > bestActiveScore) {
      bestActiveScore = score;
      currentTabKey = tab.runtimeKey();
    }
  }

  bool hasUnpausedTimedMedia = false;

  for (auto &tab : service->tabs()) {
    if (!m_selectedBrowserId.empty() && tab.browserId != m_selectedBrowserId) continue;
    if (m_selectedWindowId &&
        (tab.windowId != *m_selectedWindowId ||
         (m_selectedWindowBrowserId && tab.browserId != *m_selectedWindowBrowserId))) {
      continue;
    }

    BrowserTabEntry entry;
    entry.frecency = service->frecencyBoost(tab.url);
    entry.group = tab.groupId ? service->findTabGroup(tab.browserId, *tab.groupId) : std::nullopt;
    entry.showBrowserBadge = multiBrowser && m_selectedBrowserId.empty();
    entry.hostLower = tab.host().toLower();
    entry.isCurrentTab = (!currentTabKey.empty() && tab.runtimeKey() == currentTabKey);
    if (auto it = browserNames.find(tab.browserId); it != browserNames.end()) {
      entry.browserName = it->second;
    }
    if (auto mIt = mediaByKey.find(tab.runtimeKey()); mIt != mediaByKey.end()) {
      entry.media = mIt->second;
      if (!mIt->second.paused && mIt->second.duration > 0.0) hasUnpausedTimedMedia = true;
    }
    if (auto wIt = windowByKey.find(std::format("{}:{}", tab.browserId, tab.windowId));
        wIt != windowByKey.end()) {
      entry.window = wIt->second;
    }

    const bool foldGroup =
        entry.group && (m_collapseGroups || (entry.group->collapsed && !m_explicitExpandGroups));
    if (!searching && foldGroup) {
      const std::string gKey = entry.group->uniqueId();
      auto &bucket = groupBuckets[gKey];
      if (bucket.tabIds.empty()) {
        bucket.group = *entry.group;
        bucket.browserName = entry.browserName;
      }
      bucket.tabIds.push_back(tab.id);
      bucket.maxLastAccessed = std::max(bucket.maxLastAccessed, tab.lastAccessed);
      if (entry.isCurrentTab) bucket.hasCurrentTab = true;
      const QString h = tab.host();
      if (!h.isEmpty()) bucket.hosts.insert(h);
      continue;
    }

    entry.tab = std::move(tab);
    allTabs.emplace_back(std::move(entry));
  }

  m_hasActiveUnpausedMedia = hasUnpausedTimedMedia;
  updateMediaTimer();

  std::vector<BrowserCollapsedGroupEntry> collapsedGroups;
  collapsedGroups.reserve(groupBuckets.size());
  for (auto &[_, bucket] : groupBuckets) {
    QStringList hostList = bucket.hosts.values();
    hostList.sort(Qt::CaseInsensitive);
    if (hostList.size() > 3) {
      hostList = hostList.mid(0, 3);
      hostList.push_back(QStringLiteral("…"));
    }
    collapsedGroups.push_back({
        .group = std::move(bucket.group),
        .browserName = std::move(bucket.browserName),
        .hostsSummary = hostList.join(QStringLiteral(", ")),
        .tabIds = std::move(bucket.tabIds),
        .maxLastAccessed = bucket.maxLastAccessed,
        .hasCurrentTab = bucket.hasCurrentTab,
        .showBrowserBadge = multiBrowser && m_selectedBrowserId.empty(),
    });
  }

  if (prefs.groupByDomain) {
    struct DomainBucket {
      QString domainKey;
      QString displayHost;
      bool containsCurrentTab = false;
      double maxLastAccessed = 0.0;
      std::vector<BrowserTabEntry> tabs;
    };
    std::unordered_map<std::string, DomainBucket> byDomain;
    for (auto &entry : allTabs) {
      const QString key = entry.hostLower.isEmpty() ? QStringLiteral("browser") : entry.hostLower;
      const QString label = entry.tab.host().isEmpty() ? tr("Browser") : entry.tab.host();
      auto &b = byDomain[key.toStdString()];
      if (b.domainKey.isEmpty()) {
        b.domainKey = key;
        b.displayHost = label;
      }
      if (entry.isCurrentTab) b.containsCurrentTab = true;
      b.maxLastAccessed = std::max(b.maxLastAccessed, entry.sortLastAccessed());
      b.tabs.emplace_back(std::move(entry));
    }

    std::vector<DomainBucket> sortedDomains;
    sortedDomains.reserve(byDomain.size());
    for (auto &[_, bucket] : byDomain) {
      sortedDomains.emplace_back(std::move(bucket));
    }
    std::ranges::stable_sort(sortedDomains, [](const DomainBucket &a, const DomainBucket &b) {
      if (a.containsCurrentTab != b.containsCurrentTab) return a.containsCurrentTab;
      if (a.maxLastAccessed != b.maxLastAccessed) return a.maxLastAccessed > b.maxLastAccessed;
      return a.domainKey < b.domainKey;
    });

    detachAllSources();
    m_domainSections.clear();
    m_domainSections.reserve(sortedDomains.size());

    std::vector<SectionSource *> nextSources;
    nextSources.reserve(sortedDomains.size() + 1);

    for (auto &bucket : sortedDomains) {
      auto sec = std::make_unique<BrowserTabsSection>(BrowserTabsSection::Kind::Custom);
      sec->setCustomSectionName(QStringLiteral("%1 ({count})").arg(bucket.displayHost));
      sec->setTabActionOptions(tabOpts);
      sec->setItems(std::move(bucket.tabs), false);
      nextSources.push_back(sec.get());
      m_domainSections.emplace_back(std::move(sec));
    }

    if (!collapsedGroups.empty()) {
      m_groupsSection.setItems(std::move(collapsedGroups), false);
      nextSources.push_back(&m_groupsSection);
    } else {
      m_groupsSection.setItems({}, false);
    }

    attachSources(nextSources);
  } else {
    // Merge collapsed groups inline into Tabs section sorted by maxLastAccessed recency
    for (auto &cg : collapsedGroups) {
      const bool badge = cg.showBrowserBadge;
      const bool hasCurrent = cg.hasCurrentTab;
      const QString bName = cg.browserName;
      allTabs.push_back(BrowserTabEntry{
          .isCollapsedGroup = true,
          .collapsedGroup = std::move(cg),
          .browserName = bName,
          .isCurrentTab = hasCurrent,
          .showBrowserBadge = badge,
      });
    }

    if (m_attachedSources == std::vector<SectionSource *>{&m_tabsSection}) {
      m_domainSections.clear();
      m_groupsSection.setItems({}, false);
      m_tabsSection.setItems(std::move(allTabs), false);
    } else {
      detachAllSources();
      m_domainSections.clear();
      m_groupsSection.setItems({}, false);
      m_tabsSection.setItems(std::move(allTabs), false);
      attachSources({&m_tabsSection});
    }
  }

  ListViewHost::textChanged(m_currentQuery);
  if (restoreSelection) {
    model()->setSelectFirstOnReset(savedSelectFirst);
    if (model()->rowCount() > 0) model()->refreshActionPanel();
  }
  if (model()->rowCount() == 0) { setActions(emptyActionPanel()); }
}

QString BrowserTabsViewHost::emptyTitle() const {
  if (m_isLuckyOnboarding) return tr("I'm Feeling Lucky");
  if (m_searchMode == SearchMode::Filter && !m_currentQuery.trimmed().isEmpty()) {
    return tr("No matching tabs");
  }
  return tr("No tabs in scope");
}

QString BrowserTabsViewHost::emptyDescription() const {
  if (m_isLuckyOnboarding) { return tr("Type to search Google directly, bypassing local tabs."); }
  if (m_searchMode == SearchMode::Filter && !m_currentQuery.trimmed().isEmpty()) {
    return tr("Press / to switch to Web Search Mode, or ' to clear filter.");
  }
  return tr("Press / for Web Search, Shift+Space for Bookmarks, or Ctrl+Space for History.");
}

ImageUrl BrowserTabsViewHost::emptyIcon() const {
  if (m_isLuckyOnboarding) { return ImageUrl(browserIconImage(BrowserIconId::LuckySearch, true)); }
  return ImageUrl(browserIconImage(BrowserIconId::TabFallback, true));
}

std::unique_ptr<ActionPanelState> BrowserTabsViewHost::emptyActionPanel() {
  auto panel = std::make_unique<ListActionPanelState>();
  if (m_searchMode == SearchMode::Filter && !m_currentQuery.trimmed().isEmpty()) {
    auto *sec = panel->createSection();
    auto *webAct = new StaticAction(tr("Search Web for \"%1\"").arg(m_currentQuery.trimmed()),
                                    browserIconImage(BrowserIconId::WebSearch, true),
                                    [this](ApplicationContext *) { toggleSearchMode(); });
    webAct->setShortcut(Keyboard::Shortcut::enter());
    sec->addAction(webAct);
  }
  appendHubNavigationActions(panel.get(), makeHubCallbacks());
  return panel;
}

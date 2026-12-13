#include "builtins/browser/browser-hub-actions.hpp"
#include "actions/clipboard-actions.hpp"
#include "builtins/browser/browser-bookmarks-view-host.hpp"
#include "builtins/browser/browser-downloads-view-host.hpp"
#include "builtins/browser/browser-history-view-host.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-media-view-host.hpp"
#include "builtins/browser/browser-sessions-view-host.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "builtins/browser/browser-windows-view-host.hpp"
#include "builtins/browser/lucky-resolver.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include <QKeyEvent>
#include <algorithm>
#include <ranges>

using namespace vicinae::browser;
using namespace vicinae::browser_ui;

namespace vicinae::browser_ui {

std::function<void(const std::expected<void, std::string> &)>
makeToastCallback(ToastService *toast, QString errorPrefix, QString successMessage) {
  return [toast, errorPrefix = std::move(errorPrefix),
          successMessage = std::move(successMessage)](const std::expected<void, std::string> &res) {
    if (!toast) return;
    if (!res) {
      const QString err = QString::fromStdString(res.error());
      toast->failure(errorPrefix.isEmpty() ? err : QStringLiteral("%1: %2").arg(errorPrefix, err));
    } else if (!successMessage.isEmpty()) {
      toast->success(successMessage);
    }
  };
}

void openUrlOnServices(BrowserExtensionService *service, ToastService *toast,
                       const std::string &browserId, std::optional<int> windowId, const std::string &url,
                       UrlOpenTarget target,
                       const std::optional<BrowserExtensionService::BrowserTab> &targetTab) {
  if (!service) return;

  auto resolvedBrowserId = browserId;
  if (resolvedBrowserId.empty()) {
    if (auto pref = service->preferredBrowserId()) { resolvedBrowserId = *pref; }
  }
  if (resolvedBrowserId.empty()) {
    if (toast) toast->failure(QCoreApplication::translate("browser-hub", "No browser connected"));
    return;
  }

  auto failHandler = [toast](const std::string &err) {
    if (toast) toast->failure(QString::fromStdString(err));
  };

  if (target == UrlOpenTarget::CurrentTab) {
    std::optional<BrowserExtensionService::BrowserTab> active = targetTab;
    if (!active) {
      for (const auto &t : service->tabs()) {
        if (t.browserId == resolvedBrowserId && t.active && (!windowId || t.windowId == *windowId)) {
          active = t;
          break;
        }
      }
      if (!active) {
        for (const auto &t : service->tabs()) {
          if (t.browserId == resolvedBrowserId && t.active) {
            active = t;
            break;
          }
        }
      }
    }

    if (active) {
      service->navigateTab(active->browserId, active->id, url, true)
          .then(toast,
                makeToastCallback(toast, {}, QCoreApplication::translate("browser-hub", "Opened in current tab")));
      return;
    }
    target = UrlOpenTarget::NewTab;
  }

  if (target == UrlOpenTarget::FocusPopup) {
    service->createWindow(resolvedBrowserId, {url}, false, "popup", true)
        .then(toast, [toast, failHandler](const ipc_gen::Result<ipc_gen::BrowserWindowInfo>::Type &res) {
          if (!res)
            failHandler(res.error());
          else if (toast)
            toast->success(QCoreApplication::translate("browser-hub", "Opened in focus window"));
        });
    return;
  }

  const bool activeNewTab = (target != UrlOpenTarget::Background);
  service->createTab(resolvedBrowserId, url, windowId, activeNewTab)
      .then(toast, [toast, failHandler,
                    bg = !activeNewTab](const ipc_gen::Result<ipc_gen::BrowserTabInfo>::Type &res) {
        if (!res)
          failHandler(res.error());
        else if (bg && toast)
          toast->success(QCoreApplication::translate("browser-hub", "Opened in background"));
      });
}

void openUrlInConnectedBrowser(ApplicationContext *ctx, const std::string &browserId,
                               std::optional<int> windowId, const std::string &url, UrlOpenTarget target,
                               const std::optional<BrowserExtensionService::BrowserTab> &targetTab) {
  if (!ctx) return;
  auto *service = ctx->services->browserExtension();
  auto *toast = ctx->services->toastService();
  const bool shouldClose = (target != UrlOpenTarget::Background);

  if (isGoogleLuckyUrl(url)) {
    resolveAndOpenGoogleLucky(service, toast, browserId, windowId, url, target, targetTab);
    if (shouldClose) ctx->navigation->closeWindow({.clearRootSearch = true});
    return;
  }

  openUrlOnServices(service, toast, browserId, windowId, url, target, targetTab);
  if (shouldClose) ctx->navigation->closeWindow({.clearRootSearch = true});
}

void appendHubNavigationActions(ActionPanelState *panel, const HubNavCallbacks &cb) {
  if (!panel) return;
  auto *navSec = panel->createSection();
  const auto *reg = BrowserShortcutsRegistry::instance();
  using SId = BrowserShortcutId;

  if (cb.canToggleSearchMode && cb.onToggleSearchMode) {
    auto *act = new StaticAction(
        cb.inWebSearchMode ? QCoreApplication::translate("browser-hub", "Switch to Filter Mode")
                           : QCoreApplication::translate("browser-hub", "Switch to Web Search Mode"),
        BuiltinIcon::Switch, [fn = cb.onToggleSearchMode](ApplicationContext *) { fn(); });
    reg->apply(act, SId::HubToggleSearchMode);
    navSec->addAction(act);
  }

  if (cb.canClearSearch && cb.onClearSearch) {
    auto *act = new StaticAction(QCoreApplication::translate("browser-hub", "Clear Search"),
                                 BuiltinIcon::Xmark, [fn = cb.onClearSearch](ApplicationContext *) { fn(); });
    reg->apply(act, SId::HubClearSearch);
    navSec->addAction(act);
  }

  if (cb.canCycleBrowser && cb.onCycleBrowser) {
    auto *act =
        new StaticAction(QCoreApplication::translate("browser-hub", "Cycle Connected Browser"),
                         BuiltinIcon::SwitchWindows, [fn = cb.onCycleBrowser](ApplicationContext *) { fn(); });
    reg->apply(act, SId::HubCycleBrowser);
    navSec->addAction(act);
  }

  if (cb.canCycleWindow && cb.onCycleWindow) {
    auto *act =
        new StaticAction(QCoreApplication::translate("browser-hub", "Cycle Browser Window"),
                         BuiltinIcon::AppWindowList, [fn = cb.onCycleWindow](ApplicationContext *) { fn(); });
    reg->apply(act, SId::HubCycleWindow);
    navSec->addAction(act);
  }

  if (cb.canToggleCollapse && cb.onToggleCollapseGroups) {
    auto *act = new StaticAction(
        cb.groupsCollapsed ? QCoreApplication::translate("browser-hub", "Expand Tab Groups")
                           : QCoreApplication::translate("browser-hub", "Collapse Tab Groups"),
        BuiltinIcon::Layers, [fn = cb.onToggleCollapseGroups](ApplicationContext *) { fn(); });
    reg->apply(act, SId::HubToggleCollapse);
    navSec->addAction(act);
  }

  auto *historyAct =
      new StaticAction(QCoreApplication::translate("browser-hub", "Open Browser History"), BuiltinIcon::Clock,
                       [bId = cb.activeBrowserId](ApplicationContext *c) {
                         c->navigation->pushView(new BrowserHistoryViewHost(bId));
                       });
  reg->apply(historyAct, SId::HubOpenHistory);
  navSec->addAction(historyAct);

  auto *bookmarksAct =
      new StaticAction(QCoreApplication::translate("browser-hub", "Open Bookmarks"), BuiltinIcon::Book,
                       [bId = cb.activeBrowserId](ApplicationContext *c) {
                         c->navigation->pushView(new BrowserBookmarksViewHost(bId));
                       });
  reg->apply(bookmarksAct, SId::HubOpenBookmarks);
  navSec->addAction(bookmarksAct);

  auto *downloadsAct =
      new StaticAction(QCoreApplication::translate("browser-hub", "Open Downloads"), BuiltinIcon::Download,
                       [bId = cb.activeBrowserId](ApplicationContext *c) {
                         c->navigation->pushView(new BrowserDownloadsViewHost(bId));
                       });
  reg->apply(downloadsAct, SId::HubOpenDownloads);
  navSec->addAction(downloadsAct);

  auto *sessionsAct = new StaticAction(
      QCoreApplication::translate("browser-hub", "Open Recently Closed & Reading List"),
      BuiltinIcon::RotateAntiClockwise, [bId = cb.activeBrowserId](ApplicationContext *c) {
        c->navigation->pushView(new BrowserSessionsViewHost(bId));
      });
  reg->apply(sessionsAct, SId::HubOpenSessions);
  navSec->addAction(sessionsAct);

  auto *windowsAct = new StaticAction(
      QCoreApplication::translate("browser-hub", "Windows Overview..."), BuiltinIcon::AppWindow,
      [bId = cb.activeBrowserId](ApplicationContext *c) {
        c->navigation->pushView(new BrowserWindowsViewHost(bId));
      });
  reg->apply(windowsAct, SId::HubOpenWindowsOverview);
  navSec->addAction(windowsAct);

  auto *mediaAct = new StaticAction(
      QCoreApplication::translate("browser-hub", "Media Controls Overview..."), BuiltinIcon::Music,
      [bId = cb.activeBrowserId](ApplicationContext *c) {
        c->navigation->pushView(new BrowserMediaViewHost(bId));
      });
  reg->apply(mediaAct, SId::HubOpenMediaOverview);
  navSec->addAction(mediaAct);
}

bool handleSearchAndClearKeyPress(QKeyEvent *event, bool allowSlashToggle, const QString &currentQuery,
                                  const QString &clearToastText, const std::function<void()> &onToggleMode,
                                  const std::function<void()> &onClearSearch) {
  if (!event || event->type() != QEvent::KeyPress) return false;
  const auto mods = event->modifiers() & ~Qt::KeypadModifier;
  if (mods.testAnyFlags(Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) return false;

  const Keyboard::KeyPress press(*event);
  const auto *reg = BrowserShortcutsRegistry::instance();

  if (const auto clearSc = reg->shortcutFor(BrowserShortcutId::HubClearSearch);
      clearSc && !clearSc->mods().testAnyFlags(Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier) &&
      press.matches(*clearSc)) {
    if (onClearSearch) onClearSearch();
    Q_UNUSED(currentQuery);
    Q_UNUSED(clearToastText);
    return true;
  }

  if (allowSlashToggle) {
    if (const auto toggleSc = reg->shortcutFor(BrowserShortcutId::HubToggleSearchMode);
        toggleSc && !toggleSc->mods().testAnyFlags(Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier) &&
        press.matches(*toggleSc)) {
      if (onToggleMode) onToggleMode();
      return true;
    }
  }

  return false;
}

QString scopedViewTitle(const QString &baseTitle, const BrowserExtensionService *service,
                        const std::string &browserFilter) {
  if (service && !browserFilter.empty()) {
    if (const auto *b = service->browser(browserFilter)) {
      return QStringLiteral("%1 (%2)").arg(baseTitle, QString::fromStdString(b->name));
    }
  }
  return baseTitle;
}

std::string nextCycleBrowserId(const BrowserExtensionService *service, const std::string &currentBrowserId) {
  if (!service) return currentBrowserId;
  const auto browsers = service->browsers();
  if (browsers.size() <= 1) { return browsers.empty() ? std::string{} : browsers.front().id; }
  if (currentBrowserId.empty()) return browsers.front().id;
  auto it = std::ranges::find_if(browsers, [&](const auto &b) { return b.id == currentBrowserId; });
  if (it == browsers.end() || std::next(it) == browsers.end()) return {};
  return std::next(it)->id;
}

void cycleSubViewBrowser(ApplicationContext *ctx, std::string &browserFilter,
                         const std::function<void()> &onUpdated) {
  if (!ctx) return;
  auto *service = ctx->services->browserExtension();
  if (!service || service->browsers().size() <= 1) return;
  browserFilter = nextCycleBrowserId(service, browserFilter);
  if (onUpdated) onUpdated();
  QString scopeName = QCoreApplication::translate("browser-hub", "All Browsers");
  if (!browserFilter.empty()) {
    if (const auto *b = service->browser(browserFilter)) { scopeName = QString::fromStdString(b->name); }
  }
  ctx->services->toastService()->success(
      QCoreApplication::translate("browser-hub", "Switched to %1").arg(scopeName));
}

bool handleCycleBrowserKeyPress(QKeyEvent *event, const BrowserExtensionService *service,
                                const std::function<void()> &onCycle) {
  if (!event || !service || !onCycle || event->type() != QEvent::KeyPress || event->isAutoRepeat()) {
    return false;
  }
  if (service->browsers().size() <= 1) return false;
  const Keyboard::KeyPress press(*event);
  if (const auto sc = BrowserShortcutsRegistry::instance()->shortcutFor(BrowserShortcutId::HubCycleBrowser);
      sc && press.matches(*sc)) {
    onCycle();
    return true;
  }
  return false;
}

void addCycleBrowserAction(ActionPanelState *panel, const BrowserExtensionService *service,
                           const std::function<void()> &onCycle) {
  if (!panel || !service || !onCycle || service->browsers().size() <= 1) return;
  auto *sec = panel->createSection();
  auto *act = new StaticAction(QCoreApplication::translate("browser-hub", "Cycle Connected Browser"),
                               BuiltinIcon::SwitchWindows,
                               [onCycle](ApplicationContext *) { onCycle(); });
  BrowserShortcutsRegistry::instance()->apply(act, BrowserShortcutId::HubCycleBrowser);
  sec->addAction(act);
}

} // namespace vicinae::browser_ui

void BrowserWebSearchSection::setScope(std::string browserId, QString browserName,
                                       std::optional<int> windowId) {
  m_browserId = std::move(browserId);
  m_browserName = std::move(browserName);
  m_windowId = windowId;
}

void BrowserWebSearchSection::setSpecificTargetTab(std::optional<BrowserExtensionService::BrowserTab> tab) {
  m_targetTab = std::move(tab);
}

void BrowserWebSearchSection::clear() {
  if (m_rows.empty() && m_query.isEmpty()) return;
  m_rows.clear();
  m_query.clear();
  m_isLucky = false;
  notifyItemsRefreshed();
}

void BrowserWebSearchSection::setQueryAndSuggestions(const QString &query,
                                                     const std::vector<WebSuggestion> &suggestions) {
  const QString trimmed = query.trimmed();
  m_query = query;
  m_isLucky = query.startsWith(u' ') && !trimmed.isEmpty();
  m_rows.clear();

  if (trimmed.isEmpty()) {
    notifyItemsRefreshed();
    return;
  }

  const QString browserTarget =
      m_targetTab ? tr("Tab") : (m_browserName.isEmpty() ? tr("Browser") : m_browserName);

  if (m_isLucky) {
    const std::string luckyUrl = buildWebSearchUrl(trimmed.toStdString(), true);
    m_rows.push_back({
        .kind = Row::Kind::LuckySearch,
        .id = QStringLiteral("lucky:%1").arg(trimmed),
        .title = trimmed,
        .subtitle = {},
        .url = QString::fromStdString(luckyUrl),
        .fillQuery = trimmed,
        .icon = browserIconImage(BrowserIconId::LuckySearch, true),
    });

    for (const auto &s : suggestions) {
      const QString st = s.text.trimmed();
      if (st.isEmpty() || st.compare(trimmed, Qt::CaseInsensitive) == 0) continue;
      const std::string sugUrl = buildWebSearchUrl(st.toStdString(), true);
      m_rows.push_back({
          .kind = Row::Kind::LuckySearch,
          .id = QStringLiteral("lucky-sug:%1").arg(st),
          .title = st,
          .subtitle = {},
          .url = QString::fromStdString(sugUrl),
          .fillQuery = st,
          .icon = browserIconImage(BrowserIconId::LuckySearch, true),
      });
    }

    notifyItemsRefreshed();
    return;
  }

  // Normal Web Search mode: 0ms URL detection or Google search
  if (const auto normalizedUrl = normalizeNavigableUrl(trimmed.toStdString())) {
    const QString urlQ = QString::fromStdString(*normalizedUrl);
    m_rows.push_back({
        .kind = Row::Kind::OpenUrl,
        .id = QStringLiteral("url:%1").arg(urlQ),
        .title = urlQ,
        .subtitle = m_targetTab ? tr("Navigate Tab") : browserTarget,
        .url = urlQ,
        .fillQuery = trimmed,
        .icon = browserIconImage(BrowserIconId::WebOpenUrl, true),
        .accessories = {{.text = tr("URL"), .color = SemanticColor::Green, .fillBackground = true}},
    });
  } else {
    const std::string searchUrl = buildWebSearchUrl(trimmed.toStdString(), false);
    m_rows.push_back({
        .kind = Row::Kind::SearchGoogle,
        .id = QStringLiteral("google:%1").arg(trimmed),
        .title = trimmed,
        .subtitle = {},
        .url = QString::fromStdString(searchUrl),
        .fillQuery = trimmed,
        .icon = browserIconImage(BrowserIconId::WebSearch, true),
    });
  }

  // Browser-specific internal URLs (chrome://, brave://, etc.) on >= 3 chars or '!' prefix
  const bool explicitBang = trimmed.startsWith(u'!');
  if (!m_targetTab && (explicitBang || trimmed.size() >= 3)) {
    const QString filterTerm = (explicitBang ? trimmed.mid(1) : trimmed).trimmed().toLower();
    const std::string scheme = browserInternalScheme(m_browserName.toStdString());
    int internalCount = 0;
    for (const auto &page : internalBrowserPages(scheme)) {
      const QString pTitle = QString::fromStdString(page.title);
      const QString pUrl = QString::fromStdString(page.url);
      if (filterTerm.isEmpty() || pTitle.toLower().contains(filterTerm) ||
          pUrl.toLower().contains(filterTerm)) {
        m_rows.push_back({
            .kind = Row::Kind::InternalPage,
            .id = QStringLiteral("internal:%1").arg(pUrl),
            .title = pTitle,
            .subtitle = pUrl,
            .url = pUrl,
            .fillQuery = pUrl,
            .icon = browserIconImage(BrowserIconId::WebInternalPage, true),
            .accessories = {{.text = QString::fromStdString(scheme + "://")}},
        });
        if (++internalCount >= 5) break;
      }
    }
  }

  // Google Chrome autocomplete suggestions
  for (const auto &s : suggestions) {
    const QString st = s.text.trimmed();
    if (st.isEmpty() || st.compare(trimmed, Qt::CaseInsensitive) == 0) continue;

    if (s.isNavigation) {
      if (const auto nav = normalizeNavigableUrl(st.toStdString())) {
        const QString navQ = QString::fromStdString(*nav);
        m_rows.push_back({
            .kind = Row::Kind::OpenUrl,
            .id = QStringLiteral("sug-nav:%1").arg(navQ),
            .title = navQ,
            .subtitle = {},
            .url = navQ,
            .fillQuery = st,
            .icon = browserIconImage(BrowserIconId::WebOpenUrl, true),
        });
        continue;
      }
    }

    const std::string sugUrl = buildWebSearchUrl(st.toStdString(), false);
    m_rows.push_back({
        .kind = Row::Kind::Suggestion,
        .id = QStringLiteral("sug:%1").arg(st),
        .title = st,
        .subtitle = {},
        .url = QString::fromStdString(sugUrl),
        .fillQuery = st,
        .icon = browserIconImage(BrowserIconId::WebSuggestion, true),
    });
  }

  notifyItemsRefreshed();
}

QString BrowserWebSearchSection::sectionName() const {
  return m_isLucky ? tr("I'm Feeling Lucky ({count})") : tr("Web Search & Results ({count})");
}

std::unique_ptr<ActionPanelState> BrowserWebSearchSection::actionPanel(int i) const {
  const auto &row = m_rows[i];
  auto panel = std::make_unique<ListActionPanelState>();
  auto *sec = panel->createSection();

  const auto *reg = BrowserShortcutsRegistry::instance();
  using SId = BrowserShortcutId;

  const std::string urlStr = row.url.toStdString();
  const auto onAfter = m_onAfterOpen;

  if (m_targetTab) {
    const auto tab = *m_targetTab;
    auto *openInThisTab = new StaticAction(
        tr("Search / Open in Tab"), BuiltinIcon::Globe01, [tab, urlStr, onAfter](ApplicationContext *c) {
          openUrlInConnectedBrowser(c, tab.browserId, tab.windowId, urlStr, UrlOpenTarget::CurrentTab, tab);
          if (onAfter) onAfter();
        });
    reg->apply(openInThisTab, SId::WebOpenNewTab);
    sec->addAction(openInThisTab);

    auto *openBg = new StaticAction(
        tr("Open in New Background Tab"), BuiltinIcon::Plus, [tab, urlStr, onAfter](ApplicationContext *c) {
          openUrlInConnectedBrowser(c, tab.browserId, tab.windowId, urlStr, UrlOpenTarget::Background);
          if (onAfter) onAfter();
        });
    reg->apply(openBg, SId::WebOpenBackground);
    sec->addAction(openBg);

    auto *openPopup = new StaticAction(tr("Open in Focus Popup Window"), BuiltinIcon::FloatingWindow,
                                       [tab, urlStr, onAfter](ApplicationContext *c) {
                                         openUrlInConnectedBrowser(c, tab.browserId, tab.windowId, urlStr,
                                                                   UrlOpenTarget::FocusPopup);
                                         if (onAfter) onAfter();
                                       });
    reg->apply(openPopup, SId::WebOpenFocusPopup);
    sec->addAction(openPopup);
  } else {
    const auto bId = m_browserId;
    const auto wId = m_windowId;

    auto *openPrimary = new StaticAction(
        tr("Open in New Tab"), BuiltinIcon::Globe01, [bId, wId, urlStr, onAfter](ApplicationContext *c) {
          const auto &prefs = c->services->browserExtension()->preferences();
          const auto mode = prefs.openInBackground ? UrlOpenTarget::Background : UrlOpenTarget::NewTab;
          openUrlInConnectedBrowser(c, bId, wId, urlStr, mode);
          if (onAfter && prefs.clearSearchOnEnter) onAfter();
        });
    reg->apply(openPrimary, SId::WebOpenNewTab);
    sec->addAction(openPrimary);

    auto *openCurrentTab =
        new StaticAction(tr("Open in Current Active Tab"), BuiltinIcon::ArrowRight,
                         [bId, wId, urlStr, onAfter](ApplicationContext *c) {
                           openUrlInConnectedBrowser(c, bId, wId, urlStr, UrlOpenTarget::CurrentTab);
                           if (onAfter && c->services->browserExtension()->preferences().clearSearchOnEnter)
                             onAfter();
                         });
    reg->apply(openCurrentTab, SId::WebOpenCurrentTab);
    sec->addAction(openCurrentTab);

    auto *openPopup =
        new StaticAction(tr("Open in Focus Window"), BuiltinIcon::FloatingWindow,
                         [bId, wId, urlStr, onAfter](ApplicationContext *c) {
                           openUrlInConnectedBrowser(c, bId, wId, urlStr, UrlOpenTarget::FocusPopup);
                           if (onAfter && c->services->browserExtension()->preferences().clearSearchOnEnter)
                             onAfter();
                         });
    reg->apply(openPopup, SId::WebOpenFocusPopup);
    sec->addAction(openPopup);

    auto *openBg =
        new StaticAction(tr("Open in Background"), BuiltinIcon::AppWindowSidebarLeft,
                         [bId, wId, urlStr, onAfter](ApplicationContext *c) {
                           openUrlInConnectedBrowser(c, bId, wId, urlStr, UrlOpenTarget::Background);
                           if (onAfter && c->services->browserExtension()->preferences().clearSearchOnEnter)
                             onAfter();
                         });
    reg->apply(openBg, SId::WebOpenBackground);
    sec->addAction(openBg);

    if (row.kind == Row::Kind::SearchGoogle) {
      auto *defaultEngineAct =
          new StaticAction(tr("Search with Browser Default Engine"), BuiltinIcon::MagnifyingGlass,
                           [bId, q = row.fillQuery, onAfter](ApplicationContext *c) {
                             auto *service = c->services->browserExtension();
                             auto *toast = c->services->toastService();
                             auto targetB = bId.empty() ? service->preferredBrowserId().value_or("") : bId;
                             if (targetB.empty()) {
                               toast->failure(tr("No browser connected"));
                               return;
                             }
                             service->searchDefault(targetB, q.toStdString(), "newTab")
                                 .then(toast, makeToastCallback(toast, {}, tr("Search opened in browser")));
                             if (onAfter) onAfter();
                             c->navigation->closeWindow({.clearRootSearch = true});
                           });
      reg->apply(defaultEngineAct, SId::WebSearchBrowserDefault);
      sec->addAction(defaultEngineAct);
    }
  }

  auto *utilSec = panel->createSection();
  if (m_onFillQuery && !row.fillQuery.isEmpty()) {
    auto *setQueryAct = new StaticAction(
        tr("Use as Search Query"), BuiltinIcon::Pencil,
        [fn = m_onFillQuery, q = row.fillQuery](ApplicationContext *) { fn(q + QStringLiteral(" ")); });
    reg->apply(setQueryAct, SId::WebUseAsQuery);
    utilSec->addAction(setQueryAct);
  }

  auto *copyUrlAct = new CopyToClipboardAction(Clipboard::Text(row.url), tr("Copy URL"));
  reg->apply(copyUrlAct, SId::WebCopyUrl);
  utilSec->addAction(copyUrlAct);

  appendHubNavigationActions(panel.get(), m_hubCallbacks);
  return panel;
}

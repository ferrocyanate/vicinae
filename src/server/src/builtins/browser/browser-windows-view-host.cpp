#include "builtins/browser/browser-windows-view-host.hpp"
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-permission-guard.hpp"
#include "builtins/browser/browser-prompt-form-view-host.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "ui/action-panel/action.hpp"
#include <unordered_map>

QString BrowserWindowsSection::displayId(const BrowserWindowEntry &e) const {
  return QString::fromStdString(e.window.uniqueId());
}

QString BrowserWindowsSection::displayTitle(const BrowserWindowEntry &e) const {
  if (e.window.activeTabTitle && !e.window.activeTabTitle->empty()) {
    return QString::fromStdString(*e.window.activeTabTitle);
  }
  return tr("Window #%1").arg(e.window.id);
}

QString BrowserWindowsSection::displaySubtitle(const BrowserWindowEntry &e) const {
  return tr("%1 • %2 tabs").arg(e.browserName).arg(e.tabCount);
}

std::optional<ImageURL> BrowserWindowsSection::displayIcon(const BrowserWindowEntry &e) const {
  using IconId = vicinae::browser_ui::BrowserIconId;
  return vicinae::browser_ui::browserIconImage(
      e.window.windowType == "popup" ? IconId::WindowPopup : IconId::WindowNormal, true);
}

AccessoryList BrowserWindowsSection::displayAccessories(const BrowserWindowEntry &e) const {
  AccessoryList list;
  if (e.window.focused)
    list.push_back({.text = tr("Focused"), .color = SemanticColor::Green, .fillBackground = true});
  if (e.window.incognito)
    list.push_back({.text = tr("Incognito"), .color = SemanticColor::Purple, .fillBackground = true});
  if (e.window.windowType == "popup") list.push_back({.text = tr("Popup")});
  if (e.showBrowserBadge && !e.browserName.isEmpty()) list.push_back({.text = e.browserName});
  return list;
}

std::unique_ptr<ActionPanelState> BrowserWindowsSection::buildActionPanel(const BrowserWindowEntry &e) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto sec = panel->createSection();
  const auto win = e.window;
  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  auto focus = new StaticAction(tr("Focus Window"), BuiltinIcon::Switch, [win](ApplicationContext *ctx) {
    const auto toast = ctx->services->toastService();
    ctx->services->browserExtension()
        ->focusWindow(win.browserId, win.id)
        .then(toast, [toast](const std::expected<void, std::string> &res) {
          if (!res) toast->failure(tr("Failed to focus window: %1").arg(QString::fromStdString(res.error())));
        });
    ctx->navigation->closeWindow({.clearRootSearch = true});
  });
  reg->apply(focus, SId::WinOverviewFocus);
  sec->addAction(focus);

  auto newWin = new StaticAction(
      tr("New Browser Window"), BuiltinIcon::Plus, [bId = win.browserId](ApplicationContext *ctx) {
        const auto toast = ctx->services->toastService();
        ctx->services->browserExtension()
            ->createWindow(bId, {}, false, "normal", true)
            .then(toast, [toast](const ipc_gen::Result<ipc_gen::BrowserWindowInfo>::Type &res) {
              if (!res) toast->failure(QString::fromStdString(res.error()));
            });
        ctx->navigation->closeWindow({.clearRootSearch = true});
      });
  reg->apply(newWin, SId::WinOverviewNewWindow);
  sec->addAction(newWin);

  auto newIncognito = new StaticAction(
      tr("New Incognito Window"), BuiltinIcon::Lock, [bId = win.browserId](ApplicationContext *ctx) {
        const auto toast = ctx->services->toastService();
        ctx->services->browserExtension()
            ->createWindow(bId, {}, true, "normal", true)
            .then(toast, [toast](const ipc_gen::Result<ipc_gen::BrowserWindowInfo>::Type &res) {
              if (!res) toast->failure(QString::fromStdString(res.error()));
            });
        ctx->navigation->closeWindow({.clearRootSearch = true});
      });
  reg->apply(newIncognito, SId::WinOverviewNewIncognito);
  sec->addAction(newIncognito);

  auto mergeAll = new StaticAction(
      tr("Merge All Windows Into This Window"), BuiltinIcon::Layers, [win](ApplicationContext *ctx) {
        const auto toast = ctx->services->toastService();
        ctx->services->browserExtension()
            ->mergeWindows(win.browserId, win.id)
            .then(toast, [toast](const std::expected<void, std::string> &res) {
              if (!res)
                toast->failure(tr("Merge failed: %1").arg(QString::fromStdString(res.error())));
              else
                toast->success(tr("Merged all windows"));
            });
      });
  reg->apply(mergeAll, SId::WinOverviewMergeAll);
  sec->addAction(mergeAll);

  auto danger = panel->createSection();
  auto close = new StaticAction(tr("Close Window"), BuiltinIcon::Trash, [win](ApplicationContext *ctx) {
    ctx->navigation->confirmAlert(tr("Close browser window?"),
                                  tr("All tabs inside this window will be closed."), [ctx, win]() {
                                    const auto toast = ctx->services->toastService();
                                    ctx->services->browserExtension()
                                        ->closeWindow(win.browserId, win.id)
                                        .then(toast, [toast](const std::expected<void, std::string> &res) {
                                          if (!res)
                                            toast->failure(QString::fromStdString(res.error()));
                                          else
                                            toast->success(tr("Window closed"));
                                        });
                                  });
  });
  reg->apply(close, SId::WinOverviewClose);
  danger->addAction(close);

  return panel;
}

// Tab Groups

QString BrowserTabGroupsSection::displayId(const BrowserTabGroupEntry &e) const {
  return QString::fromStdString(e.group.uniqueId());
}

QString BrowserTabGroupsSection::displayTitle(const BrowserTabGroupEntry &e) const {
  if (e.group.title && !e.group.title->empty()) return QString::fromStdString(*e.group.title);
  return tr("Untitled Group #%1").arg(e.group.id);
}

QString BrowserTabGroupsSection::displaySubtitle(const BrowserTabGroupEntry &e) const {
  return tr("%1 tabs • Window #%2").arg(e.tabCount).arg(e.group.windowId);
}

std::optional<ImageURL> BrowserTabGroupsSection::displayIcon(const BrowserTabGroupEntry &e) const {
  return vicinae::browser_ui::browserIconWithColor(
      vicinae::browser_ui::BrowserIconId::TabGroupOverview,
      vicinae::browser_ui::tabGroupSemanticColor(e.group.color), true);
}

AccessoryList BrowserTabGroupsSection::displayAccessories(const BrowserTabGroupEntry &e) const {
  AccessoryList list;
  list.push_back({
      .text = QString::fromStdString(e.group.color),
      .color = vicinae::browser_ui::tabGroupSemanticColor(e.group.color),
      .fillBackground = true,
  });
  if (e.group.collapsed) list.push_back({.text = tr("Collapsed")});
  if (e.showBrowserBadge && !e.browserName.isEmpty()) list.push_back({.text = e.browserName});
  return list;
}

std::unique_ptr<ActionPanelState>
BrowserTabGroupsSection::buildActionPanel(const BrowserTabGroupEntry &e) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto sec = panel->createSection();
  const auto grp = e.group;
  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  if (e.firstTabId) {
    auto focus = new StaticAction(tr("Switch to Group"), BuiltinIcon::Switch,
                                  [bId = grp.browserId, tabId = *e.firstTabId](ApplicationContext *ctx) {
                                    ctx->services->browserExtension()->focusTab(bId, tabId);
                                    ctx->navigation->closeWindow({.clearRootSearch = true});
                                  });
    reg->apply(focus, SId::GroupOverviewSwitch);
    sec->addAction(focus);
  }

  auto collapse = new StaticAction(grp.collapsed ? tr("Expand Group") : tr("Collapse Group"),
                                   grp.collapsed ? BuiltinIcon::ArrowsExpand : BuiltinIcon::ArrowsContract,
                                   [grp](ApplicationContext *ctx) {
                                     const auto toast = ctx->services->toastService();
                                     ctx->services->browserExtension()
                                         ->updateTabGroup(grp.browserId, grp.id, std::nullopt, std::nullopt,
                                                          !grp.collapsed)
                                         .then(toast, [toast, nextCollapsed = !grp.collapsed](
                                                          const std::expected<void, std::string> &res) {
                                           if (!res)
                                             toast->failure(QString::fromStdString(res.error()));
                                           else
                                             toast->success(nextCollapsed ? tr("Group collapsed")
                                                                          : tr("Group expanded"));
                                         });
                                   });
  reg->apply(collapse, SId::GroupOverviewToggleCollapse);
  sec->addAction(collapse);

  auto edit =
      new StaticAction(tr("Edit Group Name & Color..."), BuiltinIcon::Pencil, [grp](ApplicationContext *ctx) {
        BrowserPromptConfig cfg{
            .submitLabel = tr("Update Group"),
            .primaryLabel = tr("Name"),
            .primaryPlaceholder = tr("Group label"),
            .primaryInitialValue = QString::fromStdString(grp.title.value_or("")),
            .hasDropdown = true,
            .dropdownLabel = tr("Color"),
            .dropdownItems = vicinae::browser_ui::tabGroupColorItems(),
            .dropdownInitialId = QString::fromStdString(grp.color),
        };
        auto *form = new BrowserPromptFormViewHost(
            std::move(cfg),
            [grp, ctx](const QString &title, const QString &,
                       const QString &color) -> std::optional<QString> {
              const auto toast = ctx->services->toastService();
              ctx->services->browserExtension()
                  ->updateTabGroup(grp.browserId, grp.id, title.trimmed().toStdString(), color.toStdString(),
                                   std::nullopt)
                  .then(toast, [toast](const std::expected<void, std::string> &res) {
                    if (!res)
                      toast->failure(QString::fromStdString(res.error()));
                    else
                      toast->success(tr("Updated tab group"));
                  });
              return std::nullopt;
            });
        ctx->navigation->pushView(form);
      });
  reg->apply(edit, SId::GroupOverviewEdit);
  sec->addAction(edit);

  auto ungroup = new StaticAction(tr("Ungroup All Tabs"), BuiltinIcon::Trash, [grp](ApplicationContext *ctx) {
    const auto service = ctx->services->browserExtension();
    std::vector<int> ids;
    for (const auto &t : service->tabs()) {
      if (t.browserId == grp.browserId && t.groupId == grp.id) ids.push_back(t.id);
    }
    if (ids.empty()) return;
    const auto toast = ctx->services->toastService();
    service->ungroupTabs(grp.browserId, ids)
        .then(toast, [toast](const std::expected<void, std::string> &res) {
          if (!res)
            toast->failure(QString::fromStdString(res.error()));
          else
            toast->success(tr("Ungrouped tabs"));
        });
  });
  reg->apply(ungroup, SId::GroupOverviewUngroup);
  sec->addAction(ungroup);

  return panel;
}

BrowserWindowsViewHost::BrowserWindowsViewHost(std::string browserFilter)
    : m_browserFilter(std::move(browserFilter)) {}

QString BrowserWindowsViewHost::initialNavigationTitle() const {
  return vicinae::browser_ui::scopedViewTitle(
      tr("Browser Windows & Groups"),
      context() ? context()->services->browserExtension() : nullptr, m_browserFilter);
}

void BrowserWindowsViewHost::initialize() {
  BaseView::initialize();
  initModel();

  model()->addSource(&m_windowsSection);
  model()->addSource(&m_groupsSection);
  updateHeaderAndTitle();

  auto *browser = context()->services->browserExtension();
  connect(browser, &BrowserExtensionService::windowsChanged, this, &BrowserWindowsViewHost::reload);
  connect(browser, &BrowserExtensionService::tabGroupsChanged, this, &BrowserWindowsViewHost::reload);
  connect(browser, &BrowserExtensionService::tabsChanged, this, &BrowserWindowsViewHost::reload);
  connect(browser, &BrowserExtensionService::browsersChanged, this, &BrowserWindowsViewHost::reload);
}

void BrowserWindowsViewHost::loadInitialData() { reload(); }

bool BrowserWindowsViewHost::inputFilter(QKeyEvent *event) {
  if (vicinae::browser_ui::handleCycleBrowserKeyPress(
          event, context() ? context()->services->browserExtension() : nullptr,
          [this]() { cycleBrowser(); })) {
    return true;
  }
  return ListViewHost::inputFilter(event);
}

void BrowserWindowsViewHost::cycleBrowser() {
  vicinae::browser_ui::cycleSubViewBrowser(context(), m_browserFilter, [this]() { reload(); });
}

void BrowserWindowsViewHost::updateHeaderAndTitle() {
  const auto *service = context() ? context()->services->browserExtension() : nullptr;
  setNavigationTitle(
      vicinae::browser_ui::scopedViewTitle(tr("Browser Windows & Groups"), service, m_browserFilter));
  if (service && !m_browserFilter.empty()) {
    if (const auto *b = service->browser(m_browserFilter)) {
      setSearchPlaceholderText(
          tr("Manage %1 windows and tab groups...").arg(QString::fromStdString(b->name)));
      return;
    }
  }
  setSearchPlaceholderText(tr("Manage browser windows and tab groups..."));
}

std::unique_ptr<ActionPanelState> BrowserWindowsViewHost::emptyActionPanel() {
  auto panel = std::make_unique<ListActionPanelState>();
  vicinae::browser_ui::addCycleBrowserAction(
      panel.get(), context() ? context()->services->browserExtension() : nullptr,
      [this]() { cycleBrowser(); });
  return panel;
}

void BrowserWindowsViewHost::reload() {
  const auto *service = context()->services->browserExtension();
  const auto browsers = service->browsers();
  if (!m_browserFilter.empty() && !service->browser(m_browserFilter) && !browsers.empty()) {
    m_browserFilter.clear();
  }
  updateHeaderAndTitle();
  const bool multi = browsers.size() > 1;
  const auto allTabs = service->tabs();

  std::unordered_map<std::string, QString> names;
  for (const auto &b : browsers)
    names.emplace(b.id, QString::fromStdString(b.name));

  std::vector<BrowserWindowEntry> winEntries;
  for (const auto &w : service->windows()) {
    if (!m_browserFilter.empty() && w.browserId != m_browserFilter) continue;
    int count = 0;
    for (const auto &t : allTabs) {
      if (t.browserId == w.browserId && t.windowId == w.id) ++count;
    }
    winEntries.push_back({
        .window = w,
        .browserName = names[w.browserId],
        .tabCount = count,
        .showBrowserBadge = multi && m_browserFilter.empty(),
    });
  }

  std::vector<BrowserTabGroupEntry> groupEntries;
  for (const auto &g : service->tabGroups()) {
    if (!m_browserFilter.empty() && g.browserId != m_browserFilter) continue;
    int count = 0;
    std::optional<int> firstTab;
    for (const auto &t : allTabs) {
      if (t.browserId == g.browserId && t.groupId == g.id) {
        if (!firstTab) firstTab = t.id;
        ++count;
      }
    }
    groupEntries.push_back({
        .group = g,
        .browserName = names[g.browserId],
        .firstTabId = firstTab,
        .tabCount = count,
        .showBrowserBadge = multi && m_browserFilter.empty(),
    });
  }

  m_windowsSection.setItems(std::move(winEntries));
  m_groupsSection.setItems(std::move(groupEntries));
  if (winEntries.empty() && groupEntries.empty()) setActions(emptyActionPanel());
}

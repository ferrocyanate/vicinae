#include "builtins/browser/browser-sessions-view-host.hpp"
#include "actions/clipboard-actions.hpp"
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-permission-guard.hpp"
#include "builtins/browser/browser-prompt-form-view-host.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include "ui/views/view-utils.hpp"
#include <QDateTime>
#include <QLocale>

namespace {

const vicinae::browser_ui::PermissionStrings &permissionCfg() {
  static const vicinae::browser_ui::PermissionStrings cfg{
      .permission = BrowserExtensionService::SESSIONS_PERMISSION,
      .needsPermissionTitle =
          QCoreApplication::translate("BrowserSessionsViewHost", "Sessions access needed"),
      .needsPermissionDesc = QCoreApplication::translate(
          "BrowserSessionsViewHost",
          "Allow the Vicinae browser extension to view and restore recently closed tabs and windows."),
      .needsUpdateTitle =
          QCoreApplication::translate("BrowserSessionsViewHost", "Browser extension update needed"),
      .needsUpdateDesc = QCoreApplication::translate(
          "BrowserSessionsViewHost", "Update the Vicinae browser extension to restore closed sessions."),
      .noBrowserTitle = QCoreApplication::translate("BrowserSessionsViewHost", "No browser connected"),
      .noBrowserDesc = QCoreApplication::translate(
          "BrowserSessionsViewHost",
          "Connect a Chromium browser with the Vicinae extension to view recently closed tabs."),
      .featureIcon = BuiltinIcon::RotateAntiClockwise,
  };
  return cfg;
}

} // namespace

QString BrowserSessionsSection::displayId(const BrowserSessionEntry &e) const {
  return QString::fromStdString(e.uniqueId());
}

QString BrowserSessionsSection::displayTitle(const BrowserSessionEntry &e) const {
  if (e.isWindow && e.windowTabs && !e.windowTabs->empty()) {
    const auto count = e.windowTabs->size();
    return tr("Closed Window (%1 tabs) • %2")
        .arg(count)
        .arg(QString::fromStdString(e.windowTabs->front().title));
  }
  if (e.tab) {
    return e.tab->title.empty() ? QString::fromStdString(e.tab->url) : QString::fromStdString(e.tab->title);
  }
  return tr("Closed Session");
}

QString BrowserSessionsSection::displaySubtitle(const BrowserSessionEntry &e) const {
  const auto ts = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(e.lastModified));
  const QString when = e.lastModified > 0 ? QLocale().toString(ts, QLocale::ShortFormat) : QString();
  if (e.tab && !e.tab->url.empty()) {
    const QString host = QString::fromStdString(vicinae::browser::extractHost(e.tab->url));
    return when.isEmpty() ? host : QStringLiteral("%1 • %2").arg(host, when);
  }
  return when;
}

std::optional<ImageURL> BrowserSessionsSection::displayIcon(const BrowserSessionEntry &e) const {
  using IconId = vicinae::browser_ui::BrowserIconId;
  if (e.isWindow) return vicinae::browser_ui::browserIconImage(IconId::SessionWindow, true);
  if (e.tab) return BrowserExtensionService::urlIcon(e.tab->url, BuiltinIcon::RotateAntiClockwise);
  return vicinae::browser_ui::browserIconImage(IconId::SessionFallback, true);
}

AccessoryList BrowserSessionsSection::displayAccessories(const BrowserSessionEntry &e) const {
  return {{.text = e.isWindow ? tr("Window") : tr("Tab")}};
}

std::unique_ptr<ActionPanelState>
BrowserSessionsSection::buildActionPanel(const BrowserSessionEntry &e) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto sec = panel->createSection();

  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  auto restore = new StaticAction(
      e.isWindow ? tr("Restore Closed Window") : tr("Restore Closed Tab"), BuiltinIcon::RotateAntiClockwise,
      [e](ApplicationContext *ctx) {
        const auto toast = ctx->services->toastService();
        ctx->services->browserExtension()->restoreSession(e).then(
            toast,
            vicinae::browser_ui::makeToastCallback(
                toast, tr("Failed to restore"), e.isWindow ? tr("Window restored") : tr("Tab restored")));
        ctx->navigation->closeWindow({.clearRootSearch = true});
      });
  reg->apply(restore, SId::SessionsRestore);
  sec->addAction(restore);

  if (e.tab && !e.tab->url.empty()) {
    const QString cleanUrl = QString::fromStdString(vicinae::browser::stripTrackingParams(e.tab->url));
    auto copy = new CopyToClipboardAction(Clipboard::Text(cleanUrl), tr("Copy Clean URL"));
    reg->apply(copy, SId::SessionsCopyUrl);
    sec->addAction(copy);
  }

  return panel;
}

// Reading list section

QString BrowserReadingListSection::displayId(const BrowserReadingListItem &item) const {
  return QString::fromStdString(item.uniqueId());
}

QString BrowserReadingListSection::displayTitle(const BrowserReadingListItem &item) const {
  return item.title.empty() ? item.host() : QString::fromStdString(item.title);
}

QString BrowserReadingListSection::displaySubtitle(const BrowserReadingListItem &item) const {
  return item.host();
}

std::optional<ImageURL> BrowserReadingListSection::displayIcon(const BrowserReadingListItem &item) const {
  return item.icon();
}

AccessoryList BrowserReadingListSection::displayAccessories(const BrowserReadingListItem &item) const {
  return {{
      .text = item.hasBeenRead ? tr("Read") : tr("Unread"),
      .color = item.hasBeenRead ? SemanticColor::Foreground : SemanticColor::Blue,
      .fillBackground = !item.hasBeenRead,
  }};
}

std::unique_ptr<ActionPanelState>
BrowserReadingListSection::buildActionPanel(const BrowserReadingListItem &item) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto sec = panel->createSection();
  const QString cleanUrl = QString::fromStdString(vicinae::browser::stripTrackingParams(item.url));

  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  auto open = new StaticAction(tr("Open in New Tab"), BuiltinIcon::Globe01, [item](ApplicationContext *ctx) {
    const auto toast = ctx->services->toastService();
    ctx->services->browserExtension()
        ->createTab(item.browserId, item.url, std::nullopt, true)
        .then(toast, [toast](const ipc_gen::Result<ipc_gen::BrowserTabInfo>::Type &res) {
          if (!res) toast->failure(QString::fromStdString(res.error()));
        });
    ctx->services->browserExtension()->updateReadingListEntry(item, true);
    ctx->navigation->closeWindow({.clearRootSearch = true});
  });
  reg->apply(open, SId::ReadingListOpen);
  sec->addAction(open);

  auto toggleRead =
      new StaticAction(item.hasBeenRead ? tr("Mark as Unread") : tr("Mark as Read"), BuiltinIcon::CheckCircle,
                       [item](ApplicationContext *ctx) {
                         const auto toast = ctx->services->toastService();
                         ctx->services->browserExtension()
                             ->updateReadingListEntry(item, !item.hasBeenRead)
                             .then(toast, vicinae::browser_ui::makeToastCallback(
                                              toast, {},
                                              item.hasBeenRead ? tr("Marked as unread") : tr("Marked as read")));
                       });
  reg->apply(toggleRead, SId::ReadingListToggleRead);
  sec->addAction(toggleRead);

  auto addEntry = new StaticAction(
      tr("Add URL to Reading List..."), BuiltinIcon::Plus, [bId = item.browserId](ApplicationContext *ctx) {
        BrowserPromptConfig cfg{
            .submitLabel = tr("Add to Reading List"),
            .primaryLabel = tr("Title"),
            .hasSecondary = true,
            .secondaryLabel = tr("URL"),
            .secondaryPlaceholder = QStringLiteral("https://example.com"),
        };
        auto *form = new BrowserPromptFormViewHost(
            std::move(cfg),
            [ctx, bId](const QString &title, const QString &url, const QString &) -> std::optional<QString> {
              const auto normalized = vicinae::browser::normalizeNavigableUrl(url.toStdString());
              if (!normalized) return tr("Enter a valid URL");
              const std::string t = title.trimmed().isEmpty() ? *normalized : title.trimmed().toStdString();
              const auto toast = ctx->services->toastService();
              ctx->services->browserExtension()
                  ->addReadingListEntry(bId, *normalized, t)
                  .then(toast, vicinae::browser_ui::makeToastCallback(toast, {}, tr("Added to Reading List")));
              return std::nullopt;
            });
        ctx->navigation->pushView(form);
      });
  reg->apply(addEntry, SId::ReadingListAdd);
  sec->addAction(addEntry);

  auto copy = new CopyToClipboardAction(Clipboard::Text(cleanUrl), tr("Copy Clean URL"));
  reg->apply(copy, SId::ReadingListCopyUrl);
  sec->addAction(copy);

  auto remove =
      new StaticAction(tr("Remove from Reading List"), BuiltinIcon::Trash, [item](ApplicationContext *ctx) {
        const auto toast = ctx->services->toastService();
        ctx->services->browserExtension()->removeReadingListEntry(item).then(
            toast, vicinae::browser_ui::makeToastCallback(toast, {}, tr("Removed from Reading List")));
      });
  reg->apply(remove, SId::ReadingListRemove);
  sec->addAction(remove);

  return panel;
}

BrowserSessionsViewHost::BrowserSessionsViewHost(std::string browserFilter)
    : m_browserFilter(std::move(browserFilter)) {}

QUrl BrowserSessionsViewHost::qmlComponentUrl() const { return qml::componentUrl(u"BrowserSessionsView"); }

QString BrowserSessionsViewHost::initialNavigationTitle() const {
  return vicinae::browser_ui::scopedViewTitle(
      tr("Recently Closed & Reading List"),
      context() ? context()->services->browserExtension() : nullptr, m_browserFilter);
}

QVariantMap BrowserSessionsViewHost::qmlProperties() {
  return {{QStringLiteral("host"), QVariant::fromValue(this)}};
}

void BrowserSessionsViewHost::initialize() {
  BaseView::initialize();
  initModel();

  model()->addSource(&m_sessionsSection);
  model()->addSource(&m_readingListSection);
  updateHeaderAndTitle();

  auto *browser = context()->services->browserExtension();
  connect(browser, &BrowserExtensionService::sessionsChanged, this, &BrowserSessionsViewHost::reload);
  connect(browser, &BrowserExtensionService::readingListChanged, this, &BrowserSessionsViewHost::reload);
  connect(browser, &BrowserExtensionService::browsersChanged, this,
          &BrowserSessionsViewHost::handleBrowsersChanged);
}

void BrowserSessionsViewHost::loadInitialData() { handleBrowsersChanged(); }

bool BrowserSessionsViewHost::inputFilter(QKeyEvent *event) {
  if (vicinae::browser_ui::handleCycleBrowserKeyPress(
          event, context() ? context()->services->browserExtension() : nullptr,
          [this]() { cycleBrowser(); })) {
    return true;
  }
  return ListViewHost::inputFilter(event);
}

void BrowserSessionsViewHost::cycleBrowser() {
  vicinae::browser_ui::cycleSubViewBrowser(context(), m_browserFilter, [this]() { handleBrowsersChanged(); });
}

void BrowserSessionsViewHost::updateHeaderAndTitle() {
  const auto *service = context() ? context()->services->browserExtension() : nullptr;
  setNavigationTitle(vicinae::browser_ui::scopedViewTitle(tr("Recently Closed & Reading List"), service,
                                                          m_browserFilter));
  if (service && !m_browserFilter.empty()) {
    if (const auto *b = service->browser(m_browserFilter)) {
      setSearchPlaceholderText(
          tr("Search %1 recently closed tabs, windows, and reading list...")
              .arg(QString::fromStdString(b->name)));
      return;
    }
  }
  setSearchPlaceholderText(tr("Search recently closed tabs, windows, and reading list..."));
}

void BrowserSessionsViewHost::handleBrowsersChanged() {
  auto *service = context()->services->browserExtension();
  if (!m_browserFilter.empty() && !service->browser(m_browserFilter) && !service->browsers().empty()) {
    m_browserFilter.clear();
  }
  updateHeaderAndTitle();
  const auto access = service->permissionAccess(BrowserExtensionService::SESSIONS_PERMISSION, m_browserFilter);
  if (access != m_access) {
    m_access = access;
    emit accessChanged();
  }
  if (m_access == Access::Granted) service->fetchSessions();
  if (service->permissionAccess(BrowserExtensionService::READING_LIST_PERMISSION, m_browserFilter) ==
      Access::Granted) {
    service->fetchReadingList();
  }
  reload();
}

void BrowserSessionsViewHost::reload() {
  const auto *service = context()->services->browserExtension();
  setLoading(service->isFetchingSessions(m_browserFilter) ||
             service->isFetchingReadingList(m_browserFilter));

  const auto sessions =
      (m_access != Access::Granted) ? std::vector<BrowserSessionEntry>{} : service->sessions(m_browserFilter);
  m_sessionsSection.setItems(sessions);

  const auto rl = service->readingList(m_browserFilter);
  m_readingListSection.setItems(rl);

  if (sessions.empty() && rl.empty()) {
    if (auto panel = emptyActionPanel()) {
      setActions(std::move(panel));
    } else {
      setActions(std::make_unique<ListActionPanelState>());
    }
  }
}

QString BrowserSessionsViewHost::emptyTitle() const {
  return vicinae::browser_ui::permissionEmptyTitle(m_access, permissionCfg());
}

QString BrowserSessionsViewHost::emptyDescription() const {
  return vicinae::browser_ui::permissionEmptyDescription(m_access, permissionCfg());
}

ImageUrl BrowserSessionsViewHost::emptyIcon() const {
  if (m_access == Access::Granted) {
    return ImageUrl(
        vicinae::browser_ui::browserIconImage(vicinae::browser_ui::BrowserIconId::SessionFallback, true));
  }
  return vicinae::browser_ui::permissionEmptyIcon(m_access, permissionCfg());
}

std::unique_ptr<ActionPanelState> BrowserSessionsViewHost::emptyActionPanel() {
  auto panel = vicinae::browser_ui::buildPermissionEmptyActions(
      context(), m_access, BrowserExtensionService::SESSIONS_PERMISSION, m_browserFilter);
  auto *service = context() ? context()->services->browserExtension() : nullptr;
  if (!service) return panel;

  if (service->permissionAccess(BrowserExtensionService::READING_LIST_PERMISSION, m_browserFilter) ==
      Access::NeedsPermission) {
    if (!panel) panel = std::make_unique<ListActionPanelState>();
    auto *sec = panel->createSection();
    bool first = (m_access == Access::Granted);
    for (const auto &browser : service->browsers()) {
      if (!m_browserFilter.empty() && browser.id != m_browserFilter) continue;
      if (!browser.canRequestPermission(BrowserExtensionService::READING_LIST_PERMISSION) ||
          browser.hasPermission(BrowserExtensionService::READING_LIST_PERMISSION)) {
        continue;
      }
      auto *allow = new StaticAction(
          tr("Allow Reading List in %1").arg(QString::fromStdString(browser.name)), BuiltinIcon::Book,
          [id = browser.id](ApplicationContext *appCtx) {
            appCtx->services->browserExtension()
                ->requestPermission(id, BrowserExtensionService::READING_LIST_PERMISSION)
                .then(appCtx->navigation.get(), [appCtx](const std::expected<void, std::string> &result) {
                  if (!result) {
                    appCtx->services->toastService()->failure(
                        tr("Failed to request access: %1").arg(QString::fromStdString(result.error())));
                    return;
                  }
                  appCtx->navigation->showHud(tr("Check your browser to allow access"));
                });
          });
      if (first) {
        first = false;
        allow->setShortcut(Keyboard::Shortcut::enter());
      }
      sec->addAction(allow);
    }
  }

  if (!panel) panel = std::make_unique<ListActionPanelState>();
  vicinae::browser_ui::addCycleBrowserAction(panel.get(), service, [this]() { cycleBrowser(); });
  return panel;
}

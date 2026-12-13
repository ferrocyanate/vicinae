#include "builtins/browser/browser-history-view-host.hpp"
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-permission-guard.hpp"
#include "service-registry.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "ui/views/view-utils.hpp"
#include <QDateTime>
#include <QLocale>
#include <utility>

namespace {

constexpr QStringView DETAIL_STORAGE_KEY = u"showDetail";

const vicinae::browser_ui::PermissionStrings &permissionCfg() {
  static const vicinae::browser_ui::PermissionStrings cfg{
      .permission = BrowserExtensionService::HISTORY_PERMISSION,
      .needsPermissionTitle = QCoreApplication::translate("BrowserHistoryViewHost", "History access needed"),
      .needsPermissionDesc = QCoreApplication::translate(
          "BrowserHistoryViewHost",
          "Allow the Vicinae browser extension to read your browsing history. Your browser will ask you to "
          "confirm."),
      .needsUpdateTitle =
          QCoreApplication::translate("BrowserHistoryViewHost", "Browser extension update needed"),
      .needsUpdateDesc = QCoreApplication::translate(
          "BrowserHistoryViewHost", "Update the Vicinae browser extension to search your browsing history."),
      .noBrowserTitle = QCoreApplication::translate("BrowserHistoryViewHost", "No browser connected"),
      .noBrowserDesc = QCoreApplication::translate(
          "BrowserHistoryViewHost",
          "You need to connect at least one browser to vicinae using the browser extension in order to "
          "use this command."),
      .featureIcon = BuiltinIcon::Clock,
  };
  return cfg;
}

} // namespace

BrowserHistoryViewHost::BrowserHistoryViewHost(std::string browserFilter)
    : m_browserFilter(std::move(browserFilter)) {}

QUrl BrowserHistoryViewHost::qmlComponentUrl() const { return qml::componentUrl(u"BrowserHistoryView"); }

QString BrowserHistoryViewHost::initialNavigationTitle() const {
  return vicinae::browser_ui::scopedViewTitle(
      tr("History"), context() ? context()->services->browserExtension() : nullptr, m_browserFilter);
}

QVariantMap BrowserHistoryViewHost::qmlProperties() {
  return {{QStringLiteral("host"), QVariant::fromValue(this)}};
}

void BrowserHistoryViewHost::initialize() {
  BaseView::initialize();
  initModel();

  auto setupSection = [&](BrowserHistorySection &sec) {
    model()->addSource(&sec);
    sec.setDetailVisible(m_detailVisible);
    sec.setOnToggleDetail([this]() { toggleDetail(); });
    sec.setOnSelectionChanged([this](const BrowserHistoryItem *item) {
      m_selected = item ? std::optional(*item) : std::nullopt;
      emit detailChanged();
    });
  };

  m_detailVisible = command()->storage().getItem(DETAIL_STORAGE_KEY.toString()).toBool(false);
  setupSection(m_todaySection);
  setupSection(m_yesterdaySection);
  setupSection(m_weekSection);
  setupSection(m_olderSection);

  setSearchPlaceholderText(tr("Search history..."));
  updateHeaderAndTitle();

  m_searchThrottle.setSingleShot(true);
  m_searchThrottle.setInterval(SEARCH_THROTTLE);
  connect(&m_searchThrottle, &QTimer::timeout, this, [this]() {
    if (std::exchange(m_searchPending, false)) search();
  });

  auto *browser = context()->services->browserExtension();
  connect(browser, &BrowserExtensionService::historyChanged, this, &BrowserHistoryViewHost::reload);
  connect(browser, &BrowserExtensionService::browsersChanged, this,
          &BrowserHistoryViewHost::handleBrowsersChanged);
}

void BrowserHistoryViewHost::loadInitialData() { handleBrowsersChanged(); }

void BrowserHistoryViewHost::textChanged(const QString &text) {
  m_query = text.toStdString();
  if (m_searchThrottle.isActive()) {
    m_searchPending = true;
    return;
  }
  search();
}

void BrowserHistoryViewHost::beforePop() {
  ListViewHost::beforePop();
  m_searchThrottle.stop();
  m_searchPending = false;
  context()->services->browserExtension()->clearHistoryResults();
}

bool BrowserHistoryViewHost::inputFilter(QKeyEvent *event) {
  if (vicinae::browser_ui::handleCycleBrowserKeyPress(
          event, context() ? context()->services->browserExtension() : nullptr,
          [this]() { cycleBrowser(); })) {
    return true;
  }
  return ListViewHost::inputFilter(event);
}

void BrowserHistoryViewHost::cycleBrowser() {
  vicinae::browser_ui::cycleSubViewBrowser(context(), m_browserFilter, [this]() { handleBrowsersChanged(); });
}

void BrowserHistoryViewHost::updateHeaderAndTitle() {
  const auto *service = context() ? context()->services->browserExtension() : nullptr;
  setNavigationTitle(vicinae::browser_ui::scopedViewTitle(tr("History"), service, m_browserFilter));
  if (service && !m_browserFilter.empty()) {
    if (const auto *b = service->browser(m_browserFilter)) {
      setSearchPlaceholderText(tr("Search %1 history...").arg(QString::fromStdString(b->name)));
      return;
    }
  }
  setSearchPlaceholderText(tr("Search history..."));
}

void BrowserHistoryViewHost::handleBrowsersChanged() {
  const auto *service = context()->services->browserExtension();
  if (!m_browserFilter.empty() && !service->browser(m_browserFilter) && !service->browsers().empty()) {
    m_browserFilter.clear();
  }
  updateHeaderAndTitle();
  const auto access = service->permissionAccess(BrowserExtensionService::HISTORY_PERMISSION, m_browserFilter);
  if (access != m_access) {
    m_access = access;
    emit accessChanged();
  }
  if (m_access == Access::Granted) search();
  reload();
}

void BrowserHistoryViewHost::search() {
  m_searchedQuery = m_query;
  m_searchThrottle.start();
  context()->services->browserExtension()->searchHistory(m_searchedQuery);
}

void BrowserHistoryViewHost::reload() {
  const auto *browser = context()->services->browserExtension();
  const bool fetching = browser->isFetchingHistory(m_browserFilter);
  setLoading(fetching);

  if (m_access != Access::Granted) {
    m_todaySection.setItems({});
    m_yesterdaySection.setItems({});
    m_weekSection.setItems({});
    m_olderSection.setItems({});
    setActions(emptyActionPanel());
    return;
  }

  auto items = browser->history(m_browserFilter);
  if (fetching && items.empty()) return;

  const QDate today = QDate::currentDate();
  std::vector<BrowserHistoryItem> todayItems;
  std::vector<BrowserHistoryItem> yesterdayItems;
  std::vector<BrowserHistoryItem> weekItems;
  std::vector<BrowserHistoryItem> olderItems;

  for (auto &item : items) {
    const QDate visitDate = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(item.lastVisitTime)).date();
    const qint64 daysAgo = visitDate.daysTo(today);
    if (daysAgo <= 0)
      todayItems.emplace_back(std::move(item));
    else if (daysAgo == 1)
      yesterdayItems.emplace_back(std::move(item));
    else if (daysAgo <= 7)
      weekItems.emplace_back(std::move(item));
    else
      olderItems.emplace_back(std::move(item));
  }

  const bool truncated = browser->isHistoryTruncated(m_browserFilter);
  m_olderSection.setTruncated(truncated);

  const bool applySearchFilter = m_searchedQuery != m_appliedQuery;
  if (applySearchFilter) m_appliedQuery = m_searchedQuery;

  const bool notify = !applySearchFilter;
  m_todaySection.setItems(std::move(todayItems), notify);
  m_yesterdaySection.setItems(std::move(yesterdayItems), notify);
  m_weekSection.setItems(std::move(weekItems), notify);
  m_olderSection.setItems(std::move(olderItems), notify);

  if (applySearchFilter) ListViewHost::textChanged(QString::fromStdString(m_appliedQuery));
}

void BrowserHistoryViewHost::toggleDetail() {
  m_detailVisible = !m_detailVisible;
  m_todaySection.setDetailVisible(m_detailVisible);
  m_yesterdaySection.setDetailVisible(m_detailVisible);
  m_weekSection.setDetailVisible(m_detailVisible);
  m_olderSection.setDetailVisible(m_detailVisible);
  command()->storage().setItem(DETAIL_STORAGE_KEY.toString(), m_detailVisible);
  model()->refreshActionPanel();
  emit detailChanged();
}

QVariantList BrowserHistoryViewHost::detailMetadata() const {
  if (!m_selected) return {};

  QVariantList metadata;
  const QString cleanUrl = QString::fromStdString(vicinae::browser::stripTrackingParams(m_selected->url));

  metadata.emplace_back(QVariantMap{{QStringLiteral("label"), tr("Title")},
                                    {QStringLiteral("value"), QString::fromStdString(m_selected->title)}});
  metadata.emplace_back(QVariantMap{{QStringLiteral("type"), QStringLiteral("link")},
                                    {QStringLiteral("label"), tr("URL")},
                                    {QStringLiteral("value"), cleanUrl},
                                    {QStringLiteral("url"), QString::fromStdString(m_selected->url)}});

  if (m_selected->lastVisitTime > 0) {
    const auto visited = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(m_selected->lastVisitTime));
    metadata.emplace_back(
        QVariantMap{{QStringLiteral("label"), tr("Last Visited")},
                    {QStringLiteral("value"), QLocale().toString(visited, QLocale::ShortFormat)}});
  }

  metadata.emplace_back(QVariantMap{{QStringLiteral("label"), tr("Total Visits")},
                                    {QStringLiteral("value"), QLocale().toString(m_selected->visitCount)}});
  if (m_selected->typedCount.value_or(0) > 0) {
    metadata.emplace_back(
        QVariantMap{{QStringLiteral("label"), tr("Typed Directly")},
                    {QStringLiteral("value"), QLocale().toString(*m_selected->typedCount)}});
  }

  return metadata;
}

QString BrowserHistoryViewHost::emptyTitle() const {
  return vicinae::browser_ui::permissionEmptyTitle(m_access, permissionCfg());
}

QString BrowserHistoryViewHost::emptyDescription() const {
  return vicinae::browser_ui::permissionEmptyDescription(m_access, permissionCfg());
}

ImageUrl BrowserHistoryViewHost::emptyIcon() const {
  return vicinae::browser_ui::permissionEmptyIcon(m_access, permissionCfg());
}

std::unique_ptr<ActionPanelState> BrowserHistoryViewHost::emptyActionPanel() {
  auto panel = vicinae::browser_ui::buildPermissionEmptyActions(
      context(), m_access, BrowserExtensionService::HISTORY_PERMISSION, m_browserFilter);
  if (!panel) panel = std::make_unique<ListActionPanelState>();
  vicinae::browser_ui::addCycleBrowserAction(
      panel.get(), context() ? context()->services->browserExtension() : nullptr,
      [this]() { cycleBrowser(); });
  return panel;
}

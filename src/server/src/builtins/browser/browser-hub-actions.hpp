#pragma once
#include "builtins/browser/web-suggest-client.hpp"
#include "services/browser-extension-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action-panel-state.hpp"
#include "ui/views/section-source.hpp"
#include <QCoreApplication>
#include <QString>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class ApplicationContext;
class BrowserExtensionService;
class ToastService;
class QKeyEvent;

namespace vicinae::browser_ui {

inline DynamicColor luckyPinkColor() {
  return {QStringLiteral("#DB2777"), QStringLiteral("#EC4899")};
}

enum class UrlOpenTarget { NewTab, CurrentTab, Background, FocusPopup };

struct HubNavCallbacks {
  std::string activeBrowserId;
  bool canCycleBrowser = false;
  bool canCycleWindow = false;
  bool canToggleCollapse = false;
  bool groupsCollapsed = false;
  bool canToggleSearchMode = false;
  bool inWebSearchMode = false;
  bool canClearSearch = false;

  std::function<void()> onCycleBrowser;
  std::function<void()> onCycleWindow;
  std::function<void()> onToggleCollapseGroups;
  std::function<void()> onToggleSearchMode;
  std::function<void()> onClearSearch;
};

void openUrlOnServices(
    BrowserExtensionService *service, ToastService *toast, const std::string &browserId,
    std::optional<int> windowId, const std::string &url, UrlOpenTarget target,
    const std::optional<BrowserExtensionService::BrowserTab> &targetTab = std::nullopt);

void openUrlInConnectedBrowser(
    ApplicationContext *ctx, const std::string &browserId, std::optional<int> windowId,
    const std::string &url, UrlOpenTarget target,
    const std::optional<BrowserExtensionService::BrowserTab> &targetTab = std::nullopt);

void appendHubNavigationActions(ActionPanelState *panel, const HubNavCallbacks &cb);

std::function<void(const std::expected<void, std::string> &)>
makeToastCallback(ToastService *toast, QString errorPrefix, QString successMessage = {});

bool handleSearchAndClearKeyPress(QKeyEvent *event, bool allowSlashToggle, const QString &currentQuery,
                                  const QString &clearToastText, const std::function<void()> &onToggleMode,
                                  const std::function<void()> &onClearSearch);

QString scopedViewTitle(const QString &baseTitle, const BrowserExtensionService *service,
                        const std::string &browserFilter);

std::string nextCycleBrowserId(const BrowserExtensionService *service, const std::string &currentBrowserId);

void cycleSubViewBrowser(ApplicationContext *ctx, std::string &browserFilter,
                         const std::function<void()> &onUpdated);

bool handleCycleBrowserKeyPress(QKeyEvent *event, const BrowserExtensionService *service,
                                const std::function<void()> &onCycle);

void addCycleBrowserAction(ActionPanelState *panel, const BrowserExtensionService *service,
                           const std::function<void()> &onCycle);

} // namespace vicinae::browser_ui

class BrowserWebSearchSection : public SectionSource {
  Q_DECLARE_TR_FUNCTIONS(BrowserWebSearchSection)

public:
  void setHubCallbacks(vicinae::browser_ui::HubNavCallbacks cb) { m_hubCallbacks = std::move(cb); }
  void setOnFillQuery(std::function<void(const QString &)> cb) { m_onFillQuery = std::move(cb); }
  void setOnAfterOpen(std::function<void()> cb) { m_onAfterOpen = std::move(cb); }

  void setScope(std::string browserId, QString browserName, std::optional<int> windowId);
  void setSpecificTargetTab(std::optional<BrowserExtensionService::BrowserTab> tab);
  void setQueryAndSuggestions(const QString &query, const std::vector<WebSuggestion> &suggestions);
  void clear();

  QString sectionName() const override;
  int count() const override { return static_cast<int>(m_rows.size()); }

  QString itemId(int i) const override { return m_rows[i].id; }
  QString itemTitle(int i) const override { return m_rows[i].title; }
  QString itemSubtitle(int i) const override { return m_rows[i].subtitle; }
  std::optional<ImageURL> itemIcon(int i) const override { return m_rows[i].icon; }
  AccessoryList itemAccessories(int i) const override { return m_rows[i].accessories; }
  std::unique_ptr<ActionPanelState> actionPanel(int i) const override;

private:
  struct Row {
    enum class Kind { OpenUrl, SearchGoogle, LuckySearch, InternalPage, Suggestion };
    Kind kind;
    QString id;
    QString title;
    QString subtitle;
    QString url;
    QString fillQuery;
    ImageURL icon;
    AccessoryList accessories;
  };

  std::vector<Row> m_rows;
  QString m_query;
  bool m_isLucky = false;
  std::string m_browserId;
  QString m_browserName;
  std::optional<int> m_windowId;
  std::optional<BrowserExtensionService::BrowserTab> m_targetTab;
  vicinae::browser_ui::HubNavCallbacks m_hubCallbacks;
  std::function<void(const QString &)> m_onFillQuery;
  std::function<void()> m_onAfterOpen;
};

#pragma once
#include <QtQml/qqmlregistration.h>
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-tabs-model.hpp"
#include "builtins/browser/web-suggest-client.hpp"
#include "ui/image/image-url.hpp"
#include "ui/quick/completion-model.hpp"
#include "ui/views/list-view-host.hpp"
#include <QTimer>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class BrowserTabsViewHost : public ListViewHost {
  Q_OBJECT
  QML_NAMED_ELEMENT(BrowserTabsViewHost)
  QML_UNCREATABLE("")
  Q_PROPERTY(CompletionModel *scopeFilterModel READ scopeFilterModel CONSTANT)
  Q_PROPERTY(QString currentScopeId READ currentScopeId NOTIFY scopeChanged)
  Q_PROPERTY(bool showScopeAccessory READ showScopeAccessory NOTIFY scopeChanged)
  Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY emptyStateChanged)
  Q_PROPERTY(QString emptyDescription READ emptyDescription NOTIFY emptyStateChanged)
  Q_PROPERTY(ImageUrl emptyIcon READ emptyIcon NOTIFY emptyStateChanged)

signals:
  void scopeChanged();
  void emptyStateChanged();

public:
  enum class SearchMode { Filter, WebSearch };

  QUrl qmlComponentUrl() const override;
  QUrl qmlSearchAccessoryUrl() const override;
  QVariantMap qmlProperties() override;
  void initialize() override;
  void loadInitialData() override;
  void onReactivated() override;
  void onActivate() override;
  void onDeactivate() override;
  void beforePop() override;
  void textChanged(const QString &text) override;
  bool inputFilter(QKeyEvent *event) override;

  CompletionModel *scopeFilterModel() { return &m_scopeFilterModel; }
  QString currentScopeId() const { return m_currentScopeId; }
  bool showScopeAccessory() const;
  QString emptyTitle() const;
  QString emptyDescription() const;
  ImageUrl emptyIcon() const;

  Q_INVOKABLE void setScopeFilter(const QString &id);

protected:
  std::unique_ptr<ActionPanelState> emptyActionPanel() override;

private:
  void scheduleReload();
  void reload(bool preserveSelection = false);
  void syncSections(const std::vector<WebSuggestion> &suggestions = {}, bool preserveSelection = false);
  void attachSources(const std::vector<SectionSource *> &sources);
  void detachAllSources();
  void updateMediaTimer();
  void rebuildScopeModel();
  void updatePlaceholder();
  void toggleSearchMode();
  void clearSearchWithToast();
  void toggleCollapseGroups();
  void cycleBrowser();
  void cycleWindow();
  vicinae::browser_ui::HubNavCallbacks makeHubCallbacks() const;
  struct WindowTarget {
    std::string browserId;
    int windowId = 0;
  };
  std::vector<WindowTarget> cycleableWindowTargets() const;
  void saveScopeSelection();
  std::string effectiveBrowserId() const;
  QString effectiveBrowserName() const;
  QString scopeLabel() const;

  BrowserCollapsedGroupsSection m_groupsSection;
  BrowserTabsSection m_tabsSection{BrowserTabsSection::Kind::Tabs};
  std::vector<std::unique_ptr<BrowserTabsSection>> m_domainSections;
  std::vector<SectionSource *> m_attachedSources;
  BrowserWebSearchSection m_webSection;
  WebSuggestClient m_suggestClient;
  CompletionModel m_scopeFilterModel{this};
  QTimer m_mediaTimer{this};
  QTimer m_reloadTimer{this};
  bool m_isViewActive = true;
  bool m_hasActiveUnpausedMedia = false;

  SearchMode m_searchMode = SearchMode::WebSearch;
  static constexpr int ALL_WINDOWS_SENTINEL = -1;
  bool m_collapseGroups = false;
  bool m_explicitExpandGroups = false;
  std::string m_selectedBrowserId;
  std::optional<std::string> m_selectedWindowBrowserId;
  std::optional<int> m_selectedWindowId;
  std::unordered_map<std::string, int> m_windowFilters;
  QString m_currentScopeId;
  QString m_currentQuery;
  bool m_isLuckyOnboarding = false;
  bool m_wasExplicitBang = false;
  std::vector<WebSuggestion> m_lastSuggestions;
};

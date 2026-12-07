#pragma once
#include <QtQml/qqmlregistration.h>
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-tabs-model.hpp"
#include "builtins/browser/web-suggest-client.hpp"
#include "services/browser-extension-service.hpp"
#include "ui/image/image-url.hpp"
#include "ui/quick/completion-model.hpp"
#include "ui/views/list-view-host.hpp"
#include <optional>
#include <string>
#include <vector>

class BrowserGroupDetailViewHost : public ListViewHost {
  Q_OBJECT
  QML_NAMED_ELEMENT(BrowserGroupDetailViewHost)
  QML_UNCREATABLE("")

public:
  BrowserGroupDetailViewHost(std::string browserId, int groupId);

  QString initialNavigationTitle() const override;
  ImageURL initialNavigationIcon() const override;
  void initialize() override;
  void loadInitialData() override;
  void onReactivated() override;
  bool inputFilter(QKeyEvent *event) override;

protected:
  std::unique_ptr<ActionPanelState> emptyActionPanel() override;

private:
  void reload();

  std::string m_browserId;
  int m_groupId = -1;
  BrowserTabsSection m_tabsSection{BrowserTabsSection::Kind::GroupTabs};
  bool m_popping = false;
};

class BrowserTabSearchViewHost : public ListViewHost {
  Q_OBJECT
  QML_NAMED_ELEMENT(BrowserTabSearchViewHost)
  QML_UNCREATABLE("")
  Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY emptyStateChanged)
  Q_PROPERTY(QString emptyDescription READ emptyDescription NOTIFY emptyStateChanged)
  Q_PROPERTY(ImageUrl emptyIcon READ emptyIcon NOTIFY emptyStateChanged)

signals:
  void emptyStateChanged();

public:
  explicit BrowserTabSearchViewHost(BrowserExtensionService::BrowserTab tab);

  QString initialNavigationTitle() const override;
  ImageURL initialNavigationIcon() const override;
  QUrl qmlComponentUrl() const override;
  QVariantMap qmlProperties() override;
  void initialize() override;
  void loadInitialData() override;
  void onDeactivate() override;
  void beforePop() override;
  void textChanged(const QString &text) override;
  bool inputFilter(QKeyEvent *event) override;

  QString emptyTitle() const;
  QString emptyDescription() const;
  ImageUrl emptyIcon() const;

protected:
  std::unique_ptr<ActionPanelState> emptyActionPanel() override;

private:
  void refreshResults(const std::vector<WebSuggestion> &suggestions = {});
  bool isLuckyOnboarding() const;

  BrowserExtensionService::BrowserTab m_tab;
  BrowserWebSearchSection m_webSection;
  WebSuggestClient m_suggestClient;
  QString m_currentQuery;
  bool m_isLuckyOnboarding = false;
};

class BrowserPageInputSection : public SectionSource {
  Q_DECLARE_TR_FUNCTIONS(BrowserPageInputSection)

public:
  void setState(const BrowserExtensionService::BrowserTab &tab, const QString &inputId,
                const QString &inputLabel, const QString &query,
                const std::vector<WebSuggestion> &suggestions);
  void setOnFillQuery(std::function<void(const QString &)> cb) { m_onFillQuery = std::move(cb); }

  QString sectionName() const override;
  int count() const override { return static_cast<int>(m_rows.size()); }

  QString itemId(int i) const override { return m_rows[i].id; }
  QString itemTitle(int i) const override { return m_rows[i].title; }
  QString itemSubtitle(int i) const override { return m_rows[i].subtitle; }
  std::optional<ImageURL> itemIcon(int i) const override { return m_rows[i].icon; }
  std::unique_ptr<ActionPanelState> actionPanel(int i) const override;

private:
  struct Row {
    QString id;
    QString title;
    QString subtitle;
    QString queryText;
    bool focusOnly = false;
    ImageURL icon;
  };

  BrowserExtensionService::BrowserTab m_tab;
  QString m_inputId;
  QString m_inputLabel;
  std::vector<Row> m_rows;
  std::function<void(const QString &)> m_onFillQuery;
};

class BrowserPageInputSearchViewHost : public ListViewHost {
  Q_OBJECT
  QML_NAMED_ELEMENT(BrowserPageInputSearchViewHost)
  QML_UNCREATABLE("")
  Q_PROPERTY(CompletionModel *inputFilterModel READ inputFilterModel CONSTANT)
  Q_PROPERTY(QString currentInputId READ currentInputId NOTIFY inputStateChanged)
  Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY inputStateChanged)
  Q_PROPERTY(QString emptyDescription READ emptyDescription NOTIFY inputStateChanged)
  Q_PROPERTY(ImageUrl emptyIcon READ emptyIcon NOTIFY inputStateChanged)

signals:
  void inputStateChanged();

public:
  explicit BrowserPageInputSearchViewHost(BrowserExtensionService::BrowserTab tab);

  QString initialNavigationTitle() const override;
  ImageURL initialNavigationIcon() const override;
  QUrl qmlComponentUrl() const override;
  QUrl qmlSearchAccessoryUrl() const override;
  QVariantMap qmlProperties() override;
  void initialize() override;
  void loadInitialData() override;
  void textChanged(const QString &text) override;
  bool inputFilter(QKeyEvent *event) override;

  CompletionModel *inputFilterModel() { return &m_inputFilterModel; }
  QString currentInputId() const { return m_currentInputId; }
  QString emptyTitle() const;
  QString emptyDescription() const;
  ImageUrl emptyIcon() const;

  Q_INVOKABLE void setInputFilter(const QString &id);

protected:
  std::unique_ptr<ActionPanelState> emptyActionPanel() override;

private:
  void rebuildSection(const std::vector<WebSuggestion> &suggestions = {});

  BrowserExtensionService::BrowserTab m_tab;
  std::vector<ipc_gen::BrowserPageInputInfo> m_inputs;
  CompletionModel m_inputFilterModel{this};
  QString m_currentInputId;
  QString m_currentInputLabel;
  QString m_scanError;
  bool m_scanning = true;
  bool m_needsHostPermission = false;
  QString m_query;
  BrowserPageInputSection m_section;
  WebSuggestClient m_suggestClient;
};

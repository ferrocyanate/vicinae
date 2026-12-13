#pragma once
#include <QtQml/qqmlregistration.h>
#include "services/browser-extension-service.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "theme/colors.hpp"
#include "ui/image/image-url.hpp"
#include "ui/views/fuzzy-section.hpp"
#include "ui/views/list-view-host.hpp"
#include <QCoreApplication>
#include <string>

using BrowserSessionEntry = BrowserExtensionService::BrowserSessionEntry;
using BrowserReadingListItem = BrowserExtensionService::BrowserReadingListItem;

template <> struct fuzzy::FuzzySearchable<BrowserSessionEntry> {
  static fuzzy::Match score(const BrowserSessionEntry &e, const fuzzy::Query &q) {
    if (e.isWindow && e.windowTabs && !e.windowTabs->empty()) {
      return fuzzy::scoreWeighted({{e.windowTabs->front().title, 1.0}, {e.windowTabs->front().url, 0.6}}, q);
    }
    if (e.tab) { return fuzzy::scoreWeighted({{e.tab->title, 1.0}, {e.tab->url, 0.7}}, q); }
    return {};
  }
};

template <> struct fuzzy::FuzzySearchable<BrowserReadingListItem> {
  static fuzzy::Match score(const BrowserReadingListItem &item, const fuzzy::Query &q) {
    return fuzzy::scoreWeighted({{item.title, 1.0}, {item.url, 0.7}}, q);
  }
};

class BrowserSessionsSection : public FuzzySection<BrowserSessionEntry> {
  Q_DECLARE_TR_FUNCTIONS(BrowserSessionsSection)

public:
  QString sectionName() const override { return tr("Recently Closed ({count})"); }

protected:
  QString displayId(const BrowserSessionEntry &e) const override;
  QString displayTitle(const BrowserSessionEntry &e) const override;
  QString displaySubtitle(const BrowserSessionEntry &e) const override;
  std::optional<ImageURL> displayIcon(const BrowserSessionEntry &e) const override;
  AccessoryList displayAccessories(const BrowserSessionEntry &e) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserSessionEntry &e) const override;
};

class BrowserReadingListSection : public FuzzySection<BrowserReadingListItem> {
  Q_DECLARE_TR_FUNCTIONS(BrowserReadingListSection)

public:
  QString sectionName() const override { return tr("Reading List ({count})"); }

protected:
  QString displayId(const BrowserReadingListItem &item) const override;
  QString displayTitle(const BrowserReadingListItem &item) const override;
  QString displaySubtitle(const BrowserReadingListItem &item) const override;
  std::optional<ImageURL> displayIcon(const BrowserReadingListItem &item) const override;
  AccessoryList displayAccessories(const BrowserReadingListItem &item) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserReadingListItem &item) const override;
};

class BrowserSessionsViewHost : public ListViewHost {
  Q_OBJECT
  QML_NAMED_ELEMENT(BrowserSessionsViewHost)
  QML_UNCREATABLE("")
  Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY accessChanged)
  Q_PROPERTY(QString emptyDescription READ emptyDescription NOTIFY accessChanged)
  Q_PROPERTY(ImageUrl emptyIcon READ emptyIcon NOTIFY accessChanged)

signals:
  void accessChanged();

public:
  explicit BrowserSessionsViewHost(std::string browserFilter = {});
  QUrl qmlComponentUrl() const override;
  QString initialNavigationTitle() const override;
  ImageURL initialNavigationIcon() const override {
    return ImageURL(BuiltinIcon::RotateAntiClockwise).setBackgroundTint(SemanticColor::Red);
  }
  QVariantMap qmlProperties() override;
  void initialize() override;
  void loadInitialData() override;
  bool inputFilter(QKeyEvent *event) override;

  QString emptyTitle() const;
  QString emptyDescription() const;
  ImageUrl emptyIcon() const;

protected:
  std::unique_ptr<ActionPanelState> emptyActionPanel() override;

private:
  using Access = BrowserExtensionService::PermissionAccess;

  void handleBrowsersChanged();
  void cycleBrowser();
  void updateHeaderAndTitle();
  void reload();

  std::string m_browserFilter;
  BrowserSessionsSection m_sessionsSection;
  BrowserReadingListSection m_readingListSection;
  Access m_access = Access::Granted;
};

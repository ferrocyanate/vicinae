#pragma once
#include "services/browser-extension-service.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "theme/colors.hpp"
#include "ui/views/fuzzy-section.hpp"
#include "ui/views/list-view-host.hpp"
#include <QCoreApplication>
#include <string>

struct BrowserWindowEntry {
  BrowserExtensionService::BrowserWindow window;
  QString browserName;
  int tabCount = 0;
  bool showBrowserBadge = false;
};

struct BrowserTabGroupEntry {
  BrowserExtensionService::BrowserTabGroup group;
  QString browserName;
  std::optional<int> firstTabId;
  int tabCount = 0;
  bool showBrowserBadge = false;
};

template <> struct fuzzy::FuzzySearchable<BrowserWindowEntry> {
  static fuzzy::Match score(const BrowserWindowEntry &e, const fuzzy::Query &q) {
    const std::string title = e.window.activeTabTitle.value_or("");
    return fuzzy::scoreWeighted({{title, 1.0}, {e.browserName.toStdString(), 0.7}}, q);
  }
};

template <> struct fuzzy::FuzzySearchable<BrowserTabGroupEntry> {
  static fuzzy::Match score(const BrowserTabGroupEntry &e, const fuzzy::Query &q) {
    const std::string title = e.group.title.value_or("Untitled Group");
    return fuzzy::scoreWeighted({{title, 1.0}, {e.group.color, 0.5}}, q);
  }
};

class BrowserWindowsSection : public FuzzySection<BrowserWindowEntry> {
  Q_DECLARE_TR_FUNCTIONS(BrowserWindowsSection)

public:
  QString sectionName() const override { return tr("Browser Windows ({count})"); }

protected:
  QString displayId(const BrowserWindowEntry &e) const override;
  QString displayTitle(const BrowserWindowEntry &e) const override;
  QString displaySubtitle(const BrowserWindowEntry &e) const override;
  std::optional<ImageURL> displayIcon(const BrowserWindowEntry &e) const override;
  AccessoryList displayAccessories(const BrowserWindowEntry &e) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserWindowEntry &e) const override;
};

class BrowserTabGroupsSection : public FuzzySection<BrowserTabGroupEntry> {
  Q_DECLARE_TR_FUNCTIONS(BrowserTabGroupsSection)

public:
  QString sectionName() const override { return tr("Tab Groups ({count})"); }

protected:
  QString displayId(const BrowserTabGroupEntry &e) const override;
  QString displayTitle(const BrowserTabGroupEntry &e) const override;
  QString displaySubtitle(const BrowserTabGroupEntry &e) const override;
  std::optional<ImageURL> displayIcon(const BrowserTabGroupEntry &e) const override;
  AccessoryList displayAccessories(const BrowserTabGroupEntry &e) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserTabGroupEntry &e) const override;
};

class BrowserWindowsViewHost : public ListViewHost {
  Q_OBJECT

public:
  explicit BrowserWindowsViewHost(std::string browserFilter = {});
  QString initialNavigationTitle() const override;
  ImageURL initialNavigationIcon() const override {
    return ImageURL(BuiltinIcon::AppWindowList).setBackgroundTint(SemanticColor::Red);
  }
  void initialize() override;
  void loadInitialData() override;
  bool inputFilter(QKeyEvent *event) override;

protected:
  std::unique_ptr<ActionPanelState> emptyActionPanel() override;

private:
  void cycleBrowser();
  void updateHeaderAndTitle();
  void reload();

  std::string m_browserFilter;
  BrowserWindowsSection m_windowsSection;
  BrowserTabGroupsSection m_groupsSection;
};

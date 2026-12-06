#pragma once
#include "actions/browser-tab-actions.hpp"
#include "services/browser-extension-service.hpp"
#include "ui/views/fuzzy-section.hpp"
#include "ui/views/section-source.hpp"
#include <QCoreApplication>
#include <QString>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using BrowserTab = BrowserExtensionService::BrowserTab;

struct BrowserCollapsedGroupEntry {
  BrowserExtensionService::BrowserTabGroup group;
  QString browserName;
  QString hostsSummary;
  std::vector<int> tabIds;
  double maxLastAccessed = 0.0;
  bool hasCurrentTab = false;
  bool showBrowserBadge = false;
};

struct BrowserTabEntry {
  bool isCollapsedGroup = false;
  BrowserTab tab;
  BrowserCollapsedGroupEntry collapsedGroup;
  double frecency = 0.0;
  std::optional<BrowserExtensionService::BrowserTabGroup> group;
  std::optional<BrowserExtensionService::BrowserMediaItem> media;
  std::optional<BrowserExtensionService::BrowserWindow> window;
  QString browserName;
  QString hostLower;
  bool isCurrentTab = false;
  bool showBrowserBadge = false;

  double sortLastAccessed() const {
    return isCollapsedGroup ? collapsedGroup.maxLastAccessed : tab.lastAccessed;
  }
};

template <> struct fuzzy::FuzzySearchable<BrowserCollapsedGroupEntry> {
  static fuzzy::Match score(const BrowserCollapsedGroupEntry &entry, const fuzzy::Query &query) {
    const std::string title = entry.group.title.value_or("");
    return fuzzy::scoreWeighted({{title, 1.0}, {entry.hostsSummary.toStdString(), 0.7}}, query);
  }
};

template <> struct fuzzy::FuzzySearchable<BrowserTabEntry> {
  static fuzzy::Match score(const BrowserTabEntry &entry, const fuzzy::Query &query) {
    if (entry.isCollapsedGroup) {
      return fuzzy::FuzzySearchable<BrowserCollapsedGroupEntry>::score(entry.collapsedGroup, query);
    }
    return fuzzy::scoreWeighted(
        {{entry.tab.url, 1.0}, {entry.tab.effectiveTitle(), 0.9}, {entry.tab.title, 0.7}}, query);
  }
};

class BrowserTabsSection : public FuzzySection<BrowserTabEntry> {
  Q_DECLARE_TR_FUNCTIONS(BrowserTabsSection)

public:
  enum class Kind { PlayingMedia, Tabs, GroupTabs, Custom };

  explicit BrowserTabsSection(Kind kind = Kind::Tabs) : m_kind(kind) {}

  void setCustomSectionName(QString name) {
    m_kind = Kind::Custom;
    m_customSectionName = std::move(name);
  }
  void setTabActionOptions(BrowserTabActionOptions options) { m_actionOptions = std::move(options); }

  QString sectionName() const override;

protected:
  void sortFiltered() override;
  QString displayId(const BrowserTabEntry &entry) const override;
  QString displayTitle(const BrowserTabEntry &entry) const override;
  QString displaySubtitle(const BrowserTabEntry &entry) const override;
  std::optional<ImageURL> displayIcon(const BrowserTabEntry &entry) const override;
  AccessoryList displayAccessories(const BrowserTabEntry &entry) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserTabEntry &entry) const override;

private:
  Kind m_kind;
  QString m_customSectionName;
  BrowserTabActionOptions m_actionOptions;
};

class BrowserCollapsedGroupsSection : public FuzzySection<BrowserCollapsedGroupEntry> {
  Q_DECLARE_TR_FUNCTIONS(BrowserCollapsedGroupsSection)

public:
  void setOnToggleCollapse(std::function<void()> cb) { m_onToggleCollapse = std::move(cb); }
  void setAppendHubNavActions(std::function<void(ActionPanelState *)> cb) { m_appendHubNav = std::move(cb); }

  QString sectionName() const override { return tr("Collapsed Tab Groups ({count})"); }

protected:
  void sortFiltered() override;
  QString displayId(const BrowserCollapsedGroupEntry &entry) const override;
  QString displayTitle(const BrowserCollapsedGroupEntry &entry) const override;
  QString displaySubtitle(const BrowserCollapsedGroupEntry &entry) const override;
  std::optional<ImageURL> displayIcon(const BrowserCollapsedGroupEntry &entry) const override;
  AccessoryList displayAccessories(const BrowserCollapsedGroupEntry &entry) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserCollapsedGroupEntry &entry) const override;

private:
  std::function<void()> m_onToggleCollapse;
  std::function<void(ActionPanelState *)> m_appendHubNav;
};

#include "builtins/browser/browser-tabs-model.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-permission-guard.hpp"
#include "builtins/browser/browser-prompt-form-view-host.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "builtins/browser/browser-sub-views.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "ui/action-panel/action.hpp"
#include <algorithm>
#include <cmath>

using namespace vicinae::browser;

namespace {

QString collapsedGroupTitle(const BrowserCollapsedGroupEntry &entry) {
  if (entry.group.title && !entry.group.title->empty()) { return QString::fromStdString(*entry.group.title); }
  return QCoreApplication::translate("BrowserTabsSection", "Tab Group #%1").arg(entry.group.id);
}

ImageURL collapsedGroupIcon(const BrowserCollapsedGroupEntry &entry) {
  return vicinae::browser_ui::browserIconWithColor(
      vicinae::browser_ui::BrowserIconId::CollapsedGroup,
      vicinae::browser_ui::tabGroupSemanticColor(entry.group.color), true);
}

AccessoryList collapsedGroupAccessories(const BrowserCollapsedGroupEntry &entry, bool isCurrentTab) {
  AccessoryList list;
  if (entry.showBrowserBadge && !entry.browserName.isEmpty()) { list.push_back({.text = entry.browserName}); }
  if (isCurrentTab) {
    list.push_back({
        .tooltip = QCoreApplication::translate("BrowserTabsSection", "Active Tab"),
        .icon = vicinae::browser_ui::browserIconImage(vicinae::browser_ui::BrowserIconId::TabActiveDot, false),
    });
  }
  list.push_back({
      .text = QCoreApplication::translate("BrowserTabsSection", "%1 tabs").arg(entry.tabIds.size()),
      .color = vicinae::browser_ui::tabGroupSemanticColor(entry.group.color),
      .fillBackground = true,
  });
  return list;
}

std::unique_ptr<ActionPanelState>
buildCollapsedGroupPanel(const BrowserCollapsedGroupEntry &entry,
                         const std::function<void()> &onToggleCollapse,
                         const std::function<void(ActionPanelState *)> &appendHubNav) {
  auto panel = std::make_unique<ListActionPanelState>();
  auto *sec = panel->createSection();

  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  auto *openGroup = new StaticAction(
      QCoreApplication::translate("BrowserCollapsedGroupsSection", "Open Tab Group"), BuiltinIcon::Layers,
      [bId = entry.group.browserId, gId = entry.group.id](ApplicationContext *c) {
        c->navigation->pushView(new BrowserGroupDetailViewHost(bId, gId));
      });
  reg->apply(openGroup, SId::GroupOpen);
  sec->addAction(openGroup);

  auto *editGroup = new StaticAction(
      QCoreApplication::translate("BrowserCollapsedGroupsSection", "Edit Group Name & Color..."),
      BuiltinIcon::Pencil, [g = entry.group](ApplicationContext *c) {
        BrowserPromptConfig cfg{
            .submitLabel = QCoreApplication::translate("BrowserCollapsedGroupsSection", "Save Group"),
            .primaryLabel = QCoreApplication::translate("BrowserCollapsedGroupsSection", "Group Name"),
            .primaryPlaceholder =
                QCoreApplication::translate("BrowserCollapsedGroupsSection", "Optional title"),
            .primaryInitialValue = QString::fromStdString(g.title.value_or("")),
            .hasDropdown = true,
            .dropdownLabel = QCoreApplication::translate("BrowserCollapsedGroupsSection", "Color"),
            .dropdownItems = vicinae::browser_ui::tabGroupColorItems(),
            .dropdownInitialId = QString::fromStdString(g.color),
        };
        auto *form = new BrowserPromptFormViewHost(
            std::move(cfg),
            [g, c](const QString &name, const QString &, const QString &color) -> std::optional<QString> {
              const auto toast = c->services->toastService();
              c->services->browserExtension()
                  ->updateTabGroup(g.browserId, g.id, name.trimmed().toStdString(), color.toStdString(),
                                   std::nullopt)
                  .then(toast, [toast](const std::expected<void, std::string> &res) {
                    if (!res)
                      toast->failure(QString::fromStdString(res.error()));
                    else
                      toast->success(QCoreApplication::translate("BrowserCollapsedGroupsSection",
                                                                 "Tab group updated"));
                  });
              return std::nullopt;
            });
        c->navigation->pushView(form);
      });
  reg->apply(editGroup, SId::GroupEdit);
  sec->addAction(editGroup);

  auto *ungroupAll = new StaticAction(
      QCoreApplication::translate("BrowserCollapsedGroupsSection", "Ungroup All Tabs"), BuiltinIcon::Tag,
      [bId = entry.group.browserId, tabIds = entry.tabIds](ApplicationContext *c) {
        const auto toast = c->services->toastService();
        c->services->browserExtension()
            ->ungroupTabs(bId, tabIds)
            .then(toast, [toast](const std::expected<void, std::string> &res) {
              if (!res)
                toast->failure(QString::fromStdString(res.error()));
              else
                toast->success(
                    QCoreApplication::translate("BrowserCollapsedGroupsSection", "Tabs ungrouped"));
            });
      });
  reg->apply(ungroupAll, SId::GroupUngroupAll);
  sec->addAction(ungroupAll);

  auto *closeGroup = new StaticAction(
      QCoreApplication::translate("BrowserCollapsedGroupsSection", "Close All Tabs in Group"),
      BuiltinIcon::Trash, [bId = entry.group.browserId, tabIds = entry.tabIds](ApplicationContext *c) {
        auto doClose = [c, bId, tabIds]() {
          const auto toast = c->services->toastService();
          for (size_t idx = 0; idx < tabIds.size(); ++idx) {
            const bool isLast = (idx + 1 == tabIds.size());
            const size_t count = tabIds.size();
            c->services->browserExtension()->closeTab(bId, tabIds[idx]).then(
                toast, [toast, isLast, count](const std::expected<void, std::string> &res) {
                  if (!res)
                    toast->failure(QString::fromStdString(res.error()));
                  else if (isLast)
                    toast->success(
                        QCoreApplication::translate("BrowserCollapsedGroupsSection", "Closed %1 tabs")
                            .arg(count));
                });
          }
        };
        if (tabIds.size() > 3) {
          c->navigation->confirmAlert(
              QCoreApplication::translate("BrowserCollapsedGroupsSection", "Close %1 tabs?")
                  .arg(tabIds.size()),
              QCoreApplication::translate("BrowserCollapsedGroupsSection",
                                          "Every tab in this group will be closed."),
              doClose);
        } else {
          doClose();
        }
      });
  reg->apply(closeGroup, SId::GroupCloseAll);
  sec->addAction(closeGroup);

  if (appendHubNav) {
    appendHubNav(panel.get());
  } else if (onToggleCollapse) {
    auto *expandAct = new StaticAction(
        QCoreApplication::translate("BrowserCollapsedGroupsSection", "Expand All Groups"),
        BuiltinIcon::ChevronDown, [fn = onToggleCollapse](ApplicationContext *) { fn(); });
    reg->apply(expandAct, SId::HubToggleCollapse);
    sec->addAction(expandAct);
  }

  return panel;
}

} // namespace

QString BrowserTabsSection::sectionName() const {
  switch (m_kind) {
  case Kind::PlayingMedia:
    return tr("Playing Media ({count})");
  case Kind::GroupTabs:
    return tr("Group Tabs ({count})");
  case Kind::Tabs:
    return tr("Tabs ({count})");
  case Kind::Custom:
    return m_customSectionName;
  }
  return tr("Tabs ({count})");
}

void BrowserTabsSection::sortFiltered() {
  if (m_query.empty()) {
    std::ranges::stable_sort(m_filtered, [&](const Scored<int> &a, const Scored<int> &b) {
      const auto &ta = m_items[a.data];
      const auto &tb = m_items[b.data];
      if (ta.isCurrentTab != tb.isCurrentTab) return ta.isCurrentTab;
      return ta.sortLastAccessed() > tb.sortLastAccessed();
    });
    return;
  }

  for (auto &entry : m_filtered) {
    entry.score += std::min<int>(static_cast<int>(m_items[entry.data].frecency / 15.0), 120);
  }
  std::ranges::stable_sort(m_filtered, std::greater{}, &Scored<int>::score);
}

QString BrowserTabsSection::displayId(const BrowserTabEntry &entry) const {
  if (entry.isCollapsedGroup) { return QString::fromStdString(entry.collapsedGroup.group.uniqueId()); }
  return QString::fromStdString(entry.tab.uniqueId());
}

QString BrowserTabsSection::displayTitle(const BrowserTabEntry &entry) const {
  if (entry.isCollapsedGroup) { return collapsedGroupTitle(entry.collapsedGroup); }
  const auto &title = entry.tab.effectiveTitle();
  return title.empty() ? entry.tab.host() : QString::fromStdString(title);
}

QString BrowserTabsSection::displaySubtitle(const BrowserTabEntry &entry) const {
  if (entry.isCollapsedGroup) { return {}; }
  if (entry.tab.customTitle && !entry.tab.customTitle->empty() && !entry.tab.title.empty()) {
    return QStringLiteral("%1 • %2").arg(entry.tab.host(), QString::fromStdString(entry.tab.title));
  }
  return entry.tab.host();
}

std::optional<ImageURL> BrowserTabsSection::displayIcon(const BrowserTabEntry &entry) const {
  if (entry.isCollapsedGroup) { return collapsedGroupIcon(entry.collapsedGroup); }
  return entry.tab.icon();
}

AccessoryList BrowserTabsSection::displayAccessories(const BrowserTabEntry &entry) const {
  if (entry.isCollapsedGroup) {
    return collapsedGroupAccessories(entry.collapsedGroup, entry.isCurrentTab);
  }

  AccessoryList list;

  if (entry.showBrowserBadge && !entry.browserName.isEmpty()) { list.push_back({.text = entry.browserName}); }

  using IconId = vicinae::browser_ui::BrowserIconId;

  // 1. Status / Window icons
  if (entry.window && (entry.window->windowType == "popup" || entry.window->windowType == "panel" ||
                       entry.window->windowType == "app")) {
    list.push_back({
        .tooltip = tr("Popup Window"),
        .icon = vicinae::browser_ui::browserIconImage(IconId::TabPopupWindow, false),
    });
  }

  if (entry.tab.discarded.value_or(false)) {
    list.push_back({
        .tooltip = tr("Discarded (Memory Freed)"),
        .icon = vicinae::browser_ui::browserIconImage(IconId::TabDiscarded, false),
    });
  } else if (entry.tab.frozen.value_or(false)) {
    list.push_back({
        .tooltip = tr("Frozen / Sleeping"),
        .icon = vicinae::browser_ui::browserIconImage(IconId::TabFrozen, false),
    });
  }

  if (entry.tab.pinned) {
    list.push_back({
        .tooltip = tr("Pinned Tab"),
        .icon = vicinae::browser_ui::browserIconImage(IconId::TabPinned, false),
    });
  }

  // 2. Speaker icon
  if (entry.tab.audible) {
    list.push_back({
        .tooltip = entry.tab.muted ? tr("Muted") : tr("Playing Audio"),
        .icon = vicinae::browser_ui::browserIconImage(
            entry.tab.muted ? IconId::TabAudioMuted : IconId::TabAudioPlaying, false),
    });
  }

  // 3. Time pill (Green playing, Grey/TextMuted paused, no pause icon inside)
  if (entry.media && entry.media->duration > 0.0) {
    const auto &m = *entry.media;
    const double pos = m.estimatedPosition();
    QString timeStr = QStringLiteral("%1 / %2").arg(QString::fromStdString(formatDuration(pos)),
                                                    QString::fromStdString(formatDuration(m.duration)));
    if (std::abs(m.playbackRate - 1.0) > 0.05) {
      timeStr += QStringLiteral(" • %1").arg(QString::fromStdString(formatPlaybackRate(m.playbackRate)));
    }
    list.push_back({
        .text = timeStr,
        .color = m.paused ? SemanticColor::TextMuted : SemanticColor::Green,
        .tooltip = m.paused ? tr("Paused Media") : tr("Playing Media"),
        .fillBackground = true,
    });
  }

  // 4. Blue Dot (active tab)
  if (entry.isCurrentTab) {
    list.push_back({
        .tooltip = tr("Active Tab"),
        .icon = vicinae::browser_ui::browserIconImage(IconId::TabActiveDot, false),
    });
  }

  // 5. Group tag (extreme right)
  if (entry.group) {
    const QString label = (entry.group->title && !entry.group->title->empty())
                              ? QString::fromStdString(*entry.group->title)
                              : tr("Group");
    list.push_back({
        .text = label,
        .color = vicinae::browser_ui::tabGroupSemanticColor(entry.group->color),
        .fillBackground = true,
    });
  }

  return list;
}

std::unique_ptr<ActionPanelState> BrowserTabsSection::buildActionPanel(const BrowserTabEntry &entry) const {
  if (entry.isCollapsedGroup) {
    return buildCollapsedGroupPanel(entry.collapsedGroup, m_actionOptions.onToggleCollapseGroups,
                                    m_actionOptions.appendHubNavActions);
  }
  auto opts = m_actionOptions;
  opts.media = entry.media;
  opts.window = entry.window;
  return BrowserTabActionGenerator::generate(scope().appContext(), entry.tab, opts);
}

// Collapsed Tab Groups Section (used when Group Tabs by Domain is enabled)

void BrowserCollapsedGroupsSection::sortFiltered() {
  if (m_query.empty()) {
    std::ranges::stable_sort(m_filtered, [&](const Scored<int> &a, const Scored<int> &b) {
      const auto &ga = m_items[a.data];
      const auto &gb = m_items[b.data];
      if (ga.hasCurrentTab != gb.hasCurrentTab) return ga.hasCurrentTab;
      return ga.maxLastAccessed > gb.maxLastAccessed;
    });
    return;
  }
  std::ranges::stable_sort(m_filtered, std::greater{}, &Scored<int>::score);
}

QString BrowserCollapsedGroupsSection::displayId(const BrowserCollapsedGroupEntry &entry) const {
  return QString::fromStdString(entry.group.uniqueId());
}

QString BrowserCollapsedGroupsSection::displayTitle(const BrowserCollapsedGroupEntry &entry) const {
  return collapsedGroupTitle(entry);
}

QString BrowserCollapsedGroupsSection::displaySubtitle(const BrowserCollapsedGroupEntry &) const {
  return {};
}

std::optional<ImageURL>
BrowserCollapsedGroupsSection::displayIcon(const BrowserCollapsedGroupEntry &entry) const {
  return collapsedGroupIcon(entry);
}

AccessoryList
BrowserCollapsedGroupsSection::displayAccessories(const BrowserCollapsedGroupEntry &entry) const {
  return collapsedGroupAccessories(entry, entry.hasCurrentTab);
}

std::unique_ptr<ActionPanelState>
BrowserCollapsedGroupsSection::buildActionPanel(const BrowserCollapsedGroupEntry &entry) const {
  return buildCollapsedGroupPanel(entry, m_onToggleCollapse, m_appendHubNav);
}

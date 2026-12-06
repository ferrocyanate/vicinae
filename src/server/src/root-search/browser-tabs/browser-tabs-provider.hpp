#pragma once
#include "actions/browser-tab-actions.hpp"
#include "builtins/browser/browser-permission-guard.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/browser-extension-service.hpp"
#include "services/root-item-manager/root-item-manager.hpp"
#include "ui/views/list-accessory.hpp"
#include <QCoreApplication>
#include <algorithm>
#include <optional>
#include <ranges>

class BrowserTabRootItem : public RootItem {
  Q_DECLARE_TR_FUNCTIONS(BrowserTabRootItem)

  double baseScoreWeight() const override { return 1.1 + std::min(m_frecencyBoost / 5000.0, 0.35); }

  QString typeDisplayName() const override { return tr("Browser Tab"); }

  QString title() const override { return m_tab.host(); }

  QString subtitle() const override { return QString::fromStdString(m_tab.effectiveTitle()); }

  std::vector<QString> keywords() const override {
    std::vector<QString> kw{QString::fromStdString(m_tab.url)};
    if (m_group && m_group->title && !m_group->title->empty()) {
      kw.emplace_back(QString::fromStdString(*m_group->title));
    }
    if (!m_browserName.isEmpty()) kw.emplace_back(m_browserName);
    return kw;
  }

  std::unique_ptr<ActionPanelState> newActionPanel(ApplicationContext *ctx,
                                                   const RootItemMetadata &) const override {
    return BrowserTabActionGenerator::generate(ctx, m_tab);
  }

  AccessoryList accessories() const override {
    AccessoryList list;
    if (m_group && m_group->title && !m_group->title->empty()) {
      list.push_back({
          .text = QString::fromStdString(*m_group->title),
          .color = vicinae::browser_ui::tabGroupSemanticColor(m_group->color),
          .fillBackground = true,
      });
    }
    if (m_tab.pinned) list.push_back({.icon = ImageURL::builtin(BuiltinIcon::Pin)});
    if (m_tab.audible) {
      list.push_back(
          {.icon = ImageURL::builtin(m_tab.muted ? BuiltinIcon::SpeakerOff : BuiltinIcon::SpeakerOn)});
    }
    if (m_tab.discarded.value_or(false)) {
      list.push_back({.text = tr("Discarded")});
    } else if (m_tab.frozen.value_or(false)) {
      list.push_back({.text = tr("Frozen")});
    }
    if (!m_browserName.isEmpty()) {
      list.push_back({.text = m_browserName});
    } else {
      list.push_back({.text = tr("Tab")});
    }
    return list;
  }

  EntrypointId uniqueId() const override { return EntrypointId("browser-tabs", m_tab.uniqueId()); }

  ImageURL iconUrl() const override { return m_tab.icon(); }

  bool isActive() const override { return m_tab.active; }

public:
  BrowserTabRootItem(const BrowserExtensionService::BrowserTab &tab, double frecencyBoost,
                     std::optional<BrowserExtensionService::BrowserTabGroup> group, QString browserName)
      : m_tab(tab), m_frecencyBoost(frecencyBoost), m_group(std::move(group)),
        m_browserName(std::move(browserName)) {}

private:
  BrowserExtensionService::BrowserTab m_tab;
  double m_frecencyBoost = 0.0;
  std::optional<BrowserExtensionService::BrowserTabGroup> m_group;
  QString m_browserName;
};

class BrowserTabProvider : public RootProvider {
public:
  std::vector<std::shared_ptr<RootItem>> loadItems() const override {
    const bool multiBrowser = m_service.browsers().size() > 1;
    std::vector<std::shared_ptr<RootItem>> out;
    auto allTabs = m_service.tabs();
    out.reserve(allTabs.size());

    for (const auto &tab : allTabs) {
      const double boost = m_service.frecencyBoost(tab.url);
      auto group = tab.groupId ? m_service.findTabGroup(tab.browserId, *tab.groupId) : std::nullopt;
      QString browserLabel;
      if (multiBrowser) {
        if (const auto *b = m_service.browser(tab.browserId)) browserLabel = QString::fromStdString(b->name);
      }
      out.emplace_back(std::make_shared<BrowserTabRootItem>(tab, boost, std::move(group), browserLabel));
    }
    return out;
  }

  Type type() const override { return GroupProvider; }

  ImageURL icon() const override { return BuiltinIcon::AppWindowSidebarLeft; }

  QString displayName() const override {
    return QCoreApplication::translate("BrowserTabProvider", "Browser Tabs");
  }

  bool isTransient() const override { return true; }

  QString uniqueId() const override { return "browser-tabs"; }

public:
  explicit BrowserTabProvider(BrowserExtensionService &service) : m_service(service) {
    connect(&m_service, &BrowserExtensionService::tabsChanged, this, [this]() { emit itemsChanged(); });
    connect(&m_service, &BrowserExtensionService::tabGroupsChanged, this, [this]() { emit itemsChanged(); });
  }

private:
  BrowserExtensionService &m_service;
};

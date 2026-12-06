#pragma once
#include "services/browser-extension-service.hpp"
#include "ui/views/fuzzy-section.hpp"
#include <QCoreApplication>
#include <functional>
#include <utility>

using BrowserHistoryItem = BrowserExtensionService::BrowserHistoryItem;

template <> struct fuzzy::FuzzySearchable<BrowserHistoryItem> {
  static fuzzy::Match score(const BrowserHistoryItem &item, const fuzzy::Query &query) {
    return fuzzy::scoreWeighted({{item.title, 1.0}, {item.url, 0.6}}, query);
  }
};

class BrowserHistorySection : public FuzzySection<BrowserHistoryItem> {
  Q_DECLARE_TR_FUNCTIONS(BrowserHistorySection)

public:
  using SelectionHandler = std::function<void(const BrowserHistoryItem *item)>;

  explicit BrowserHistorySection(QString titlePattern = tr("History ({count})"))
      : m_titlePattern(std::move(titlePattern)) {}

  QString sectionName() const override {
    if (m_truncated && m_titlePattern == tr("History ({count})")) return tr("History ({count}+)");
    return m_titlePattern;
  }

  void setOnSelectionChanged(SelectionHandler handler) { m_onSelectionChanged = std::move(handler); }
  void setOnToggleDetail(std::function<void()> handler) { m_onToggleDetail = std::move(handler); }
  void setDetailVisible(bool visible) { m_detailVisible = visible; }
  void setTruncated(bool truncated) { m_truncated = truncated; }

  void onSelected(int i) override {
    if (m_onSelectionChanged) m_onSelectionChanged(&at(i));
  }

  void onSelectionCleared() override {
    if (m_onSelectionChanged) m_onSelectionChanged(nullptr);
  }

protected:
  QString displayId(const BrowserHistoryItem &item) const override;
  QString displayTitle(const BrowserHistoryItem &item) const override;
  QString displaySubtitle(const BrowserHistoryItem &item) const override;
  std::optional<ImageURL> displayIcon(const BrowserHistoryItem &item) const override;
  AccessoryList displayAccessories(const BrowserHistoryItem &item) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserHistoryItem &item) const override;

private:
  QString m_titlePattern;
  SelectionHandler m_onSelectionChanged;
  std::function<void()> m_onToggleDetail;
  bool m_detailVisible = false;
  bool m_truncated = false;
};

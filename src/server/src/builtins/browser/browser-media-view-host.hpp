#pragma once
#include "services/browser-extension-service.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "theme/colors.hpp"
#include "ui/views/mono-list-view-host.hpp"
#include <QCoreApplication>
#include <QTimer>
#include <optional>
#include <string>

using BrowserMediaItem = BrowserExtensionService::BrowserMediaItem;

template <> struct fuzzy::FuzzySearchable<BrowserMediaItem> {
  static fuzzy::Match score(const BrowserMediaItem &item, const fuzzy::Query &q) {
    return fuzzy::scoreWeighted({{item.mediaTitle.value_or(""), 1.0},
                                 {item.pageTitle, 0.9},
                                 {item.artist.value_or(""), 0.7},
                                 {item.pageUrl, 0.5}},
                                q);
  }
};

class BrowserMediaViewHost : public MonoListViewHost<BrowserMediaItem> {
  Q_OBJECT

public:
  explicit BrowserMediaViewHost(std::string browserFilter = {});
  QString initialNavigationTitle() const override;
  ImageURL initialNavigationIcon() const override {
    return ImageURL(BuiltinIcon::Music).setBackgroundTint(SemanticColor::Red);
  }
  void onMount() override;
  bool inputFilter(QKeyEvent *event) override;

protected:
  QString sectionName() const override { return tr("Media Playback ({count})"); }
  bool hasDetailPane() const override { return true; }

  QString displayId(const BrowserMediaItem &item) const override;
  QString displayTitle(const BrowserMediaItem &item) const override;
  QString displaySubtitle(const BrowserMediaItem &item) const override;
  std::optional<ImageURL> displayIcon(const BrowserMediaItem &item) const override;
  AccessoryList displayAccessories(const BrowserMediaItem &item) const override;
  std::optional<ListItemDetail> displayDetail(const BrowserMediaItem &item) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserMediaItem &item) const override;
  std::unique_ptr<ActionPanelState> emptyActionPanel() override;

  void onSelected(int i) override {
    m_currentMedia = at(i);
    MonoListViewHost::onSelected(i);
  }

  void onSelectionCleared() override {
    m_currentMedia.reset();
    MonoListViewHost::onSelectionCleared();
  }

private:
  void cycleBrowser();
  void updateHeaderAndTitle();
  void reload();
  void dispatchMediaCommand(const BrowserMediaItem &item, const std::string &action,
                            std::optional<double> value = std::nullopt) const;

  std::string m_browserFilter;
  QTimer m_progressTickTimer;
  std::optional<BrowserMediaItem> m_currentMedia;
};

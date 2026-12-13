#pragma once
#include <QtQml/qqmlregistration.h>
#include <optional>
#include <string>
#include "services/browser-extension-service.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "theme/colors.hpp"
#include "ui/image/image-url.hpp"
#include "ui/views/fuzzy-section.hpp"
#include "ui/views/list-view-host.hpp"

using BrowserDownload = BrowserExtensionService::BrowserDownload;

template <> struct fuzzy::FuzzySearchable<BrowserDownload> {
  static fuzzy::Match score(const BrowserDownload &item, const fuzzy::Query &q) {
    return fuzzy::scoreWeighted({{item.baseName().toStdString(), 1.0}, {item.filename, 0.7}, {item.url, 0.5}},
                                q);
  }
};

class BrowserDownloadsSection : public FuzzySection<BrowserDownload> {
  Q_DECLARE_TR_FUNCTIONS(BrowserDownloadsSection)

public:
  using SelectionHandler = std::function<void(const BrowserDownload *item)>;

  QString sectionName() const override { return tr("Downloads ({count})"); }

  void setOnSelectionChanged(SelectionHandler handler) { m_onSelectionChanged = std::move(handler); }
  void setOnToggleDetail(std::function<void()> handler) { m_onToggleDetail = std::move(handler); }
  void setDetailVisible(bool visible) { m_detailVisible = visible; }

  void onSelected(int i) override {
    if (m_onSelectionChanged) m_onSelectionChanged(&at(i));
  }
  void onSelectionCleared() override {
    if (m_onSelectionChanged) m_onSelectionChanged(nullptr);
  }

protected:
  QString displayId(const BrowserDownload &item) const override;
  QString displayTitle(const BrowserDownload &item) const override;
  QString displaySubtitle(const BrowserDownload &item) const override;
  std::optional<ImageURL> displayIcon(const BrowserDownload &item) const override;
  AccessoryList displayAccessories(const BrowserDownload &item) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserDownload &item) const override;

private:
  SelectionHandler m_onSelectionChanged;
  std::function<void()> m_onToggleDetail;
  bool m_detailVisible = false;
};

class BrowserDownloadsViewHost : public ListViewHost {
  Q_OBJECT
  QML_NAMED_ELEMENT(BrowserDownloadsViewHost)
  QML_UNCREATABLE("")
  Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY accessChanged)
  Q_PROPERTY(QString emptyDescription READ emptyDescription NOTIFY accessChanged)
  Q_PROPERTY(ImageUrl emptyIcon READ emptyIcon NOTIFY accessChanged)
  Q_PROPERTY(bool detailVisible READ detailVisible NOTIFY detailChanged)
  Q_PROPERTY(QVariantList detailMetadata READ detailMetadata NOTIFY detailChanged)

signals:
  void accessChanged();
  void detailChanged();

public:
  explicit BrowserDownloadsViewHost(std::string browserFilter = {});
  QUrl qmlComponentUrl() const override;
  QString initialNavigationTitle() const override;
  ImageURL initialNavigationIcon() const override {
    return ImageURL(BuiltinIcon::Download).setBackgroundTint(SemanticColor::Red);
  }
  QVariantMap qmlProperties() override;
  void initialize() override;
  void loadInitialData() override;
  bool inputFilter(QKeyEvent *event) override;

  QString emptyTitle() const;
  QString emptyDescription() const;
  ImageUrl emptyIcon() const;
  bool detailVisible() const { return m_detailVisible && m_selected.has_value(); }
  QVariantList detailMetadata() const;

protected:
  std::unique_ptr<ActionPanelState> emptyActionPanel() override;

private:
  using Access = BrowserExtensionService::PermissionAccess;

  void handleBrowsersChanged();
  void cycleBrowser();
  void updateHeaderAndTitle();
  void reload();
  void toggleDetail();

  std::string m_browserFilter;
  BrowserDownloadsSection m_section;
  Access m_access = Access::Granted;
  std::optional<BrowserDownload> m_selected;
  bool m_detailVisible = false;
};

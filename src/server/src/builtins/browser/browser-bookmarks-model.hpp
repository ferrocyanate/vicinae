#pragma once
#include "services/browser-extension-service.hpp"
#include "ui/views/fuzzy-section.hpp"
#include <QCoreApplication>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

using BrowserBookmark = BrowserExtensionService::BrowserBookmark;

template <> struct fuzzy::FuzzySearchable<BrowserBookmark> {
  static fuzzy::Match score(const BrowserBookmark &bookmark, const fuzzy::Query &query) {
    return fuzzy::scoreWeighted({{bookmark.title, 1.0}, {bookmark.url, 0.6}}, query);
  }
};

class BrowserBookmarksSection : public FuzzySection<BrowserBookmark> {
  Q_DECLARE_TR_FUNCTIONS(BrowserBookmarksSection)

public:
  using SelectionHandler = std::function<void(const BrowserBookmark *bookmark)>;
  using FolderNavHandler = std::function<void(const BrowserBookmark &folder)>;
  using BackNavHandler = std::function<void()>;

  QString sectionName() const override { return tr("Bookmarks ({count})"); }

  void setOnSelectionChanged(SelectionHandler handler) { m_onSelectionChanged = std::move(handler); }
  void setOnToggleDetail(std::function<void()> handler) { m_onToggleDetail = std::move(handler); }
  void setOnEnterFolder(FolderNavHandler handler) { m_onEnterFolder = std::move(handler); }
  void setOnGoBackFolder(BackNavHandler handler) { m_onGoBackFolder = std::move(handler); }
  void setDetailVisible(bool visible) { m_detailVisible = visible; }
  void setInSubfolder(bool inSubfolder) { m_inSubfolder = inSubfolder; }
  void setRedirectedRoot(bool redirectedRoot) { m_inRedirectedRoot = redirectedRoot; }
  void setSearching(bool searching) { m_searching = searching; }
  void setFolderChildCounts(std::unordered_map<std::string, int> counts) {
    m_folderChildCounts = std::move(counts);
  }
  static std::string folderCountKey(const std::string &browserId, const std::vector<std::string> &path);

  void onSelected(int i) override {
    if (m_onSelectionChanged) m_onSelectionChanged(&at(i));
  }

  void onSelectionCleared() override {
    if (m_onSelectionChanged) m_onSelectionChanged(nullptr);
  }

protected:
  QString displayId(const BrowserBookmark &bookmark) const override;
  QString displayTitle(const BrowserBookmark &bookmark) const override;
  QString displaySubtitle(const BrowserBookmark &bookmark) const override;
  std::optional<ImageURL> displayIcon(const BrowserBookmark &bookmark) const override;
  AccessoryList displayAccessories(const BrowserBookmark &bookmark) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserBookmark &bookmark) const override;

private:
  SelectionHandler m_onSelectionChanged;
  std::function<void()> m_onToggleDetail;
  FolderNavHandler m_onEnterFolder;
  BackNavHandler m_onGoBackFolder;
  std::unordered_map<std::string, int> m_folderChildCounts;
  bool m_detailVisible = false;
  bool m_inSubfolder = false;
  bool m_inRedirectedRoot = false;
  bool m_searching = false;
};

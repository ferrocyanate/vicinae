#include "builtins/browser/browser-bookmarks-view-host.hpp"
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-permission-guard.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include "ui/views/view-utils.hpp"
#include <QDateTime>
#include <QKeyEvent>
#include <QLocale>
#include <algorithm>
#include <ranges>
#include <set>
#include <unordered_map>

namespace {

constexpr QStringView ALL_FOLDERS_ID = u"all";
constexpr QStringView FOLDER_ID_PREFIX = u"folder:";
constexpr QChar FOLDER_ID_SEPARATOR = u'\x1f';
constexpr QStringView DETAIL_STORAGE_KEY = u"showDetail";

QString folderId(std::span<const std::string> folder) {
  QStringList parts;
  parts.reserve(folder.size());
  for (const auto &name : folder)
    parts.emplace_back(QString::fromStdString(name));
  return FOLDER_ID_PREFIX + parts.join(FOLDER_ID_SEPARATOR);
}

std::optional<std::vector<std::string>> parseFolderId(const QString &id) {
  if (!id.startsWith(FOLDER_ID_PREFIX)) return std::nullopt;
  return id.mid(FOLDER_ID_PREFIX.size()).split(FOLDER_ID_SEPARATOR) |
         std::views::transform([](const QString &name) { return name.toStdString(); }) |
         std::ranges::to<std::vector>();
}

const vicinae::browser_ui::PermissionStrings &permissionCfg() {
  static const vicinae::browser_ui::PermissionStrings cfg{
      .permission = BrowserExtensionService::BOOKMARKS_PERMISSION,
      .needsPermissionTitle =
          QCoreApplication::translate("BrowserBookmarksViewHost", "Bookmark access needed"),
      .needsPermissionDesc = QCoreApplication::translate(
          "BrowserBookmarksViewHost",
          "Allow the Vicinae browser extension to read and organize your bookmarks."),
      .needsUpdateTitle =
          QCoreApplication::translate("BrowserBookmarksViewHost", "Browser extension update needed"),
      .needsUpdateDesc = QCoreApplication::translate(
          "BrowserBookmarksViewHost", "Update the Vicinae browser extension to search your bookmarks."),
      .noBrowserTitle = QCoreApplication::translate("BrowserBookmarksViewHost", "No browser connected"),
      .noBrowserDesc = QCoreApplication::translate(
          "BrowserBookmarksViewHost",
          "You need to connect at least one browser to vicinae using the browser extension in order to "
          "use this command."),
      .featureIcon = BuiltinIcon::Bookmark,
  };
  return cfg;
}

} // namespace

BrowserBookmarksViewHost::BrowserBookmarksViewHost(std::string browserFilter)
    : m_browserFilter(std::move(browserFilter)) {}

QUrl BrowserBookmarksViewHost::qmlComponentUrl() const { return qml::componentUrl(u"BrowserBookmarksView"); }

QString BrowserBookmarksViewHost::initialNavigationTitle() const {
  return vicinae::browser_ui::scopedViewTitle(
      tr("Bookmarks"), context() ? context()->services->browserExtension() : nullptr, m_browserFilter);
}

ImageURL BrowserBookmarksViewHost::initialNavigationIcon() const {
  return ImageURL(BuiltinIcon::Bookmark).setBackgroundTint(SemanticColor::Red);
}

QUrl BrowserBookmarksViewHost::qmlSearchAccessoryUrl() const {
  return qml::componentUrl(u"BookmarkFolderFilterAccessory");
}

QVariantMap BrowserBookmarksViewHost::qmlProperties() {
  return {{QStringLiteral("host"), QVariant::fromValue(this)}};
}

void BrowserBookmarksViewHost::initialize() {
  BaseView::initialize();
  initModel();

  model()->addSource(&m_section);
  updateHeaderAndPlaceholder();

  m_detailVisible = command()->storage().getItem(DETAIL_STORAGE_KEY.toString()).toBool(false);
  m_section.setDetailVisible(m_detailVisible);
  m_section.setOnToggleDetail([this]() { toggleDetail(); });
  m_section.setOnSelectionChanged([this](const BrowserBookmark *bookmark) {
    m_selected = bookmark ? std::optional(*bookmark) : std::nullopt;
    emit detailChanged();
  });
  m_section.setOnEnterFolder([this](const BrowserBookmark &folder) { enterFolder(folder); });
  m_section.setOnGoBackFolder([this]() { goBackFolder(); });

  rebuildFolderFilter();

  auto *browser = context()->services->browserExtension();
  connect(browser, &BrowserExtensionService::bookmarksChanged, this,
          &BrowserBookmarksViewHost::handleBrowsersChanged);
  connect(browser, &BrowserExtensionService::browsersChanged, this,
          &BrowserBookmarksViewHost::handleBrowsersChanged);
}

void BrowserBookmarksViewHost::loadInitialData() { handleBrowsersChanged(); }

void BrowserBookmarksViewHost::textChanged(const QString &text) {
  const bool wasEmpty = m_query.trimmed().isEmpty();
  const bool nowEmpty = text.trimmed().isEmpty();
  m_query = text;
  if (wasEmpty != nowEmpty) applyFolderFilter(false);
  ListViewHost::textChanged(text);
}

bool BrowserBookmarksViewHost::inputFilter(QKeyEvent *event) {
  if (vicinae::browser_ui::handleCycleBrowserKeyPress(
          event, context() ? context()->services->browserExtension() : nullptr,
          [this]() { cycleBrowser(); })) {
    return true;
  }
  if (!event || event->type() != QEvent::KeyPress) return false;
  const auto mods = event->modifiers() & ~Qt::KeypadModifier;
  const Keyboard::Shortcut pressed(static_cast<Qt::Key>(event->key()), mods);
  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  std::optional<Keyboard::Shortcut> backSc =
      reg->isCustomized(SId::BookmarksParentFolder)
          ? reg->shortcutFor(SId::BookmarksParentFolder)
          : (reg->shortcutFor(SId::HubOpenBookmarks) ? reg->shortcutFor(SId::HubOpenBookmarks)
                                                     : reg->shortcutFor(SId::BookmarksParentFolder));
  if (backSc && backSc->isValid() && pressed == *backSc) {
    if (!event->isAutoRepeat()) goBackFolder();
    return true;
  }

  if (m_query.isEmpty() && mods == Qt::NoModifier) {
    if (event->key() == Qt::Key_Left && m_folderFilter) {
      if (!event->isAutoRepeat()) goBackFolder();
      return true;
    }
    if (event->key() == Qt::Key_Right && m_selected && m_selected->isFolderNode()) {
      if (!event->isAutoRepeat()) enterFolder(*m_selected);
      return true;
    }
  }

  if (const auto drillSc = reg->shortcutFor(SId::BookmarksDrillFolder);
      drillSc && drillSc->isValid() && pressed == *drillSc && m_selected && m_selected->isFolderNode()) {
    if (*drillSc != Keyboard::Shortcut(Qt::Key_Right) || m_query.isEmpty()) {
      if (!event->isAutoRepeat()) enterFolder(*m_selected);
      return true;
    }
  }

  return ListViewHost::inputFilter(event);
}

void BrowserBookmarksViewHost::cycleBrowser() {
  vicinae::browser_ui::cycleSubViewBrowser(context(), m_browserFilter, [this]() {
    m_autoRedirectApplied = false;
    m_folderFilter.reset();
    m_redirectedFolder.reset();
    handleBrowsersChanged();
  });
}

void BrowserBookmarksViewHost::handleBrowsersChanged() {
  const auto *service = context()->services->browserExtension();
  if (!m_browserFilter.empty() && !service->browser(m_browserFilter) && !service->browsers().empty()) {
    m_browserFilter.clear();
  }
  if (const auto access =
          service->permissionAccess(BrowserExtensionService::BOOKMARKS_PERMISSION, m_browserFilter);
      access != m_access) {
    m_access = access;
    emit accessChanged();
  }

  if (m_access == Access::Granted) context()->services->browserExtension()->fetchBookmarks();
  reload();
}

void BrowserBookmarksViewHost::reload() {
  const auto *browser = context()->services->browserExtension();
  const bool fetching = browser->isFetchingBookmarks(m_browserFilter);
  setLoading(fetching);

  if (m_access == Access::Granted) {
    auto bookmarks = browser->bookmarks(m_browserFilter);
    if (fetching && bookmarks.empty()) return;
    m_bookmarks = std::move(bookmarks);
  } else {
    m_bookmarks.clear();
  }

  rebuildFolderFilter();
  updateHeaderAndPlaceholder();
  applyFolderFilter(true);

  if (m_access != Access::Granted) setActions(emptyActionPanel());
}

void BrowserBookmarksViewHost::rebuildFolderFilter() {
  std::vector<std::vector<std::string>> folders;
  std::set<std::vector<std::string>> seen;
  std::unordered_map<std::string, int> childCounts;
  childCounts.reserve(m_bookmarks.size());

  for (const auto &bookmark : m_bookmarks) {
    if (!bookmark.folder.empty()) {
      childCounts[BrowserBookmarksSection::folderCountKey(bookmark.browserId, bookmark.folder)]++;
    }
    for (size_t depth = 1; depth <= bookmark.folder.size(); ++depth) {
      std::vector<std::string> prefix(bookmark.folder.begin(), bookmark.folder.begin() + depth);
      if (seen.insert(prefix).second) folders.emplace_back(std::move(prefix));
    }
    if (bookmark.isFolderNode()) {
      auto path = bookmark.folder;
      path.push_back(bookmark.title);
      if (seen.insert(path).second) folders.emplace_back(std::move(path));
    }
  }

  m_section.setFolderChildCounts(std::move(childCounts));

  QVariantList items;
  items.reserve(folders.size() + 1);
  items.emplace_back(QVariantMap{
      {QStringLiteral("id"), ALL_FOLDERS_ID.toString()},
      {QStringLiteral("displayName"), tr("All Bookmarks")},
  });

  for (const auto &folder : folders) {
    items.emplace_back(QVariantMap{
        {QStringLiteral("id"), folderId(folder)},
        {QStringLiteral("displayName"),
         QString::fromStdString(folder | std::views::join_with(std::string_view{" / "}) |
                                std::ranges::to<std::string>())},
    });
  }

  m_folderFilterModel.setItems(items);
  if (m_folderFilter && !m_bookmarks.empty() && !seen.contains(*m_folderFilter)) m_folderFilter.reset();

  if (!m_autoRedirectApplied && !m_folderFilter && !m_bookmarks.empty()) {
    const auto &prefs = context()->services->browserExtension()->preferences();
    if (prefs.autoRedirectBookmarks && !prefs.bookmarksRedirectFolder.empty()) {
      const QString target = QString::fromStdString(prefs.bookmarksRedirectFolder).trimmed();
      for (const auto &folder : folders) {
        const std::string joined =
            folder | std::views::join_with(std::string_view{"/"}) | std::ranges::to<std::string>();
        if (QString::fromStdString(folder.back()).compare(target, Qt::CaseInsensitive) == 0 ||
            QString::fromStdString(joined).compare(target, Qt::CaseInsensitive) == 0) {
          m_folderFilter = folder;
          m_redirectedFolder = folder;
          break;
        }
      }
      m_autoRedirectApplied = true;
    }
  }

  emit currentFolderFilterChanged();
}

void BrowserBookmarksViewHost::updateHeaderAndPlaceholder() {
  const auto *service = context() ? context()->services->browserExtension() : nullptr;
  QString browserSuffix;
  if (service && !m_browserFilter.empty()) {
    if (const auto *b = service->browser(m_browserFilter)) {
      browserSuffix = QString::fromStdString(b->name);
    }
  }
  if (!m_folderFilter || m_folderFilter->empty()) {
    setNavigationTitle(vicinae::browser_ui::scopedViewTitle(tr("Bookmarks"), service, m_browserFilter));
    setSearchPlaceholderText(browserSuffix.isEmpty() ? tr("Search in Bookmarks...")
                                                     : tr("Search %1 Bookmarks...").arg(browserSuffix));
    return;
  }

  QStringList parts;
  parts.reserve(static_cast<qsizetype>(m_folderFilter->size()));
  for (const auto &seg : *m_folderFilter) {
    parts.emplace_back(QString::fromStdString(seg));
  }
  setNavigationTitle(browserSuffix.isEmpty()
                         ? parts.back()
                         : QStringLiteral("%1 (%2)").arg(parts.back(), browserSuffix));
  setSearchPlaceholderText(
      browserSuffix.isEmpty()
          ? tr("Search in %1...").arg(parts.join(QStringLiteral(" > ")))
          : tr("Search %1 in %2...").arg(browserSuffix, parts.join(QStringLiteral(" > "))));
}

void BrowserBookmarksViewHost::enterFolder(const BrowserBookmark &folder) {
  auto next = folder.folder;
  next.push_back(folder.title);
  setFolderFilter(folderId(next));
}

void BrowserBookmarksViewHost::goBackFolder() {
  if (!m_folderFilter) {
    context()->navigation->popCurrentView();
    return;
  }
  if ((m_redirectedFolder && *m_folderFilter == *m_redirectedFolder) || m_folderFilter->size() <= 1) {
    m_redirectedFolder.reset();
    setFolderFilter(ALL_FOLDERS_ID.toString());
    return;
  }
  auto parent = *m_folderFilter;
  parent.pop_back();
  setFolderFilter(folderId(parent));
}

void BrowserBookmarksViewHost::applyFolderFilter(bool preserveSelection) {
  const bool inSubfolder = m_folderFilter.has_value();
  const bool redirectedRoot = m_folderFilter && m_redirectedFolder && *m_folderFilter == *m_redirectedFolder;
  const bool searching = !m_query.trimmed().isEmpty();
  m_section.setInSubfolder(inSubfolder);
  m_section.setRedirectedRoot(redirectedRoot);
  m_section.setSearching(searching);

  std::vector<BrowserBookmark> filtered;
  filtered.reserve(m_bookmarks.size());

  for (const auto &b : m_bookmarks) {
    if (searching) {
      if (!m_folderFilter || b.isInFolder(*m_folderFilter)) {
        if (!b.isFolderNode()) filtered.push_back(b);
      }
    } else if (!m_folderFilter) {
      if (!b.isFolderNode() || b.folder.empty()) filtered.push_back(b);
    } else {
      if (b.folder == *m_folderFilter) filtered.push_back(b);
    }
  }

  std::ranges::stable_sort(filtered, [](const BrowserBookmark &a, const BrowserBookmark &b) {
    if (a.isFolderNode() != b.isFolderNode()) return a.isFolderNode();
    return a.index.value_or(0) < b.index.value_or(0);
  });

  if (preserveSelection) {
    m_section.setItems(std::move(filtered), true);
  } else {
    m_section.setItems(std::move(filtered), false);
    if (!searching) m_section.notifyChanged();
  }
  if (model()->rowCount() == 0 && m_access == Access::Granted) {
    setActions(emptyActionPanel());
    emit accessChanged();
  }
}

void BrowserBookmarksViewHost::toggleDetail() {
  m_detailVisible = !m_detailVisible;
  m_section.setDetailVisible(m_detailVisible);
  command()->storage().setItem(DETAIL_STORAGE_KEY.toString(), m_detailVisible);
  model()->refreshActionPanel();
  emit detailChanged();
}

QVariantList BrowserBookmarksViewHost::detailMetadata() const {
  if (!m_selected) return {};

  QVariantList metadata;
  const QString url = QString::fromStdString(m_selected->url);

  metadata.emplace_back(QVariantMap{{QStringLiteral("label"), tr("Title")},
                                    {QStringLiteral("value"), QString::fromStdString(m_selected->title)}});
  if (!m_selected->isFolderNode()) {
    metadata.emplace_back(QVariantMap{{QStringLiteral("type"), QStringLiteral("link")},
                                      {QStringLiteral("label"), tr("URL")},
                                      {QStringLiteral("value"), url},
                                      {QStringLiteral("url"), url}});
  }

  if (!m_selected->folder.empty()) {
    metadata.emplace_back(QVariantMap{{QStringLiteral("label"), tr("Folder")},
                                      {QStringLiteral("value"), m_selected->folderPath()}});
  }

  if (m_selected->dateAdded > 0) {
    const auto added = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(m_selected->dateAdded));
    metadata.emplace_back(
        QVariantMap{{QStringLiteral("label"), tr("Added")},
                    {QStringLiteral("value"), QLocale().toString(added, QLocale::ShortFormat)}});
  }

  return metadata;
}

QString BrowserBookmarksViewHost::currentFolderFilter() const {
  return m_folderFilter ? folderId(*m_folderFilter) : ALL_FOLDERS_ID.toString();
}

void BrowserBookmarksViewHost::setFolderFilter(const QString &id) {
  auto filter = parseFolderId(id);
  if (filter == m_folderFilter) return;

  m_folderFilter = std::move(filter);
  if (!m_folderFilter) m_redirectedFolder.reset();
  emit currentFolderFilterChanged();
  updateHeaderAndPlaceholder();
  applyFolderFilter(false);
}

QString BrowserBookmarksViewHost::emptyTitle() const {
  if (m_access == Access::Granted) {
    if (!m_query.trimmed().isEmpty()) return tr("No matching bookmarks");
    return m_folderFilter ? tr("Empty folder") : tr("No bookmarks found");
  }
  return vicinae::browser_ui::permissionEmptyTitle(m_access, permissionCfg());
}

QString BrowserBookmarksViewHost::emptyDescription() const {
  if (m_access == Access::Granted) {
    if (!m_query.trimmed().isEmpty()) {
      return m_folderFilter ? tr("Press Back to Parent Folder or clear search to widen results.")
                            : tr("Try a different search term.");
    }
    if (m_folderFilter) return tr("Press Shift+Space or Left arrow to go back to the parent folder.");
    return tr("Add bookmarks in your browser to see them here.");
  }
  return vicinae::browser_ui::permissionEmptyDescription(m_access, permissionCfg());
}

ImageUrl BrowserBookmarksViewHost::emptyIcon() const {
  if (m_access == Access::Granted) {
    using IId = vicinae::browser_ui::BrowserIconId;
    return ImageUrl(
        vicinae::browser_ui::browserIconImage(m_folderFilter ? IId::BookmarkFolder : IId::BookmarkFallback));
  }
  return vicinae::browser_ui::permissionEmptyIcon(m_access, permissionCfg());
}

std::unique_ptr<ActionPanelState> BrowserBookmarksViewHost::emptyActionPanel() {
  if (m_access != Access::Granted) {
    auto panel = vicinae::browser_ui::buildPermissionEmptyActions(
        context(), m_access, BrowserExtensionService::BOOKMARKS_PERMISSION, m_browserFilter);
    if (!panel) panel = std::make_unique<ListActionPanelState>();
    vicinae::browser_ui::addCycleBrowserAction(
        panel.get(), context() ? context()->services->browserExtension() : nullptr,
        [this]() { cycleBrowser(); });
    return panel;
  }
  auto panel = std::make_unique<ListActionPanelState>();
  if (m_folderFilter) {
    auto *sec = panel->createSection();
    const bool atRedirectRoot = m_redirectedFolder && *m_folderFilter == *m_redirectedFolder;
    auto *back = new StaticAction(atRedirectRoot ? tr("Show All Folders") : tr("Back to Parent Folder"),
                                  BuiltinIcon::ArrowLeft,
                                  [this](ApplicationContext *) { goBackFolder(); });
    const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
    using SId = vicinae::browser_ui::BrowserShortcutId;
    if (reg->isCustomized(SId::BookmarksParentFolder)) {
      reg->apply(back, SId::BookmarksParentFolder);
    } else if (const auto hubBm = reg->shortcutFor(SId::HubOpenBookmarks); hubBm && hubBm->isValid()) {
      back->setShortcut(*hubBm);
    } else {
      reg->apply(back, SId::BookmarksParentFolder);
    }
    sec->addAction(back);
  }
  vicinae::browser_ui::addCycleBrowserAction(
      panel.get(), context() ? context()->services->browserExtension() : nullptr,
      [this]() { cycleBrowser(); });
  return panel;
}

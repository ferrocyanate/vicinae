#include "builtins/browser/browser-bookmarks-model.hpp"
#include "actions/app-actions.hpp"
#include "actions/clipboard-actions.hpp"
#include "actions/shortcut-actions.hpp"
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-prompt-form-view-host.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include <QDateTime>
#include <QLocale>
#include <QUrl>
#include <algorithm>
#include <ranges>
#include <string_view>

namespace {

void openCreateBookmarkForm(ApplicationContext *ctx, const std::string &browserId,
                            const std::optional<std::string> &parentId, bool folderMode) {
  BrowserPromptConfig cfg{
      .submitLabel = folderMode ? QCoreApplication::translate("BrowserBookmarks", "Create Folder")
                                : QCoreApplication::translate("BrowserBookmarks", "Create Bookmark"),
      .primaryLabel = QCoreApplication::translate("BrowserBookmarks", "Title"),
      .primaryPlaceholder = folderMode ? QCoreApplication::translate("BrowserBookmarks", "Folder name")
                                       : QCoreApplication::translate("BrowserBookmarks", "Bookmark title"),
      .hasSecondary = !folderMode,
      .secondaryLabel = QCoreApplication::translate("BrowserBookmarks", "URL"),
      .secondaryPlaceholder = QStringLiteral("https://example.com"),
  };

  auto *form = new BrowserPromptFormViewHost(
      std::move(cfg),
      [ctx, browserId, parentId, folderMode](const QString &title, const QString &url,
                                             const QString &) -> std::optional<QString> {
        const QString trimmedTitle = title.trimmed();
        if (trimmedTitle.isEmpty()) {
          return QCoreApplication::translate("BrowserBookmarks", "Title cannot be empty");
        }
        std::optional<std::string> urlOpt;
        if (!folderMode) {
          const auto normalized = vicinae::browser::normalizeNavigableUrl(url.toStdString());
          if (!normalized) { return QCoreApplication::translate("BrowserBookmarks", "Enter a valid URL"); }
          urlOpt = *normalized;
        }
        const auto toast = ctx->services->toastService();
        ctx->services->browserExtension()
            ->createBookmark(browserId, parentId, trimmedTitle.toStdString(), urlOpt)
            .then(toast, [toast, folderMode](const ipc_gen::Result<ipc_gen::BrowserBookmarkInfo>::Type &res) {
              if (!res) {
                toast->failure(QCoreApplication::translate("BrowserBookmarks", "Failed: %1")
                                   .arg(QString::fromStdString(res.error())));
              } else {
                toast->success(folderMode
                                   ? QCoreApplication::translate("BrowserBookmarks", "Folder created")
                                   : QCoreApplication::translate("BrowserBookmarks", "Bookmark created"));
              }
            });
        return std::nullopt;
      });
  ctx->navigation->pushView(form);
}

void openEditBookmarkForm(ApplicationContext *ctx, const BrowserBookmark &bookmark) {
  const bool isFolder = bookmark.isFolderNode();
  BrowserPromptConfig cfg{
      .submitLabel = QCoreApplication::translate("BrowserBookmarks", "Save Changes"),
      .primaryLabel = QCoreApplication::translate("BrowserBookmarks", "Title"),
      .primaryInitialValue = QString::fromStdString(bookmark.title),
      .hasSecondary = !isFolder,
      .secondaryLabel = QCoreApplication::translate("BrowserBookmarks", "URL"),
      .secondaryInitialValue = QString::fromStdString(bookmark.url),
  };

  auto *form = new BrowserPromptFormViewHost(
      std::move(cfg),
      [ctx, bookmark, isFolder](const QString &title, const QString &url,
                                const QString &) -> std::optional<QString> {
        const QString trimmedTitle = title.trimmed();
        if (trimmedTitle.isEmpty()) {
          return QCoreApplication::translate("BrowserBookmarks", "Title cannot be empty");
        }
        std::optional<std::string> urlOpt;
        if (!isFolder) {
          const auto normalized = vicinae::browser::normalizeNavigableUrl(url.toStdString());
          if (!normalized) return QCoreApplication::translate("BrowserBookmarks", "Enter a valid URL");
          urlOpt = *normalized;
        }
        const auto toast = ctx->services->toastService();
        ctx->services->browserExtension()
            ->updateBookmark(bookmark.browserId, bookmark.id, trimmedTitle.toStdString(), urlOpt)
            .then(toast, [toast](const std::expected<void, std::string> &res) {
              if (!res) {
                toast->failure(QCoreApplication::translate("BrowserBookmarks", "Failed to update: %1")
                                   .arg(QString::fromStdString(res.error())));
              } else {
                toast->success(QCoreApplication::translate("BrowserBookmarks", "Bookmark updated"));
              }
            });
        return std::nullopt;
      });
  ctx->navigation->pushView(form);
}

QString formatTimeAgo(double epochMs) {
  if (epochMs <= 0.0) return {};
  const qint64 nowSec = QDateTime::currentSecsSinceEpoch();
  const qint64 thenSec = static_cast<qint64>(epochMs / 1000.0);
  const qint64 diffSec = nowSec - thenSec;
  if (diffSec < 60) return QCoreApplication::translate("BrowserBookmarks", "just now");
  const qint64 diffMin = diffSec / 60;
  if (diffMin < 60) return QCoreApplication::translate("BrowserBookmarks", "%1m ago").arg(diffMin);
  const qint64 diffHours = diffMin / 60;
  if (diffHours < 24) return QCoreApplication::translate("BrowserBookmarks", "%1h ago").arg(diffHours);
  const qint64 diffDays = diffHours / 24;
  if (diffDays < 30) return QCoreApplication::translate("BrowserBookmarks", "%1d ago").arg(diffDays);
  const qint64 diffMonths = diffDays / 30;
  if (diffMonths < 12) return QCoreApplication::translate("BrowserBookmarks", "%1mo ago").arg(diffMonths);
  return QCoreApplication::translate("BrowserBookmarks", "%1y ago").arg(diffDays / 365);
}

void applyParentShortcut(AbstractAction *action, const vicinae::browser_ui::BrowserShortcutsRegistry *reg) {
  using SId = vicinae::browser_ui::BrowserShortcutId;
  if (!reg) return;
  if (reg->isCustomized(SId::BookmarksParentFolder)) {
    reg->apply(action, SId::BookmarksParentFolder);
    return;
  }
  if (const auto hubBm = reg->shortcutFor(SId::HubOpenBookmarks); hubBm && hubBm->isValid()) {
    action->setShortcut(*hubBm);
    return;
  }
  reg->apply(action, SId::BookmarksParentFolder);
}

class MoveBookmarkToFolderAction : public ListSubmenuAction {
public:
  explicit MoveBookmarkToFolderAction(BrowserBookmark bookmark)
      : ListSubmenuAction(QCoreApplication::translate("BrowserBookmarks", "Move to Folder..."),
                          BuiltinIcon::Folder),
        m_bookmark(std::move(bookmark)) {}

  void onOpen(ApplicationContext *ctx) override {
    if (ctx && ctx->services && ctx->services->browserExtension()) {
      ctx->services->browserExtension()->fetchBookmarks();
    }
  }

  std::unique_ptr<ActionPanelState> buildState(ApplicationContext *ctx) const override {
    auto panel = std::make_unique<ListActionPanelState>();
    auto *section = panel->createSection();

    const auto *service = ctx && ctx->services ? ctx->services->browserExtension() : nullptr;
    if (!service) return panel;

    const auto &all = service->bookmarks();
    std::unordered_map<std::string_view, const BrowserBookmark *> folderById;
    for (const auto &bm : all) {
      if (bm.browserId == m_bookmark.browserId && bm.isFolderNode()) {
        folderById.emplace(bm.id, &bm);
      }
    }

    const auto isSelfOrDescendant = [&](const BrowserBookmark &candidate) {
      if (!m_bookmark.isFolderNode()) return false;
      const BrowserBookmark *cur = &candidate;
      for (int depth = 0; cur && depth < 64; ++depth) {
        if (cur->id == m_bookmark.id) return true;
        if (!cur->parentId) break;
        const auto it = folderById.find(*cur->parentId);
        cur = it != folderById.end() ? it->second : nullptr;
      }
      return false;
    };

    struct TargetFolder {
      std::string id;
      QString label;
    };
    std::vector<TargetFolder> targets;
    for (const auto &bm : all) {
      if (bm.browserId != m_bookmark.browserId || !bm.isFolderNode()) continue;
      if (m_bookmark.parentId && bm.id == *m_bookmark.parentId) continue;
      if (isSelfOrDescendant(bm)) continue;

      const QString title = QString::fromStdString(bm.title.empty() ? bm.id : bm.title);
      const QString parentPath = bm.folderPath();
      const QString fullPath =
          parentPath.isEmpty() ? title : QStringLiteral("%1 / %2").arg(parentPath, title);
      targets.push_back({bm.id, fullPath});
    }

    std::ranges::sort(targets, [](const TargetFolder &a, const TargetFolder &b) {
      const int cmp = QString::compare(a.label, b.label, Qt::CaseInsensitive);
      return cmp != 0 ? cmp < 0 : a.id < b.id;
    });

    if (targets.empty()) {
      section->addAction(new StaticAction(
          QCoreApplication::translate("BrowserBookmarks", "No other folders available"),
          BuiltinIcon::Folder, []() {}));
      return panel;
    }

    const std::string browserId = m_bookmark.browserId;
    const std::string bookmarkId = m_bookmark.id;
    const bool isFolder = m_bookmark.isFolderNode();
    for (const auto &target : targets) {
      auto *act = new StaticAction(
          target.label, BuiltinIcon::Folder,
          [browserId, bookmarkId, targetId = target.id, targetLabel = target.label, isFolder](
              ApplicationContext *actionCtx) {
            const auto toast = actionCtx->services->toastService();
            actionCtx->services->browserExtension()
                ->moveBookmark(browserId, bookmarkId, targetId)
                .then(toast, [toast, targetLabel, isFolder](const std::expected<void, std::string> &res) {
                  if (!res) {
                    toast->failure(
                        QCoreApplication::translate("BrowserBookmarks", "Failed to move %1: %2")
                            .arg(isFolder ? QCoreApplication::translate("BrowserBookmarks", "folder")
                                          : QCoreApplication::translate("BrowserBookmarks", "bookmark"),
                                 QString::fromStdString(res.error())));
                    return;
                  }
                  toast->success(
                      QCoreApplication::translate("BrowserBookmarks", "Moved to \"%1\"").arg(targetLabel));
                });
          });
      section->addAction(act);
    }

    return panel;
  }

private:
  BrowserBookmark m_bookmark;
};

} // namespace

std::string BrowserBookmarksSection::folderCountKey(const std::string &browserId,
                                                    const std::vector<std::string> &path) {
  std::string key = browserId;
  key.push_back('\x1f');
  for (size_t i = 0; i < path.size(); ++i) {
    if (i > 0) key.push_back('\x1f');
    key += path[i];
  }
  return key;
}

QString BrowserBookmarksSection::displayId(const BrowserBookmark &bookmark) const {
  return QString::fromStdString(bookmark.uniqueId());
}

QString BrowserBookmarksSection::displayTitle(const BrowserBookmark &bookmark) const {
  if (bookmark.title.empty()) return bookmark.host();
  return QString::fromStdString(bookmark.title);
}

QString BrowserBookmarksSection::displaySubtitle(const BrowserBookmark &bookmark) const {
  if (bookmark.isFolderNode()) {
    if (m_inSubfolder && !m_searching) return {};
    return bookmark.folder.empty() ? QString{} : bookmark.folderPath();
  }
  if (m_inSubfolder && !m_searching) return bookmark.host();
  if (!bookmark.folder.empty()) return QStringLiteral("%1 • %2").arg(bookmark.host(), bookmark.folderPath());
  return bookmark.host();
}

std::optional<ImageURL> BrowserBookmarksSection::displayIcon(const BrowserBookmark &bookmark) const {
  if (bookmark.isFolderNode()) {
    return vicinae::browser_ui::browserIconImage(vicinae::browser_ui::BrowserIconId::BookmarkFolder, true);
  }
  return bookmark.icon();
}

AccessoryList BrowserBookmarksSection::displayAccessories(const BrowserBookmark &bookmark) const {
  if (bookmark.isFolderNode()) {
    auto fullPath = bookmark.folder;
    fullPath.push_back(bookmark.title);
    int childCount = 0;
    if (const auto it = m_folderChildCounts.find(folderCountKey(bookmark.browserId, fullPath));
        it != m_folderChildCounts.end()) {
      childCount = it->second;
    }
    return {{
        .text = tr("%1 items").arg(childCount),
        .tooltip = bookmark.folderPath(),
    }};
  }

  AccessoryList list;
  if ((!m_inSubfolder || m_searching) && !bookmark.folder.empty()) {
    list.push_back({.text = bookmark.folderPath()});
  }
  if (const QString ago = formatTimeAgo(bookmark.dateAdded); !ago.isEmpty()) {
    const auto added = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(bookmark.dateAdded));
    list.push_back({
        .text = ago,
        .tooltip = QLocale().toString(added, QLocale::ShortFormat),
    });
  }
  return list;
}

std::unique_ptr<ActionPanelState>
BrowserBookmarksSection::buildActionPanel(const BrowserBookmark &bookmark) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto section = panel->createSection();

  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  const QString backLabel = m_inRedirectedRoot
                                ? tr("Show All Folders")
                                : (m_inSubfolder ? tr("Back to Parent Folder") : tr("Back to Tabs"));

  if (bookmark.isFolderNode()) {
    auto enterFolder = new StaticAction(tr("Open Folder"), BuiltinIcon::Folder,
                                        [cb = m_onEnterFolder, bookmark](ApplicationContext *) {
                                          if (cb) cb(bookmark);
                                        });
    reg->apply(enterFolder, SId::BookmarksEnterFolder);
    section->addAction(enterFolder);

    auto rightFolder = new StaticAction(tr("Drill into Folder"), BuiltinIcon::ArrowRight,
                                        [cb = m_onEnterFolder, bookmark](ApplicationContext *) {
                                          if (cb) cb(bookmark);
                                        });
    reg->apply(rightFolder, SId::BookmarksDrillFolder);
    section->addAction(rightFolder);

    if (m_onGoBackFolder) {
      auto back = new StaticAction(backLabel, BuiltinIcon::ArrowLeft, m_onGoBackFolder);
      applyParentShortcut(back, reg);
      section->addAction(back);
    }

    auto edit =
        new StaticAction(tr("Rename Folder..."), BuiltinIcon::Pencil,
                         [bookmark](ApplicationContext *ctx) { openEditBookmarkForm(ctx, bookmark); });
    reg->apply(edit, SId::BookmarksRenameFolder);
    section->addAction(edit);

    auto newBm = new StaticAction(tr("New Bookmark in Folder..."), BuiltinIcon::Plus,
                                  [bookmark](ApplicationContext *ctx) {
                                    openCreateBookmarkForm(ctx, bookmark.browserId, bookmark.id, false);
                                  });
    reg->apply(newBm, SId::BookmarksNewBookmark);
    section->addAction(newBm);

    auto newSub = new StaticAction(tr("New Subfolder..."), BuiltinIcon::NewFolder,
                                   [bookmark](ApplicationContext *ctx) {
                                     openCreateBookmarkForm(ctx, bookmark.browserId, bookmark.id, true);
                                   });
    reg->apply(newSub, SId::BookmarksNewSubfolder);
    section->addAction(newSub);

    if (!bookmark.folder.empty() && bookmark.parentId && !bookmark.parentId->empty() &&
        *bookmark.parentId != "0") {
      auto *move = new MoveBookmarkToFolderAction(bookmark);
      reg->apply(move, SId::BookmarksMove);
      section->addAction(move);
    }
  } else {
    const QString rawUrl = QString::fromStdString(bookmark.url);
    const QString cleanUrl = QString::fromStdString(vicinae::browser::stripTrackingParams(bookmark.url));
    const QString title = QString::fromStdString(bookmark.title);

    auto open =
        new StaticAction(tr("Open in New Tab"), BuiltinIcon::Globe01, [bookmark](ApplicationContext *ctx) {
          const auto &prefs = ctx->services->browserExtension()->preferences();
          const auto target = prefs.openInBackground ? vicinae::browser_ui::UrlOpenTarget::Background
                                                     : vicinae::browser_ui::UrlOpenTarget::NewTab;
          vicinae::browser_ui::openUrlInConnectedBrowser(ctx, bookmark.browserId, std::nullopt, bookmark.url,
                                                         target);
        });
    reg->apply(open, SId::BookmarksOpenNewTab);
    section->addAction(open);

    auto openCurrent = new StaticAction(
        tr("Open in Current Active Tab"), BuiltinIcon::ArrowRight, [bookmark](ApplicationContext *ctx) {
          vicinae::browser_ui::openUrlInConnectedBrowser(ctx, bookmark.browserId, std::nullopt, bookmark.url,
                                                         vicinae::browser_ui::UrlOpenTarget::CurrentTab);
        });
    reg->apply(openCurrent, SId::BookmarksOpenCurrentTab);
    section->addAction(openCurrent);

    auto openBg = new StaticAction(
        tr("Open in Background"), BuiltinIcon::AppWindowSidebarLeft, [bookmark](ApplicationContext *ctx) {
          vicinae::browser_ui::openUrlInConnectedBrowser(ctx, bookmark.browserId, std::nullopt, bookmark.url,
                                                         vicinae::browser_ui::UrlOpenTarget::Background);
        });
    reg->apply(openBg, SId::BookmarksOpenBackground);
    section->addAction(openBg);

    auto openPopup = new StaticAction(
        tr("Open in Focus Popup Window"), BuiltinIcon::FloatingWindow, [bookmark](ApplicationContext *ctx) {
          vicinae::browser_ui::openUrlInConnectedBrowser(ctx, bookmark.browserId, std::nullopt, bookmark.url,
                                                         vicinae::browser_ui::UrlOpenTarget::FocusPopup);
        });
    reg->apply(openPopup, SId::BookmarksOpenPopup);
    section->addAction(openPopup);

    if (m_onGoBackFolder) {
      auto back = new StaticAction(backLabel, BuiltinIcon::ArrowLeft, m_onGoBackFolder);
      applyParentShortcut(back, reg);
      section->addAction(back);
    }

    auto toggleDetail = new StaticAction(m_detailVisible ? tr("Hide Details") : tr("Show Details"),
                                         BuiltinIcon::AppWindowSidebarRight, m_onToggleDetail);
    reg->apply(toggleDetail, SId::BookmarksToggleDetail);
    section->addAction(toggleDetail);

    auto edit =
        new StaticAction(tr("Edit Bookmark..."), BuiltinIcon::Pencil,
                         [bookmark](ApplicationContext *ctx) { openEditBookmarkForm(ctx, bookmark); });
    reg->apply(edit, SId::BookmarksEdit);
    section->addAction(edit);

    auto newBm =
        new StaticAction(tr("New Bookmark Here..."), BuiltinIcon::Plus, [bookmark](ApplicationContext *ctx) {
          openCreateBookmarkForm(ctx, bookmark.browserId, bookmark.parentId, false);
        });
    reg->apply(newBm, SId::BookmarksNewBookmark);
    section->addAction(newBm);

    auto *move = new MoveBookmarkToFolderAction(bookmark);
    reg->apply(move, SId::BookmarksMove);
    section->addAction(move);

    auto copyClean = new CopyToClipboardAction(Clipboard::Text(cleanUrl), tr("Copy Clean URL"));
    reg->apply(copyClean, SId::BookmarksCopyUrl);
    section->addAction(copyClean);

    if (cleanUrl != rawUrl) {
      auto *copyRaw = new CopyToClipboardAction(Clipboard::Text(rawUrl), tr("Copy Raw URL"));
      reg->apply(copyRaw, SId::BookmarksCopyRawUrl);
      section->addAction(copyRaw);
    }

    auto copyMd = new CopyToClipboardAction(
        Clipboard::Text(
            QString::fromStdString(vicinae::browser::formatMarkdownLink(bookmark.title, bookmark.url, true))),
        tr("Copy Markdown Link"), {}, BuiltinIcon::BlankDocument);
    reg->apply(copyMd, SId::BookmarksCopyMarkdown);
    section->addAction(copyMd);

    auto *copyTitle = new CopyToClipboardAction(Clipboard::Text(title), tr("Copy Title"));
    reg->apply(copyTitle, SId::BookmarksCopyTitle);
    section->addAction(copyTitle);

    auto *conv = new CreateShortcutAction(
        {.link = rawUrl, .name = title}, tr("Convert to Shortcut"),
        ImageURL(BuiltinIcon::ArrowsContract).setBackgroundTint(SemanticColor::Red));
    reg->apply(conv, SId::BookmarksConvertShortcut);
    section->addAction(conv);
  }

  auto dangerSection = panel->createSection();
  auto remove = new StaticAction(
      bookmark.isFolderNode() ? tr("Delete Folder") : tr("Delete Bookmark"), BuiltinIcon::Trash,
      [bookmark](ApplicationContext *ctx) {
        ctx->navigation->confirmAlert(
            bookmark.isFolderNode() ? tr("Delete folder?") : tr("Delete bookmark?"),
            tr("\"%1\" will be removed from your browser. This cannot be undone.")
                .arg(QString::fromStdString(bookmark.title.empty() ? bookmark.url : bookmark.title)),
            [ctx, bookmark]() {
              const auto toast = ctx->services->toastService();
              ctx->services->browserExtension()->removeBookmark(bookmark).then(
                  toast, [toast](const std::expected<void, std::string> &result) {
                    if (!result) {
                      toast->failure(
                          tr("Failed to delete bookmark: %1").arg(QString::fromStdString(result.error())));
                      return;
                    }
                    toast->success(tr("Bookmark deleted"));
                  });
            });
      });
  reg->apply(remove, SId::BookmarksDelete);
  dangerSection->addAction(remove);

  return panel;
}

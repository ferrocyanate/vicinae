#include "actions/browser-tab-actions.hpp"
#include "actions/clipboard-actions.hpp"
#include "actions/shortcut-actions.hpp"
#include "builtins/browser/browser-hub-actions.hpp"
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
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include <QStringList>
#include <QUrl>
#include <algorithm>
#include <expected>
#include <functional>
#include <optional>

namespace {

using vicinae::browser_ui::makeToastCallback;

void triggerMediaControl(ApplicationContext *ctx, const BrowserExtensionService::BrowserTab &tab,
                         const std::string &action, QString successMessage = {},
                         std::optional<double> value = std::nullopt) {
  auto *service = ctx->services->browserExtension();
  auto *toast = ctx->services->toastService();
  service->controlMediaForTab(tab.browserId, tab.id, action, value)
      .then(toast, makeToastCallback(toast, {}, std::move(successMessage)));
}

class SaveTabToBookmarkAction : public ListSubmenuAction {
  Q_DECLARE_TR_FUNCTIONS(SaveTabToBookmarkAction)

public:
  explicit SaveTabToBookmarkAction(BrowserExtensionService::BrowserTab tab)
      : ListSubmenuAction(tr("Add to Bookmark Folder..."), BuiltinIcon::Bookmark), m_tab(std::move(tab)) {
    vicinae::browser_ui::BrowserShortcutsRegistry::instance()->apply(
        this, vicinae::browser_ui::BrowserShortcutId::TabSaveBookmark);
  }

  void onOpen(ApplicationContext *ctx) override {
    if (ctx) ctx->services->browserExtension()->fetchBookmarks();
  }

  std::unique_ptr<ActionPanelState> buildState(ApplicationContext *ctx) const override {
    auto panel = std::make_unique<ActionPanelState>();
    auto *sec = panel->createSection();
    auto *service = ctx ? ctx->services->browserExtension() : nullptr;

    struct FolderItem {
      QString id;
      QString pathLabel;
    };
    std::vector<FolderItem> folders;

    if (service) {
      for (const auto &bm : service->bookmarks()) {
        if (bm.browserId != m_tab.browserId || !bm.isFolderNode()) continue;
        QStringList parts;
        parts.reserve(static_cast<qsizetype>(bm.folder.size()) + 1);
        for (const auto &seg : bm.folder) {
          parts.push_back(QString::fromStdString(seg));
        }
        const QString title = QString::fromStdString(bm.title);
        if (!title.isEmpty()) parts.push_back(title);
        if (parts.isEmpty()) continue;
        folders.push_back(
            {.id = QString::fromStdString(bm.id), .pathLabel = parts.join(QStringLiteral(" > "))});
      }
      std::ranges::stable_sort(folders, [](const FolderItem &a, const FolderItem &b) {
        return a.pathLabel.compare(b.pathLabel, Qt::CaseInsensitive) < 0;
      });
    }

    if (folders.empty()) {
      const auto access =
          service ? service->permissionAccess(BrowserExtensionService::BOOKMARKS_PERMISSION, m_tab.browserId)
                  : BrowserExtensionService::PermissionAccess::NoBrowser;
      if (access == BrowserExtensionService::PermissionAccess::NeedsPermission) {
        sec->addAction(new StaticAction(tr("Grant Bookmarks Permission"), BuiltinIcon::Bookmark,
                                        [bId = m_tab.browserId](ApplicationContext *c) {
                                          c->services->browserExtension()->requestPermission(
                                              bId, BrowserExtensionService::BOOKMARKS_PERMISSION);
                                        }));
      } else {
        sec->addAction(new StaticAction(
            tr("Save to Bookmarks"), BuiltinIcon::Bookmark, [tab = m_tab](ApplicationContext *c) {
              auto *toast = c->services->toastService();
              c->services->browserExtension()
                  ->createBookmark(tab.browserId, std::nullopt, tab.effectiveTitle(), tab.url)
                  .then(toast, [toast](const ipc_gen::Result<ipc_gen::BrowserBookmarkInfo>::Type &res) {
                    if (!res)
                      toast->failure(QString::fromStdString(res.error()));
                    else
                      toast->success(tr("Bookmark saved"));
                  });
            }));
      }
      return panel;
    }

    for (const auto &f : folders) {
      sec->addAction(
          new StaticAction(f.pathLabel, BuiltinIcon::Folder, [tab = m_tab, f](ApplicationContext *c) {
            auto *toast = c->services->toastService();
            c->services->browserExtension()
                ->createBookmark(tab.browserId, f.id.toStdString(), tab.effectiveTitle(), tab.url)
                .then(toast, [toast, f](const ipc_gen::Result<ipc_gen::BrowserBookmarkInfo>::Type &res) {
                  if (!res)
                    toast->failure(QString::fromStdString(res.error()));
                  else
                    toast->success(tr("Bookmarked in %1").arg(f.pathLabel));
                });
          }));
    }
    return panel;
  }

private:
  BrowserExtensionService::BrowserTab m_tab;
};

class MoveTabToGroupSubmenuAction : public ListSubmenuAction {
  Q_DECLARE_TR_FUNCTIONS(MoveTabToGroupSubmenuAction)

public:
  explicit MoveTabToGroupSubmenuAction(BrowserExtensionService::BrowserTab tab)
      : ListSubmenuAction(tr("Move to Group..."), BuiltinIcon::Folder), m_tab(std::move(tab)) {
    vicinae::browser_ui::BrowserShortcutsRegistry::instance()->apply(
        this, vicinae::browser_ui::BrowserShortcutId::TabMoveToGroup);
  }

  std::unique_ptr<ActionPanelState> buildState(ApplicationContext *ctx) const override {
    auto panel = std::make_unique<ActionPanelState>();
    auto *sec = panel->createSection();

    if (m_tab.groupId.value_or(-1) >= 0) {
      sec->addAction(
          new StaticAction(tr("Ungroup Tab"), BuiltinIcon::Xmark, [tab = m_tab](ApplicationContext *c) {
            auto *toast = c->services->toastService();
            c->services->browserExtension()
                ->ungroupTabs(tab.browserId, {tab.id})
                .then(toast, makeToastCallback(toast, tr("Failed to ungroup tab"), tr("Tab ungrouped")));
          }));
    }

    if (auto *service = ctx ? ctx->services->browserExtension() : nullptr) {
      for (const auto &g : service->tabGroups()) {
        if (g.browserId != m_tab.browserId || g.windowId != m_tab.windowId) continue;
        if (g.id == m_tab.groupId.value_or(-1)) continue;
        const QString gTitle =
            (g.title && !g.title->empty()) ? QString::fromStdString(*g.title) : tr("Group #%1").arg(g.id);
        sec->addAction(new StaticAction(
            gTitle,
            ImageURL::builtin(BuiltinIcon::Dot).setFill(vicinae::browser_ui::tabGroupSemanticColor(g.color)),
            [tab = m_tab, gId = g.id, gTitle](ApplicationContext *c) {
              auto *toast = c->services->toastService();
              c->services->browserExtension()
                  ->groupTabs(tab.browserId, {tab.id}, gId, std::nullopt, std::nullopt)
                  .then(toast, [toast, gTitle](const ipc_gen::Result<int>::Type &res) {
                    if (!res)
                      toast->failure(tr("Failed to move tab: %1").arg(QString::fromStdString(res.error())));
                    else
                      toast->success(tr("Moved to %1").arg(gTitle));
                  });
            }));
      }
    }

    sec->addAction(
        new StaticAction(tr("Create New Group..."), BuiltinIcon::Plus, [tab = m_tab](ApplicationContext *c) {
          BrowserPromptConfig cfg{
              .submitLabel = tr("Create Group"),
              .primaryLabel = tr("Group Name"),
              .primaryPlaceholder = tr("e.g. Research, Docs"),
              .hasDropdown = true,
              .dropdownLabel = tr("Color"),
              .dropdownItems = vicinae::browser_ui::tabGroupColorItems(),
              .dropdownInitialId = QStringLiteral("blue"),
          };
          auto *form = new BrowserPromptFormViewHost(
              std::move(cfg),
              [tab, c](const QString &name, const QString &, const QString &color) -> std::optional<QString> {
                auto *toast = c->services->toastService();
                c->services->browserExtension()
                    ->groupTabs(tab.browserId, {tab.id}, std::nullopt, name.trimmed().toStdString(),
                                color.toStdString())
                    .then(toast, [toast](const ipc_gen::Result<int>::Type &res) {
                      if (!res)
                        toast->failure(
                            tr("Failed to group tab: %1").arg(QString::fromStdString(res.error())));
                      else
                        toast->success(tr("Tab grouped"));
                    });
                return std::nullopt;
              });
          c->navigation->pushView(form);
        }));

    return panel;
  }

private:
  BrowserExtensionService::BrowserTab m_tab;
};

class MoveTabToWindowSubmenuAction : public ListSubmenuAction {
  Q_DECLARE_TR_FUNCTIONS(MoveTabToWindowSubmenuAction)

public:
  explicit MoveTabToWindowSubmenuAction(BrowserExtensionService::BrowserTab tab)
      : ListSubmenuAction(tr("Move to Window..."), BuiltinIcon::AppWindow), m_tab(std::move(tab)) {}

  std::unique_ptr<ActionPanelState> buildState(ApplicationContext *ctx) const override {
    auto panel = std::make_unique<ActionPanelState>();
    auto *sec = panel->createSection();

    if (auto *service = ctx ? ctx->services->browserExtension() : nullptr) {
      int idx = 0;
      for (const auto &w : service->windows()) {
        if (w.browserId != m_tab.browserId || w.id == m_tab.windowId || w.windowType == "popup") continue;
        ++idx;
        QString label = tr("Window %1").arg(idx);
        if (w.activeTabTitle && !w.activeTabTitle->empty()) {
          QString title = QString::fromStdString(*w.activeTabTitle);
          if (title.size() > 36) title = title.left(34) + QStringLiteral("…");
          label = title;
        }
        sec->addAction(
            new StaticAction(label, BuiltinIcon::AppWindow, [tab = m_tab, wId = w.id](ApplicationContext *c) {
              auto *toast = c->services->toastService();
              c->services->browserExtension()
                  ->moveTab(tab, wId, -1)
                  .then(toast, makeToastCallback(toast, tr("Failed to move tab"), tr("Moved tab to window")));
            }));
      }
    }

    sec->addAction(
        new StaticAction(tr("Move to New Window"), BuiltinIcon::Plus, [tab = m_tab](ApplicationContext *c) {
          auto *toast = c->services->toastService();
          c->services->browserExtension()
              ->popOutTabAsWindow(tab, false)
              .then(toast, makeToastCallback(toast, tr("Failed to detach tab"), tr("Moved tab to new window")));
        }));

    return panel;
  }

private:
  BrowserExtensionService::BrowserTab m_tab;
};

} // namespace

std::unique_ptr<ActionPanelState>
BrowserTabActionGenerator::generate(const ApplicationContext *ctx,
                                    const BrowserExtensionService::BrowserTab &tab,
                                    const BrowserTabActionOptions &options) {
  auto panel = std::make_unique<ListActionPanelState>();
  const auto *service = ctx ? ctx->services->browserExtension() : nullptr;
  const QString rawUrl = QString::fromStdString(tab.url);
  const QString cleanUrl = QString::fromStdString(vicinae::browser::stripTrackingParams(tab.url));
  const QString effectiveTitle = QString::fromStdString(tab.effectiveTitle());
  const bool pinned = tab.pinned;
  const bool muted = tab.muted;
  const bool autoDiscardable = tab.autoDiscardable.value_or(true);
  const bool hasMedia = tab.audible || options.media.has_value();
  const bool isPaused = options.media ? options.media->paused : false;
  const bool isPopupWin =
      options.window && (options.window->windowType == "popup" || options.window->windowType == "panel" ||
                         options.window->windowType == "app");

  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  auto primary = panel->createSection();

  // Enter = Switch to Tab
  auto *focusTab =
      new StaticAction(tr("Switch to Tab"), BuiltinIcon::ArrowRight,
                       [tab, after = options.onAfterTabAction](ApplicationContext *c) {
                         const auto toast = c->services->toastService();
                         c->services->browserExtension()->focusTab(tab).then(
                             toast, makeToastCallback(toast, tr("Failed to switch to tab")));
                         if (after && c->services->browserExtension()->preferences().clearSearchOnEnter)
                           after();
                         c->navigation->closeWindow({.clearRootSearch = true});
                       });
  reg->apply(focusTab, SId::TabFocus);
  primary->addAction(focusTab);

  // Shift+Enter = Close Tab (explicit user mapping)
  auto *closeTab = new StaticAction(tr("Close Tab"), BuiltinIcon::Trash, [tab](ApplicationContext *c) {
    const auto toast = c->services->toastService();
    c->services->browserExtension()->closeTab(tab).then(
        toast, makeToastCallback(toast, tr("Failed to close tab"), tr("Tab closed")));
  });
  reg->apply(closeTab, SId::TabClose);
  primary->addAction(closeTab);

  // Media controls vs direct in-tab search (matches TabItem.tsx conditional Arrow shortcuts)
  if (hasMedia) {
    auto *mediaSec = panel->createSection();

    auto *togglePlay = new StaticAction(
        isPaused ? tr("Play Media") : tr("Pause Media"), isPaused ? BuiltinIcon::Play : BuiltinIcon::Pause,
        [tab, isPaused](ApplicationContext *c) {
          triggerMediaControl(c, tab, "toggle", isPaused ? tr("Playing media") : tr("Paused media"));
        });
    reg->apply(togglePlay, SId::MediaTogglePlay);
    mediaSec->addAction(togglePlay);

    auto *seekFwd = new StaticAction(tr("Seek Forward (+5s)"), BuiltinIcon::Forward,
                                     [tab](ApplicationContext *c) {
                                       triggerMediaControl(c, tab, "seekBy", tr("Seeked +5s"), 5.0);
                                     });
    reg->apply(seekFwd, SId::MediaSeekFwd);
    mediaSec->addAction(seekFwd);

    auto *seekBack = new StaticAction(tr("Seek Backward (-5s)"), BuiltinIcon::Rewind,
                                      [tab](ApplicationContext *c) {
                                        triggerMediaControl(c, tab, "seekBy", tr("Seeked -5s"), -5.0);
                                      });
    reg->apply(seekBack, SId::MediaSeekBack);
    mediaSec->addAction(seekBack);

    auto *speedUp = new StaticAction(tr("Increase Speed (+0.25x)"), BuiltinIcon::Plus,
                                     [tab](ApplicationContext *c) {
                                       triggerMediaControl(c, tab, "adjustRate", tr("Speed +0.25x"), 0.25);
                                     });
    reg->apply(speedUp, SId::MediaSpeedUp);
    mediaSec->addAction(speedUp);

    auto *speedDown = new StaticAction(tr("Decrease Speed (-0.25x)"), BuiltinIcon::Minus,
                                       [tab](ApplicationContext *c) {
                                         triggerMediaControl(c, tab, "adjustRate", tr("Speed -0.25x"), -0.25);
                                       });
    reg->apply(speedDown, SId::MediaSpeedDown);
    mediaSec->addAction(speedDown);

    auto *searchInTab =
        new StaticAction(tr("Search in Tab..."), BuiltinIcon::Compass, [tab](ApplicationContext *c) {
          c->navigation->pushView(new BrowserTabSearchViewHost(tab));
        });
    reg->apply(searchInTab, SId::MediaSearchInTab);
    mediaSec->addAction(searchInTab);

    auto *inputSearch = new StaticAction(
        tr("Input Search in Active Tab..."), BuiltinIcon::MagnifyingGlass,
        [tab](ApplicationContext *c) { c->navigation->pushView(new BrowserPageInputSearchViewHost(tab)); });
    reg->apply(inputSearch, SId::MediaInputSearch);
    mediaSec->addAction(inputSearch);
  } else {
    auto *searchInTab =
        new StaticAction(tr("Search in Tab..."), BuiltinIcon::Compass, [tab](ApplicationContext *c) {
          c->navigation->pushView(new BrowserTabSearchViewHost(tab));
        });
    reg->apply(searchInTab, SId::TabSearchInTab);
    primary->addAction(searchInTab);

    auto *inputSearch = new StaticAction(
        tr("Input Search in Active Tab..."), BuiltinIcon::MagnifyingGlass,
        [tab](ApplicationContext *c) { c->navigation->pushView(new BrowserPageInputSearchViewHost(tab)); });
    reg->apply(inputSearch, SId::TabInputSearch);
    primary->addAction(inputSearch);
  }

  // Tab & window operations
  auto *tabOps = panel->createSection();

  auto *focusPopup =
      new StaticAction(isPopupWin ? tr("Re-Attach Tab to Normal Window") : tr("Focus Tab in Popup Window"),
                       BuiltinIcon::FloatingWindow, [tab](ApplicationContext *c) {
                         const auto toast = c->services->toastService();
                         c->services->browserExtension()->toggleFocusPopup(tab).then(
                             toast, [toast](const std::expected<std::string, std::string> &res) {
                               if (!res)
                                 toast->failure(QString::fromStdString(res.error()));
                               else
                                 toast->success(*res == "reattached" ? tr("Re-attached to normal window")
                                                                     : tr("Focused in popup window"));
                             });
                         c->navigation->closeWindow({.clearRootSearch = true});
                       });
  reg->apply(focusPopup, SId::TabFocusPopup);
  tabOps->addAction(focusPopup);

  auto *pinAction = new StaticAction(
      pinned ? tr("Unpin Tab") : tr("Pin Tab"), pinned ? BuiltinIcon::TackDisabled : BuiltinIcon::Tack,
      [tab, nextPinned = !pinned](ApplicationContext *c) {
        const auto toast = c->services->toastService();
        c->services->browserExtension()
            ->updateTab(tab, nextPinned, std::nullopt, std::nullopt)
            .then(toast, makeToastCallback(toast, tr("Failed to update pin state"),
                                           nextPinned ? tr("Tab pinned") : tr("Tab unpinned")));
      });
  reg->apply(pinAction, SId::TabPin);
  tabOps->addAction(pinAction);

  auto *muteAction = new StaticAction(
      muted ? tr("Unmute Tab") : tr("Mute Tab"), muted ? BuiltinIcon::SpeakerOn : BuiltinIcon::SpeakerOff,
      [tab, nextMuted = !muted](ApplicationContext *c) {
        const auto toast = c->services->toastService();
        c->services->browserExtension()
            ->updateTab(tab, std::nullopt, nextMuted, std::nullopt)
            .then(toast, makeToastCallback(toast, tr("Failed to toggle mute"),
                                           nextMuted ? tr("Tab muted") : tr("Tab unmuted")));
      });
  reg->apply(muteAction, SId::TabMute);
  tabOps->addAction(muteAction);

  auto *reloadAction =
      new StaticAction(tr("Refresh Tab"), BuiltinIcon::ArrowClockwise, [tab](ApplicationContext *c) {
        const auto toast = c->services->toastService();
        c->services->browserExtension()
            ->reloadTab(tab, false)
            .then(toast, makeToastCallback(toast, tr("Failed to reload tab"), tr("Tab reloaded")));
      });
  reg->apply(reloadAction, SId::TabReload);
  tabOps->addAction(reloadAction);

  auto *hardReloadAction = new StaticAction(
      tr("Hard Reload (Bypass Cache)"), BuiltinIcon::Bolt, [tab](ApplicationContext *c) {
        const auto toast = c->services->toastService();
        c->services->browserExtension()->reloadTab(tab, true).then(
            toast, makeToastCallback(toast, tr("Failed to hard reload tab"), tr("Hard reloaded tab")));
      });
  reg->apply(hardReloadAction, SId::TabHardReload);
  tabOps->addAction(hardReloadAction);

  auto *discardAction =
      new StaticAction(tr("Discard Tab (Free Memory)"), BuiltinIcon::Moon, [tab](ApplicationContext *c) {
        const auto toast = c->services->toastService();
        c->services->browserExtension()->discardTab(tab).then(
            toast, [toast](const std::expected<void, std::string> &res) {
              if (!res)
                toast->failure(tr("Failed to discard tab: %1").arg(QString::fromStdString(res.error())));
              else
                toast->success(tr("Tab discarded"));
            });
      });
  reg->apply(discardAction, SId::TabDiscard);
  tabOps->addAction(discardAction);

  auto *renameAction =
      new StaticAction(tr("Rename Tab..."), BuiltinIcon::Pencil, [tab](ApplicationContext *c) {
        BrowserPromptConfig cfg{
            .submitLabel = tr("Save Name"),
            .primaryLabel = tr("Tab Name / Alias"),
            .primaryPlaceholder = tr("Custom title (leave empty to clear)"),
            .primaryInitialValue = QString::fromStdString(tab.customTitle.value_or("")),
            .primaryInfo = tr("Original title: %1").arg(QString::fromStdString(tab.title)),
        };
        auto *form = new BrowserPromptFormViewHost(
            std::move(cfg),
            [tab, c](const QString &value, const QString &, const QString &) -> std::optional<QString> {
              const auto toast = c->services->toastService();
              c->services->browserExtension()
                  ->setTabTitle(tab, value.trimmed().toStdString())
                  .then(toast, [toast, value](const std::expected<void, std::string> &res) {
                    if (!res)
                      toast->failure(tr("Failed to rename tab: %1").arg(QString::fromStdString(res.error())));
                    else
                      toast->success(value.trimmed().isEmpty() ? tr("Cleared tab alias") : tr("Renamed tab"));
                  });
              return std::nullopt;
            });
        c->navigation->pushView(form);
      });
  reg->apply(renameAction, SId::TabRename);
  tabOps->addAction(renameAction);

  auto *dupAction =
      new StaticAction(tr("Duplicate Tab"), BuiltinIcon::Duplicate, [tab](ApplicationContext *c) {
        const auto toast = c->services->toastService();
        c->services->browserExtension()->duplicateTab(tab).then(
            toast, [toast](const ipc_gen::Result<ipc_gen::BrowserTabInfo>::Type &res) {
              if (!res)
                toast->failure(tr("Failed to duplicate tab: %1").arg(QString::fromStdString(res.error())));
              else
                toast->success(tr("Tab duplicated"));
            });
      });
  reg->apply(dupAction, SId::TabDuplicate);
  tabOps->addAction(dupAction);

  // Groups, window, and copy section
  auto *orgSection = panel->createSection();

  auto *createGroup =
      new StaticAction(tr("Create Group / Group Tab..."), BuiltinIcon::NewFolder, [tab](ApplicationContext *c) {
        BrowserPromptConfig cfg{
            .submitLabel = tr("Create Group"),
            .primaryLabel = tr("Group Name"),
            .primaryPlaceholder = tr("e.g. Research, Docs"),
            .hasDropdown = true,
            .dropdownLabel = tr("Color"),
            .dropdownItems = vicinae::browser_ui::tabGroupColorItems(),
            .dropdownInitialId = QStringLiteral("blue"),
        };
        auto *form = new BrowserPromptFormViewHost(
            std::move(cfg),
            [tab, c](const QString &name, const QString &, const QString &color) -> std::optional<QString> {
              const auto toast = c->services->toastService();
              c->services->browserExtension()
                  ->groupTabs(tab.browserId, {tab.id}, std::nullopt, name.trimmed().toStdString(),
                              color.toStdString())
                  .then(toast, [toast](const ipc_gen::Result<int>::Type &res) {
                    if (!res)
                      toast->failure(tr("Failed to group tab: %1").arg(QString::fromStdString(res.error())));
                    else
                      toast->success(tr("Tab grouped"));
                  });
              return std::nullopt;
            });
        c->navigation->pushView(form);
      });
  reg->apply(createGroup, SId::TabCreateGroup);
  orgSection->addAction(createGroup);

  orgSection->addAction(new MoveTabToGroupSubmenuAction(tab));
  auto *moveWin = new MoveTabToWindowSubmenuAction(tab);
  reg->apply(moveWin, SId::TabMoveToWindow);
  orgSection->addAction(moveWin);
  orgSection->addAction(new SaveTabToBookmarkAction(tab));

  auto *copyUrl = new CopyToClipboardAction(Clipboard::Text(cleanUrl), tr("Copy URL"));
  reg->apply(copyUrl, SId::TabCopyUrl);
  orgSection->addAction(copyUrl);

  if (cleanUrl != rawUrl) {
    auto *copyRaw = new CopyToClipboardAction(Clipboard::Text(rawUrl), tr("Copy Raw URL"));
    reg->apply(copyRaw, SId::TabCopyRawUrl);
    orgSection->addAction(copyRaw);
  }

  auto *copyMd = new CopyToClipboardAction(
      Clipboard::Text(
          QString::fromStdString(vicinae::browser::formatMarkdownLink(tab.effectiveTitle(), tab.url, true))),
      tr("Copy Markdown Link"), {}, BuiltinIcon::BlankDocument);
  reg->apply(copyMd, SId::TabCopyMarkdown);
  orgSection->addAction(copyMd);

  auto *copyTitle = new CopyToClipboardAction(Clipboard::Text(effectiveTitle), tr("Copy Title"));
  reg->apply(copyTitle, SId::TabCopyTitle);
  orgSection->addAction(copyTitle);

  auto *autoDiscardAct =
      new StaticAction(autoDiscardable ? tr("Protect from Auto-Discard") : tr("Allow Auto-Discard"),
                       autoDiscardable ? BuiltinIcon::Lock : BuiltinIcon::LockUnlocked,
                       [tab, next = !autoDiscardable](ApplicationContext *c) {
                         const auto toast = c->services->toastService();
                         c->services->browserExtension()
                             ->updateTab(tab, std::nullopt, std::nullopt, next)
                             .then(toast, makeToastCallback(toast, tr("Failed to update tab"),
                                                            next ? tr("Auto-discard allowed")
                                                                 : tr("Protected from auto-discard")));
                       });
  reg->apply(autoDiscardAct, SId::TabToggleAutoDiscard);
  orgSection->addAction(autoDiscardAct);

  if (const auto *b = service ? service->browser(tab.browserId) : nullptr;
      b && b->hasPermission(BrowserExtensionService::READING_LIST_PERMISSION)) {
    auto *addReadingAct =
        new StaticAction(tr("Add to Reading List"), BuiltinIcon::Book, [tab](ApplicationContext *c) {
          const auto toast = c->services->toastService();
          c->services->browserExtension()
              ->addReadingListEntry(tab.browserId, tab.url, tab.effectiveTitle())
              .then(toast, [toast](const std::expected<void, std::string> &res) {
                if (!res)
                  toast->failure(tr("Failed to add: %1").arg(QString::fromStdString(res.error())));
                else
                  toast->success(tr("Added to Reading List"));
              });
        });
    reg->apply(addReadingAct, SId::TabAddToReadingList);
    orgSection->addAction(addReadingAct);
  }

  auto *convShortcut =
      new CreateShortcutAction({.link = rawUrl, .name = effectiveTitle}, tr("Convert to Shortcut"),
                               ImageURL(BuiltinIcon::ArrowsContract).setBackgroundTint(SemanticColor::Red));
  reg->apply(convShortcut, SId::TabConvertToShortcut);
  orgSection->addAction(convShortcut);

  auto *closeWindowAct =
      new StaticAction(tr("Close Browser Window"), BuiltinIcon::Power, [tab](ApplicationContext *c) {
        auto doClose = [c, bId = tab.browserId, wId = tab.windowId]() {
          const auto toast = c->services->toastService();
          c->services->browserExtension()->closeWindow(bId, wId).then(
              toast, makeToastCallback(toast, tr("Failed to close window"), tr("Window closed")));
        };
        if (c->services->browserExtension()->preferences().confirmBeforeClosingWindow) {
          c->navigation->confirmAlert(tr("Close window?"),
                                      tr("Every tab in this browser window will be closed."), doClose);
        } else {
          doClose();
        }
      });
  reg->apply(closeWindowAct, SId::TabCloseWindow);
  orgSection->addAction(closeWindowAct);

  if (service) {
    const auto dups = service->duplicateTabGroups();
    int dupCount = 0;
    for (const auto &[_, ids] : dups)
      dupCount += static_cast<int>(ids.size());
    if (dupCount > 0) {
      auto *dupCloseAct = new StaticAction(
          tr("Close Duplicate Tabs (%1)").arg(dupCount), BuiltinIcon::Trash, [](ApplicationContext *c) {
            const auto toast = c->services->toastService();
            c->services->browserExtension()->closeDuplicateTabs().then(
                toast, [toast](const std::expected<int, std::string> &res) {
                  if (!res)
                    toast->failure(
                        tr("Failed to close duplicates: %1").arg(QString::fromStdString(res.error())));
                  else
                    toast->success(tr("Closed %1 duplicate tabs").arg(*res));
                });
          });
      reg->apply(dupCloseAct, SId::TabCloseDuplicates);
      orgSection->addAction(dupCloseAct);
    }
  }

  if (options.appendHubNavActions) { options.appendHubNavActions(panel.get()); }
  return panel;
}

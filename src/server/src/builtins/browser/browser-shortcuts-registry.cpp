#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "ui/action-panel/action.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <array>
#include <system_error>

namespace vicinae::browser_ui {

namespace {

using G = BrowserShortcutViewGroup;
using Id = BrowserShortcutId;
namespace PM = ShortcutPanelMask;

Keyboard::Shortcut key(Qt::Key k, Qt::KeyboardModifiers m = {}) { return Keyboard::Shortcut(k, m); }

std::optional<Keyboard::Shortcut> normalizeShortcut(const Keyboard::Shortcut &sc) {
  return sc.isValid() ? std::optional<Keyboard::Shortcut>{sc} : std::nullopt;
}

const std::array<BrowserShortcutDef, BrowserShortcutsRegistry::kCount> &defsTable() {
  static const std::array<BrowserShortcutDef, BrowserShortcutsRegistry::kCount> table = {{
      // Tabs Row (Common)
      {Id::TabFocus, "tab.focus", "Switch to Tab", G::TabsRow, PM::TabCommon, BuiltinIcon::ArrowRight,
       Keyboard::Shortcut::enter()},
      {Id::TabClose, "tab.close", "Close Tab", G::TabsRow, PM::TabCommon, BuiltinIcon::Trash,
       key(Qt::Key_Return, Qt::ControlModifier)},
      {Id::TabFocusPopup, "tab.focus_popup", "Focus in Popup / Re-Attach", G::TabsRow, PM::TabCommon,
       BuiltinIcon::FloatingWindow, key(Qt::Key_O, Qt::ControlModifier)},
      {Id::TabPin, "tab.pin", "Pin / Unpin Tab", G::TabsRow, PM::TabCommon, BuiltinIcon::Tack,
       key(Qt::Key_Period, Qt::ControlModifier)},
      {Id::TabMute, "tab.mute", "Mute / Unmute Tab", G::TabsRow, PM::TabCommon, BuiltinIcon::SpeakerOff,
       key(Qt::Key_M, Qt::ControlModifier)},
      {Id::TabReload, "tab.reload", "Refresh Tab", G::TabsRow, PM::TabCommon, BuiltinIcon::ArrowClockwise,
       key(Qt::Key_R, Qt::ControlModifier)},
      {Id::TabHardReload, "tab.hard_reload", "Hard Reload (Bypass Cache)", G::TabsRow, PM::TabCommon,
       BuiltinIcon::Bolt, key(Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::TabDiscard, "tab.discard", "Discard Tab (Free Memory)", G::TabsRow, PM::TabCommon,
       BuiltinIcon::Moon, key(Qt::Key_D, Qt::ControlModifier)},
      {Id::TabRename, "tab.rename", "Rename Tab...", G::TabsRow, PM::TabCommon, BuiltinIcon::Pencil,
       key(Qt::Key_E, Qt::ControlModifier)},
      {Id::TabDuplicate, "tab.duplicate", "Duplicate Tab", G::TabsRow, PM::TabCommon, BuiltinIcon::Duplicate,
       key(Qt::Key_L, Qt::ControlModifier)},
      {Id::TabCreateGroup, "tab.create_group", "Create Group / Group Tab...", G::TabsRow, PM::TabCommon,
       BuiltinIcon::NewFolder, key(Qt::Key_G, Qt::ControlModifier)},
      {Id::TabMoveToGroup, "tab.move_group", "Move to Group...", G::TabsRow, PM::TabCommon, BuiltinIcon::Folder,
       key(Qt::Key_W, Qt::ControlModifier)},
      {Id::TabMoveToWindow, "tab.move_window", "Move to Window...", G::TabsRow, PM::TabCommon,
       BuiltinIcon::AppWindow, Keyboard::Shortcut{}},
      {Id::TabSaveBookmark, "tab.save_bookmark", "Add to Bookmark Folder...", G::TabsRow, PM::TabCommon,
       BuiltinIcon::Bookmark, key(Qt::Key_1, Qt::ShiftModifier)},
      {Id::TabCopyUrl, "tab.copy_url", "Copy URL", G::TabsRow, PM::TabCommon, BuiltinIcon::CopyClipboard,
       key(Qt::Key_C, Qt::ShiftModifier)},
      {Id::TabCopyRawUrl, "tab.copy_raw_url", "Copy Raw URL", G::TabsRow, PM::TabCommon,
       BuiltinIcon::CopyClipboard, Keyboard::Shortcut{}},
      {Id::TabCopyMarkdown, "tab.copy_markdown", "Copy Markdown Link", G::TabsRow, PM::TabCommon,
       BuiltinIcon::BlankDocument, key(Qt::Key_C, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::TabCopyTitle, "tab.copy_title", "Copy Title", G::TabsRow, PM::TabCommon, BuiltinIcon::CopyClipboard,
       Keyboard::Shortcut{}},
      {Id::TabToggleAutoDiscard, "tab.toggle_auto_discard", "Protect / Allow Auto-Discard", G::TabsRow,
       PM::TabCommon, BuiltinIcon::Lock, Keyboard::Shortcut{}},
      {Id::TabAddToReadingList, "tab.add_reading_list", "Add to Reading List", G::TabsRow, PM::TabCommon,
       BuiltinIcon::Book, Keyboard::Shortcut{}},
      {Id::TabConvertToShortcut, "tab.convert_shortcut", "Convert to Shortcut", G::TabsRow, PM::TabCommon,
       BuiltinIcon::ArrowsContract, Keyboard::Shortcut{}},
      {Id::TabCloseWindow, "tab.close_window", "Close Browser Window", G::TabsRow, PM::TabCommon,
       BuiltinIcon::Power, key(Qt::Key_X, Qt::ControlModifier)},
      {Id::TabCloseDuplicates, "tab.close_duplicates", "Close Duplicate Tabs", G::TabsRow, PM::TabCommon,
       BuiltinIcon::Trash, Keyboard::Shortcut{}},

      // Tabs Row (Non-Media)
      {Id::TabSearchInTab, "tab.search_in_tab", "Search in Tab (Non-Media)...", G::TabsRow, PM::TabNormal,
       BuiltinIcon::Compass, key(Qt::Key_Right)},
      {Id::TabInputSearch, "tab.input_search", "Input Search in Active Tab (Non-Media)...", G::TabsRow,
       PM::TabNormal, BuiltinIcon::MagnifyingGlass, key(Qt::Key_Left)},

      // Tabs Row (Media Playing)
      {Id::MediaTogglePlay, "tab.media.toggle", "Play / Pause Media", G::TabsMedia, PM::TabMedia,
       BuiltinIcon::Play, key(Qt::Key_Left, Qt::ControlModifier)},
      {Id::MediaSeekFwd, "tab.media.seek_fwd", "Seek Forward (+5s)", G::TabsMedia, PM::TabMedia,
       BuiltinIcon::Forward, key(Qt::Key_Right)},
      {Id::MediaSeekBack, "tab.media.seek_back", "Seek Backward (-5s)", G::TabsMedia, PM::TabMedia,
       BuiltinIcon::Rewind, key(Qt::Key_Left)},
      {Id::MediaSpeedUp, "tab.media.speed_up", "Increase Speed (+0.25x)", G::TabsMedia, PM::TabMedia,
       BuiltinIcon::Plus, key(Qt::Key_Period, Qt::ShiftModifier)},
      {Id::MediaSpeedDown, "tab.media.speed_down", "Decrease Speed (-0.25x)", G::TabsMedia, PM::TabMedia,
       BuiltinIcon::Minus, key(Qt::Key_Comma, Qt::ShiftModifier)},
      {Id::MediaSearchInTab, "tab.media.search_in_tab", "Search in Tab (Media Active)...", G::TabsMedia,
       PM::TabMedia, BuiltinIcon::Compass, key(Qt::Key_Right, Qt::ShiftModifier)},
      {Id::MediaInputSearch, "tab.media.input_search", "Input Search in Tab (Media Active)...", G::TabsMedia,
       PM::TabMedia, BuiltinIcon::MagnifyingGlass, key(Qt::Key_Left, Qt::ShiftModifier)},

      // Collapsed Group Row
      {Id::GroupOpen, "group.open", "Open Tab Group", G::CollapsedGroups, PM::CollapsedGroup,
       BuiltinIcon::Layers, Keyboard::Shortcut::enter()},
      {Id::GroupEdit, "group.edit", "Edit Group Name & Color...", G::CollapsedGroups, PM::CollapsedGroup,
       BuiltinIcon::Pencil, key(Qt::Key_E, Qt::ControlModifier)},
      {Id::GroupUngroupAll, "group.ungroup_all", "Ungroup All Tabs", G::CollapsedGroups, PM::CollapsedGroup,
       BuiltinIcon::Tag, key(Qt::Key_W, Qt::ControlModifier)},
      {Id::GroupCloseAll, "group.close_all", "Close All Tabs in Group", G::CollapsedGroups,
       PM::CollapsedGroup, BuiltinIcon::Trash, key(Qt::Key_X, Qt::ControlModifier)},

      // Hub Navigation
      {Id::HubToggleSearchMode, "hub.toggle_search_mode", "Switch Filter / Web Search Mode", G::HubNavigation,
       PM::HubNavShared, BuiltinIcon::Switch, key(Qt::Key_Slash)},
      {Id::HubClearSearch, "hub.clear_search", "Clear Search", G::HubNavigation, PM::HubNavShared,
       BuiltinIcon::Xmark, key(Qt::Key_Apostrophe)},
      {Id::HubCycleBrowser, "hub.cycle_browser", "Cycle Connected Browser", G::HubNavigation, PM::HubNavShared,
       BuiltinIcon::SwitchWindows, key(Qt::Key_QuoteLeft)},
      {Id::HubCycleWindow, "hub.cycle_window", "Cycle Browser Window", G::HubNavigation, PM::HubNavShared,
       BuiltinIcon::AppWindowList, key(Qt::Key_Tab)},
      {Id::HubToggleCollapse, "hub.toggle_collapse", "Collapse / Expand Tab Groups", G::HubNavigation,
       PM::HubNavShared, BuiltinIcon::Layers, key(Qt::Key_A, Qt::ShiftModifier)},
      {Id::HubOpenHistory, "hub.open_history", "Open Browser History", G::HubNavigation, PM::HubNavShared,
       BuiltinIcon::Clock, key(Qt::Key_Space, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::HubOpenBookmarks, "hub.open_bookmarks", "Open Bookmarks", G::HubNavigation, PM::HubNavShared,
       BuiltinIcon::Book, key(Qt::Key_Space, Qt::ShiftModifier)},
      {Id::HubOpenDownloads, "hub.open_downloads", "Open Downloads", G::HubNavigation, PM::HubNavShared,
       BuiltinIcon::Download, key(Qt::Key_Tab, Qt::ShiftModifier)},
      {Id::HubOpenSessions, "hub.open_sessions", "Open Recently Closed & Reading List", G::HubNavigation,
       PM::HubNavShared, BuiltinIcon::RotateAntiClockwise, key(Qt::Key_Space, Qt::ControlModifier)},
      {Id::HubOpenWindowsOverview, "hub.open_windows", "Windows Overview...", G::HubNavigation,
       PM::HubNavShared, BuiltinIcon::AppWindow, Keyboard::Shortcut{}},
      {Id::HubOpenMediaOverview, "hub.open_media", "Media Controls Overview...", G::HubNavigation,
       PM::HubNavShared, BuiltinIcon::Music, Keyboard::Shortcut{}},

      // Web Search & Lucky
      {Id::WebOpenNewTab, "web.open_new_tab", "Open in New Tab", G::WebSearch, PM::WebSearch,
       BuiltinIcon::Globe01, Keyboard::Shortcut::enter()},
      {Id::WebOpenCurrentTab, "web.open_current_tab", "Open in Current Active Tab", G::WebSearch,
       PM::WebSearch, BuiltinIcon::ArrowRight, key(Qt::Key_Return, Qt::ControlModifier)},
      {Id::WebOpenFocusPopup, "web.open_focus_popup", "Open in Focus Window", G::WebSearch, PM::WebSearch,
       BuiltinIcon::FloatingWindow, key(Qt::Key_O, Qt::ControlModifier)},
      {Id::WebOpenBackground, "web.open_background", "Open in Background", G::WebSearch, PM::WebSearch,
       BuiltinIcon::AppWindowSidebarLeft, key(Qt::Key_Backslash)},
      {Id::WebSearchBrowserDefault, "web.search_default_engine", "Search with Browser Default Engine",
       G::WebSearch, PM::WebSearch, BuiltinIcon::MagnifyingGlass, Keyboard::Shortcut{}},
      {Id::WebUseAsQuery, "web.use_as_query", "Use as Search Query", G::WebSearch, PM::WebSearch,
       BuiltinIcon::Pencil, key(Qt::Key_S, Qt::ShiftModifier)},
      {Id::WebCopyUrl, "web.copy_url", "Copy URL", G::WebSearch, PM::WebSearch, BuiltinIcon::CopyClipboard,
       key(Qt::Key_C, Qt::ShiftModifier)},

      // Target Page Input
      {Id::PageInputFocus, "page_input.focus", "Focus Input Field", G::PageInput, PM::PageInputFocus,
       BuiltinIcon::ArrowRight, Keyboard::Shortcut::enter()},
      {Id::PageInputSubmit, "page_input.submit", "Fill & Submit Search", G::PageInput, PM::PageInputSubmit,
       BuiltinIcon::MagnifyingGlass, Keyboard::Shortcut::enter()},
      {Id::PageInputFill, "page_input.fill", "Fill Without Submitting", G::PageInput, PM::PageInputSubmit,
       BuiltinIcon::Pencil, key(Qt::Key_Return, Qt::ShiftModifier)},
      {Id::PageInputUseQuery, "page_input.use_query", "Use as Query", G::PageInput, PM::PageInputSubmit,
       BuiltinIcon::ArrowLeft, key(Qt::Key_S, Qt::ShiftModifier)},
      {Id::PageInputRescan, "page_input.rescan", "Rescan Page Inputs", G::PageInput, PM::PageInputEmpty,
       BuiltinIcon::ArrowClockwise, key(Qt::Key_R, Qt::ControlModifier)},

      // Bookmarks
      {Id::BookmarksEnterFolder, "bookmarks.enter_folder", "Open Folder", G::Bookmarks, PM::BookmarksFolder,
       BuiltinIcon::Folder, Keyboard::Shortcut::enter()},
      {Id::BookmarksDrillFolder, "bookmarks.drill_folder", "Drill into Folder", G::Bookmarks,
       PM::BookmarksFolder, BuiltinIcon::ArrowRight, key(Qt::Key_Right)},
      {Id::BookmarksParentFolder, "bookmarks.parent_folder", "Back to Parent Folder / All Folders",
       G::Bookmarks, PM::Bookmarks, BuiltinIcon::ArrowLeft, key(Qt::Key_Space, Qt::ShiftModifier)},
      {Id::BookmarksRenameFolder, "bookmarks.rename_folder", "Rename Folder...", G::Bookmarks,
       PM::BookmarksFolder, BuiltinIcon::Pencil, key(Qt::Key_E, Qt::ControlModifier)},
      {Id::BookmarksNewBookmark, "bookmarks.new_bookmark", "New Bookmark...", G::Bookmarks, PM::Bookmarks,
       BuiltinIcon::Plus, key(Qt::Key_N, Qt::ControlModifier)},
      {Id::BookmarksNewSubfolder, "bookmarks.new_subfolder", "New Subfolder...", G::Bookmarks,
       PM::BookmarksFolder, BuiltinIcon::NewFolder, Keyboard::Shortcut{}},
      {Id::BookmarksOpenNewTab, "bookmarks.open_new_tab", "Open in New Tab", G::Bookmarks, PM::BookmarksItem,
       BuiltinIcon::Globe01, Keyboard::Shortcut::enter()},
      {Id::BookmarksOpenCurrentTab, "bookmarks.open_current", "Open in Current Active Tab", G::Bookmarks,
       PM::BookmarksItem, BuiltinIcon::ArrowRight, key(Qt::Key_Return, Qt::ShiftModifier)},
      {Id::BookmarksOpenBackground, "bookmarks.open_bg", "Open in Background", G::Bookmarks,
       PM::BookmarksItem, BuiltinIcon::AppWindowSidebarLeft, key(Qt::Key_Backslash)},
      {Id::BookmarksOpenPopup, "bookmarks.open_popup", "Open in Focus Popup Window", G::Bookmarks,
       PM::BookmarksItem, BuiltinIcon::FloatingWindow, key(Qt::Key_O, Qt::ControlModifier)},
      {Id::BookmarksToggleDetail, "bookmarks.toggle_detail", "Show / Hide Details", G::Bookmarks,
       PM::BookmarksItem, BuiltinIcon::AppWindowSidebarRight, key(Qt::Key_I, Qt::ControlModifier)},
      {Id::BookmarksEdit, "bookmarks.edit", "Edit Bookmark...", G::Bookmarks, PM::BookmarksItem,
       BuiltinIcon::Pencil, key(Qt::Key_E, Qt::ControlModifier)},
      {Id::BookmarksMove, "bookmarks.move", "Move to Folder...", G::Bookmarks, PM::Bookmarks,
       BuiltinIcon::Folder, key(Qt::Key_M, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::BookmarksCopyUrl, "bookmarks.copy_url", "Copy Clean URL", G::Bookmarks, PM::BookmarksItem,
       BuiltinIcon::CopyClipboard, key(Qt::Key_C, Qt::ShiftModifier)},
      {Id::BookmarksCopyRawUrl, "bookmarks.copy_raw_url", "Copy Raw URL", G::Bookmarks, PM::BookmarksItem,
       BuiltinIcon::CopyClipboard, Keyboard::Shortcut{}},
      {Id::BookmarksCopyMarkdown, "bookmarks.copy_md", "Copy Markdown Link", G::Bookmarks,
       PM::BookmarksItem, BuiltinIcon::BlankDocument,
       key(Qt::Key_C, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::BookmarksCopyTitle, "bookmarks.copy_title", "Copy Title", G::Bookmarks, PM::BookmarksItem,
       BuiltinIcon::CopyClipboard, Keyboard::Shortcut{}},
      {Id::BookmarksConvertShortcut, "bookmarks.convert_shortcut", "Convert to Shortcut", G::Bookmarks,
       PM::BookmarksItem, BuiltinIcon::ArrowsContract, Keyboard::Shortcut{}},
      {Id::BookmarksDelete, "bookmarks.delete", "Delete Bookmark / Folder", G::Bookmarks, PM::Bookmarks,
       BuiltinIcon::Trash, key(Qt::Key_X, Qt::ControlModifier)},

      // History
      {Id::HistoryOpenNewTab, "history.open_new_tab", "Open in New Tab", G::History, PM::History,
       BuiltinIcon::Globe01, Keyboard::Shortcut::enter()},
      {Id::HistoryOpenCurrentTab, "history.open_current", "Open in Current Active Tab", G::History,
       PM::History, BuiltinIcon::ArrowRight, key(Qt::Key_Return, Qt::ShiftModifier)},
      {Id::HistoryOpenBackground, "history.open_bg", "Open in Background", G::History, PM::History,
       BuiltinIcon::AppWindowSidebarLeft, key(Qt::Key_Backslash)},
      {Id::HistoryOpenPopup, "history.open_popup", "Open in Focus Popup Window", G::History, PM::History,
       BuiltinIcon::FloatingWindow, key(Qt::Key_O, Qt::ControlModifier)},
      {Id::HistoryToggleDetail, "history.toggle_detail", "Show / Hide Details", G::History, PM::History,
       BuiltinIcon::AppWindowSidebarRight, key(Qt::Key_I, Qt::ControlModifier)},
      {Id::HistoryCopyUrl, "history.copy_url", "Copy Clean URL", G::History, PM::History,
       BuiltinIcon::CopyClipboard, key(Qt::Key_C, Qt::ShiftModifier)},
      {Id::HistoryCopyRawUrl, "history.copy_raw_url", "Copy Raw URL", G::History, PM::History,
       BuiltinIcon::CopyClipboard, Keyboard::Shortcut{}},
      {Id::HistoryCopyMarkdown, "history.copy_md", "Copy Markdown Link", G::History, PM::History,
       BuiltinIcon::BlankDocument, key(Qt::Key_C, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::HistoryCopyTitle, "history.copy_title", "Copy Title", G::History, PM::History,
       BuiltinIcon::CopyClipboard, Keyboard::Shortcut{}},
      {Id::HistoryConvertShortcut, "history.convert_shortcut", "Convert to Shortcut", G::History,
       PM::History, BuiltinIcon::ArrowsContract, Keyboard::Shortcut{}},
      {Id::HistoryDeleteUrl, "history.delete_url", "Delete URL from History", G::History, PM::History,
       BuiltinIcon::Trash, key(Qt::Key_X, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::HistoryClearAll, "history.clear_all", "Clear All Browser History", G::History, PM::History,
       BuiltinIcon::Trash, Keyboard::Shortcut{}},
      {Id::HistoryClearLastHour, "history.clear_last_hour", "Clear Last Hour", G::History, PM::History,
       BuiltinIcon::Clock, Keyboard::Shortcut{}},
      {Id::HistoryClearLast24Hours, "history.clear_last_24h", "Clear Last 24 Hours", G::History, PM::History,
       BuiltinIcon::Clock, Keyboard::Shortcut{}},
      {Id::HistoryClearLast7Days, "history.clear_last_7d", "Clear Last 7 Days", G::History, PM::History,
       BuiltinIcon::Clock, Keyboard::Shortcut{}},

      // Downloads
      {Id::DownloadsRevealFile, "downloads.reveal_file", "Show in File Manager", G::Downloads, PM::Downloads,
       BuiltinIcon::Folder, Keyboard::Shortcut::enter()},
      {Id::DownloadsResume, "downloads.resume", "Resume Download", G::Downloads, PM::Downloads,
       BuiltinIcon::Play, Keyboard::Shortcut{}},
      {Id::DownloadsPause, "downloads.pause", "Pause Download", G::Downloads, PM::Downloads,
       BuiltinIcon::Pause, Keyboard::Shortcut{}},
      {Id::DownloadsCancel, "downloads.cancel", "Cancel Download", G::Downloads, PM::Downloads,
       BuiltinIcon::Xmark, Keyboard::Shortcut{}},
      {Id::DownloadsRenameDisk, "downloads.rename_disk", "Rename File on Disk...", G::Downloads,
       PM::Downloads, BuiltinIcon::Pencil, key(Qt::Key_E, Qt::ControlModifier)},
      {Id::DownloadsToggleDetail, "downloads.toggle_detail", "Show / Hide Details", G::Downloads,
       PM::Downloads, BuiltinIcon::AppWindowSidebarRight, key(Qt::Key_I, Qt::ControlModifier)},
      {Id::DownloadsCopyPath, "downloads.copy_path", "Copy File Path", G::Downloads, PM::Downloads,
       BuiltinIcon::CopyClipboard, key(Qt::Key_C, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::DownloadsCopyUrl, "downloads.copy_url", "Copy Download URL", G::Downloads, PM::Downloads,
       BuiltinIcon::CopyClipboard, Keyboard::Shortcut{}},
      {Id::DownloadsErase, "downloads.erase", "Remove from Download History", G::Downloads, PM::Downloads,
       BuiltinIcon::Trash, key(Qt::Key_X, Qt::ControlModifier)},
      {Id::DownloadsDeleteDisk, "downloads.delete_disk", "Delete File from Disk", G::Downloads,
       PM::Downloads, BuiltinIcon::Trash, key(Qt::Key_X, Qt::ControlModifier | Qt::ShiftModifier)},

      // Sessions & Reading List
      {Id::SessionsRestore, "sessions.restore", "Restore Closed Tab / Window", G::Sessions,
       PM::SessionsClosed, BuiltinIcon::RotateAntiClockwise, Keyboard::Shortcut::enter()},
      {Id::SessionsCopyUrl, "sessions.copy_url", "Copy Clean URL", G::Sessions, PM::SessionsClosed,
       BuiltinIcon::CopyClipboard, key(Qt::Key_C, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::ReadingListOpen, "reading_list.open", "Open Reading List Item", G::Sessions, PM::ReadingList,
       BuiltinIcon::Globe01, Keyboard::Shortcut::enter()},
      {Id::ReadingListToggleRead, "reading_list.toggle_read", "Mark as Read / Unread", G::Sessions,
       PM::ReadingList, BuiltinIcon::CheckCircle, key(Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::ReadingListAdd, "reading_list.add", "Add URL to Reading List...", G::Sessions, PM::ReadingList,
       BuiltinIcon::Plus, key(Qt::Key_N, Qt::ControlModifier)},
      {Id::ReadingListCopyUrl, "reading_list.copy_url", "Copy Clean URL", G::Sessions, PM::ReadingList,
       BuiltinIcon::CopyClipboard, key(Qt::Key_C, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::ReadingListRemove, "reading_list.remove", "Remove from Reading List", G::Sessions, PM::ReadingList,
       BuiltinIcon::Trash, key(Qt::Key_X, Qt::ControlModifier)},

      // Windows & Tab Groups Overview
      {Id::WinOverviewFocus, "win_overview.focus", "Focus Window", G::WindowsOverview, PM::WindowsOverviewWin,
       BuiltinIcon::Switch, Keyboard::Shortcut::enter()},
      {Id::WinOverviewNewWindow, "win_overview.new_window", "New Browser Window", G::WindowsOverview,
       PM::WindowsOverviewWin, BuiltinIcon::Plus, key(Qt::Key_N, Qt::ControlModifier)},
      {Id::WinOverviewNewIncognito, "win_overview.new_incognito", "New Incognito Window", G::WindowsOverview,
       PM::WindowsOverviewWin, BuiltinIcon::EyeDisabled,
       key(Qt::Key_N, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::WinOverviewMergeAll, "win_overview.merge_all", "Merge All Windows Into This Window",
       G::WindowsOverview, PM::WindowsOverviewWin, BuiltinIcon::Layers, Keyboard::Shortcut{}},
      {Id::WinOverviewClose, "win_overview.close", "Close Window", G::WindowsOverview, PM::WindowsOverviewWin,
       BuiltinIcon::Trash, key(Qt::Key_X, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::GroupOverviewSwitch, "win_overview.group_switch", "Switch to Group", G::WindowsOverview,
       PM::WindowsOverviewGroup, BuiltinIcon::Switch, Keyboard::Shortcut::enter()},
      {Id::GroupOverviewToggleCollapse, "win_overview.group_collapse", "Collapse / Expand Group",
       G::WindowsOverview, PM::WindowsOverviewGroup, BuiltinIcon::ArrowsContract,
       key(Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier)},
      {Id::GroupOverviewEdit, "win_overview.group_edit", "Edit Group Name & Color...", G::WindowsOverview,
       PM::WindowsOverviewGroup, BuiltinIcon::Pencil, key(Qt::Key_E, Qt::ControlModifier)},
      {Id::GroupOverviewUngroup, "win_overview.group_ungroup", "Ungroup All Tabs", G::WindowsOverview,
       PM::WindowsOverviewGroup, BuiltinIcon::Trash, key(Qt::Key_X, Qt::ControlModifier)},

      // Media Overview
      {Id::MediaOverviewJump, "media_overview.jump", "Switch to Media Tab", G::MediaOverview,
       PM::MediaOverview, BuiltinIcon::Switch, Keyboard::Shortcut::enter()},
      {Id::MediaOverviewTogglePlay, "media_overview.toggle", "Play / Pause", G::MediaOverview,
       PM::MediaOverview, BuiltinIcon::Play, key(Qt::Key_QuoteLeft)},
      {Id::MediaOverviewSeekFwd, "media_overview.seek_fwd", "Seek Forward +10s", G::MediaOverview,
       PM::MediaOverview, BuiltinIcon::Forward, key(Qt::Key_Right)},
      {Id::MediaOverviewSeekBack, "media_overview.seek_back", "Seek Backward -10s", G::MediaOverview,
       PM::MediaOverview, BuiltinIcon::Rewind, key(Qt::Key_Left)},
      {Id::MediaOverviewSpeedUp, "media_overview.speed_up", "Speed +0.25x", G::MediaOverview,
       PM::MediaOverview, BuiltinIcon::Plus, key(Qt::Key_Plus)},
      {Id::MediaOverviewSpeedDown, "media_overview.speed_down", "Speed -0.25x", G::MediaOverview,
       PM::MediaOverview, BuiltinIcon::Minus, key(Qt::Key_Minus)},
      {Id::MediaOverviewMute, "media_overview.mute", "Mute / Unmute", G::MediaOverview, PM::MediaOverview,
       BuiltinIcon::SpeakerOff, key(Qt::Key_M, Qt::ControlModifier)},
      {Id::MediaOverviewPip, "media_overview.pip", "Toggle Picture-in-Picture", G::MediaOverview,
       PM::MediaOverview, BuiltinIcon::FloatingWindow, key(Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier)},
  }};
  return table;
}

} // namespace

BrowserShortcutsRegistry *BrowserShortcutsRegistry::instance() {
  static BrowserShortcutsRegistry s_instance;
  return &s_instance;
}

BrowserShortcutsRegistry::BrowserShortcutsRegistry(std::filesystem::path storagePath)
    : m_storagePath(std::move(storagePath)) {
  resetSlotsToDefaults();
  if (!m_storagePath.empty()) reload();
}

void BrowserShortcutsRegistry::initializeStorage(std::filesystem::path storagePath) {
  m_storagePath = std::move(storagePath);
  reload();
}

void BrowserShortcutsRegistry::resetSlotsToDefaults() {
  const auto &defs = defsTable();
  for (size_t i = 0; i < kCount; ++i) {
    m_slots[i] = SlotState{.overridden = false, .shortcut = normalizeShortcut(defs[i].defaultShortcut)};
  }
}

bool BrowserShortcutsRegistry::reload() {
  resetSlotsToDefaults();
  if (m_storagePath.empty()) return false;

  QFile file(QString::fromStdString(m_storagePath.string()));
  if (!file.exists()) return true;
  if (!file.open(QIODevice::ReadOnly)) return false;

  const auto doc = QJsonDocument::fromJson(file.readAll());
  if (!doc.isObject()) return false;

  const auto &defs = defsTable();
  const auto obj = doc.object();
  for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
    const auto id = findByKey(it.key());
    if (!id) continue;
    if (!it.value().isString()) continue;
    const QString raw = it.value().toString().trimmed();
    const auto defSc = normalizeShortcut(defs[static_cast<size_t>(*id)].defaultShortcut);
    auto &slot = m_slots[static_cast<size_t>(*id)];
    if (raw.isEmpty()) {
      slot.shortcut.reset();
      slot.overridden = defSc.has_value();
    } else if (const auto parsed = Keyboard::Shortcut::fromString(raw); parsed.isValid()) {
      slot.shortcut = parsed;
      slot.overridden = (!defSc || *defSc != parsed);
    }
  }
  return true;
}

bool BrowserShortcutsRegistry::saveToDisk() const {
  if (m_storagePath.empty()) return true;
  std::error_code ec;
  std::filesystem::create_directories(m_storagePath.parent_path(), ec);

  const auto &defs = defsTable();
  QJsonObject obj;
  for (size_t i = 0; i < kCount; ++i) {
    if (!m_slots[i].overridden) continue;
    obj.insert(QLatin1StringView(defs[i].key),
               m_slots[i].shortcut ? m_slots[i].shortcut->toString() : QString{});
  }

  QFile file(QString::fromStdString(m_storagePath.string()));
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
  return file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented)) >= 0;
}

std::optional<BrowserShortcutId> BrowserShortcutsRegistry::findByKey(const QString &keyName) {
  const auto &defs = defsTable();
  for (const auto &def : defs) {
    if (QLatin1StringView(def.key) == keyName) return def.id;
  }
  return std::nullopt;
}

std::optional<Keyboard::Shortcut> BrowserShortcutsRegistry::shortcutFor(BrowserShortcutId id) const {
  const size_t idx = static_cast<size_t>(id);
  if (idx >= kCount) return std::nullopt;
  return m_slots[idx].shortcut;
}

Keyboard::Shortcut BrowserShortcutsRegistry::defaultShortcutFor(BrowserShortcutId id) const {
  return definition(id).defaultShortcut;
}

void BrowserShortcutsRegistry::apply(AbstractAction *action, BrowserShortcutId id) const {
  if (!action) return;
  if (const auto sc = shortcutFor(id); sc && sc->isValid()) { action->setShortcut(*sc); }
}

bool BrowserShortcutsRegistry::isCustomized(BrowserShortcutId id) const {
  const size_t idx = static_cast<size_t>(id);
  return idx < kCount && m_slots[idx].overridden;
}

const BrowserShortcutDef &BrowserShortcutsRegistry::definition(BrowserShortcutId id) const {
  return defsTable()[static_cast<size_t>(id)];
}

std::span<const BrowserShortcutDef> BrowserShortcutsRegistry::definitions() const { return defsTable(); }

QString BrowserShortcutsRegistry::viewGroupTitle(BrowserShortcutViewGroup group) {
  switch (group) {
  case G::TabsRow:
    return QCoreApplication::translate("BrowserShortcuts", "Tabs Row");
  case G::TabsMedia:
    return QCoreApplication::translate("BrowserShortcuts", "Tabs Row (Media Playing)");
  case G::CollapsedGroups:
    return QCoreApplication::translate("BrowserShortcuts", "Collapsed Group Row");
  case G::HubNavigation:
    return QCoreApplication::translate("BrowserShortcuts", "Hub Navigation");
  case G::WebSearch:
    return QCoreApplication::translate("BrowserShortcuts", "Web Search & Lucky");
  case G::PageInput:
    return QCoreApplication::translate("BrowserShortcuts", "Target Page Input");
  case G::Bookmarks:
    return QCoreApplication::translate("BrowserShortcuts", "Bookmarks View");
  case G::History:
    return QCoreApplication::translate("BrowserShortcuts", "History View");
  case G::Downloads:
    return QCoreApplication::translate("BrowserShortcuts", "Downloads View");
  case G::Sessions:
    return QCoreApplication::translate("BrowserShortcuts", "Sessions & Reading List");
  case G::WindowsOverview:
    return QCoreApplication::translate("BrowserShortcuts", "Windows & Tab Groups Overview");
  case G::MediaOverview:
    return QCoreApplication::translate("BrowserShortcuts", "Media Overview");
  }
  return {};
}

QString BrowserShortcutsRegistry::viewGroupId(BrowserShortcutViewGroup group) {
  switch (group) {
  case G::TabsRow:
    return QStringLiteral("tabs");
  case G::TabsMedia:
    return QStringLiteral("tabs_media");
  case G::CollapsedGroups:
    return QStringLiteral("collapsed_groups");
  case G::HubNavigation:
    return QStringLiteral("hub_nav");
  case G::WebSearch:
    return QStringLiteral("web_search");
  case G::PageInput:
    return QStringLiteral("page_input");
  case G::Bookmarks:
    return QStringLiteral("bookmarks");
  case G::History:
    return QStringLiteral("history");
  case G::Downloads:
    return QStringLiteral("downloads");
  case G::Sessions:
    return QStringLiteral("sessions");
  case G::WindowsOverview:
    return QStringLiteral("windows_overview");
  case G::MediaOverview:
    return QStringLiteral("media_overview");
  }
  return QStringLiteral("all");
}

QString BrowserShortcutsRegistry::validateBinding(BrowserShortcutId id,
                                                  const Keyboard::Shortcut &candidate) const {
  if (!candidate.isValid() || !candidate.isValidKey() || candidate.isModifierOnly()) {
    return QCoreApplication::translate("BrowserShortcuts", "Invalid shortcut");
  }
  if (candidate.key() == Qt::Key_Escape && !candidate.hasMods()) {
    return QCoreApplication::translate("BrowserShortcuts", "Escape cannot be assigned");
  }

  const auto &targetDef = definition(id);
  const auto &defs = defsTable();
  for (size_t i = 0; i < kCount; ++i) {
    if (defs[i].id == id) continue;
    if ((defs[i].panelMask & targetDef.panelMask) == 0) continue;
    if (!m_slots[i].shortcut || !m_slots[i].shortcut->isValid()) continue;
    if (*m_slots[i].shortcut == candidate) {
      return QCoreApplication::translate("BrowserShortcuts", "Overlaps \"%1\" (%2)")
          .arg(QLatin1StringView(defs[i].label), viewGroupTitle(defs[i].group));
    }
  }
  return {};
}

QString BrowserShortcutsRegistry::currentConflictText(BrowserShortcutId id) const {
  const auto current = shortcutFor(id);
  if (!current || !current->isValid()) return {};
  return validateBinding(id, *current);
}

bool BrowserShortcutsRegistry::setShortcut(BrowserShortcutId id, const Keyboard::Shortcut &shortcut) {
  if (!validateBinding(id, shortcut).isEmpty()) return false;
  auto &slot = m_slots[static_cast<size_t>(id)];
  const auto defSc = normalizeShortcut(definition(id).defaultShortcut);
  if (defSc && shortcut == *defSc) {
    slot.overridden = false;
    slot.shortcut = defSc;
  } else {
    slot.overridden = true;
    slot.shortcut = shortcut;
  }
  return saveToDisk();
}

bool BrowserShortcutsRegistry::clearShortcut(BrowserShortcutId id) {
  auto &slot = m_slots[static_cast<size_t>(id)];
  const bool defaultIsUnassigned = !definition(id).defaultShortcut.isValid();
  slot.overridden = !defaultIsUnassigned;
  slot.shortcut.reset();
  return saveToDisk();
}

bool BrowserShortcutsRegistry::resetShortcut(BrowserShortcutId id) {
  auto &slot = m_slots[static_cast<size_t>(id)];
  slot.overridden = false;
  slot.shortcut = normalizeShortcut(definition(id).defaultShortcut);
  return saveToDisk();
}

bool BrowserShortcutsRegistry::resetAll() {
  resetSlotsToDefaults();
  return saveToDisk();
}

} // namespace vicinae::browser_ui

#pragma once
#include "internal/keyboard/keyboard.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include <QString>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>

class AbstractAction;

namespace vicinae::browser_ui {

enum class BrowserShortcutViewGroup : uint8_t {
  TabsRow = 0,
  TabsMedia,
  CollapsedGroups,
  HubNavigation,
  WebSearch,
  PageInput,
  Bookmarks,
  History,
  Downloads,
  Sessions,
  WindowsOverview,
  MediaOverview,
};

namespace ShortcutPanelMask {
inline constexpr uint32_t TabNormal = 1u << 0;
inline constexpr uint32_t TabMedia = 1u << 1;
inline constexpr uint32_t TabCommon = TabNormal | TabMedia;
inline constexpr uint32_t CollapsedGroup = 1u << 2;
inline constexpr uint32_t WebSearch = 1u << 3;
inline constexpr uint32_t HubNavShared = TabCommon | CollapsedGroup | WebSearch;
inline constexpr uint32_t PageInputFocus = 1u << 4;
inline constexpr uint32_t PageInputSubmit = 1u << 5;
inline constexpr uint32_t PageInputEmpty = 1u << 6;
inline constexpr uint32_t BookmarksFolder = 1u << 7;
inline constexpr uint32_t BookmarksItem = 1u << 8;
inline constexpr uint32_t Bookmarks = BookmarksFolder | BookmarksItem;
inline constexpr uint32_t History = 1u << 9;
inline constexpr uint32_t Downloads = 1u << 10;
inline constexpr uint32_t SessionsClosed = 1u << 11;
inline constexpr uint32_t ReadingList = 1u << 12;
inline constexpr uint32_t WindowsOverviewWin = 1u << 13;
inline constexpr uint32_t WindowsOverviewGroup = 1u << 14;
inline constexpr uint32_t MediaOverview = 1u << 15;
} // namespace ShortcutPanelMask

enum class BrowserShortcutId : uint8_t {
  TabFocus = 0,
  TabClose,
  TabFocusPopup,
  TabPin,
  TabMute,
  TabReload,
  TabHardReload,
  TabDiscard,
  TabRename,
  TabDuplicate,
  TabCreateGroup,
  TabMoveToGroup,
  TabMoveToWindow,
  TabSaveBookmark,
  TabCopyUrl,
  TabCopyRawUrl,
  TabCopyMarkdown,
  TabCopyTitle,
  TabToggleAutoDiscard,
  TabAddToReadingList,
  TabConvertToShortcut,
  TabCloseWindow,
  TabCloseDuplicates,

  TabSearchInTab,
  TabInputSearch,

  MediaTogglePlay,
  MediaSeekFwd,
  MediaSeekBack,
  MediaSpeedUp,
  MediaSpeedDown,
  MediaSearchInTab,
  MediaInputSearch,

  GroupOpen,
  GroupEdit,
  GroupUngroupAll,
  GroupCloseAll,

  HubToggleSearchMode,
  HubClearSearch,
  HubCycleBrowser,
  HubCycleWindow,
  HubToggleCollapse,
  HubOpenHistory,
  HubOpenBookmarks,
  HubOpenDownloads,
  HubOpenSessions,
  HubOpenWindowsOverview,
  HubOpenMediaOverview,

  WebOpenNewTab,
  WebOpenCurrentTab,
  WebOpenFocusPopup,
  WebOpenBackground,
  WebSearchBrowserDefault,
  WebUseAsQuery,
  WebCopyUrl,

  PageInputFocus,
  PageInputSubmit,
  PageInputFill,
  PageInputUseQuery,
  PageInputRescan,

  BookmarksEnterFolder,
  BookmarksDrillFolder,
  BookmarksParentFolder,
  BookmarksRenameFolder,
  BookmarksNewBookmark,
  BookmarksNewSubfolder,
  BookmarksOpenNewTab,
  BookmarksOpenCurrentTab,
  BookmarksOpenBackground,
  BookmarksOpenPopup,
  BookmarksToggleDetail,
  BookmarksEdit,
  BookmarksMove,
  BookmarksCopyUrl,
  BookmarksCopyRawUrl,
  BookmarksCopyMarkdown,
  BookmarksCopyTitle,
  BookmarksConvertShortcut,
  BookmarksDelete,

  HistoryOpenNewTab,
  HistoryOpenCurrentTab,
  HistoryOpenBackground,
  HistoryOpenPopup,
  HistoryToggleDetail,
  HistoryCopyUrl,
  HistoryCopyRawUrl,
  HistoryCopyMarkdown,
  HistoryCopyTitle,
  HistoryConvertShortcut,
  HistoryDeleteUrl,
  HistoryClearAll,
  HistoryClearLastHour,
  HistoryClearLast24Hours,
  HistoryClearLast7Days,

  DownloadsRevealFile,
  DownloadsResume,
  DownloadsPause,
  DownloadsCancel,
  DownloadsRenameDisk,
  DownloadsToggleDetail,
  DownloadsCopyPath,
  DownloadsCopyUrl,
  DownloadsErase,
  DownloadsDeleteDisk,

  SessionsRestore,
  SessionsCopyUrl,
  ReadingListOpen,
  ReadingListToggleRead,
  ReadingListAdd,
  ReadingListCopyUrl,
  ReadingListRemove,

  WinOverviewFocus,
  WinOverviewNewWindow,
  WinOverviewNewIncognito,
  WinOverviewMergeAll,
  WinOverviewClose,
  GroupOverviewSwitch,
  GroupOverviewToggleCollapse,
  GroupOverviewEdit,
  GroupOverviewUngroup,

  MediaOverviewJump,
  MediaOverviewTogglePlay,
  MediaOverviewSeekFwd,
  MediaOverviewSeekBack,
  MediaOverviewSpeedUp,
  MediaOverviewSpeedDown,
  MediaOverviewMute,
  MediaOverviewPip,

  Count
};

struct BrowserShortcutDef {
  BrowserShortcutId id;
  const char *key;
  const char *label;
  BrowserShortcutViewGroup group;
  uint32_t panelMask;
  BuiltinIcon icon;
  Keyboard::Shortcut defaultShortcut;
};

class BrowserShortcutsRegistry {
public:
  static constexpr size_t kCount = static_cast<size_t>(BrowserShortcutId::Count);

  static BrowserShortcutsRegistry *instance();

  explicit BrowserShortcutsRegistry(std::filesystem::path storagePath = {});

  void initializeStorage(std::filesystem::path storagePath);
  bool reload();

  std::optional<Keyboard::Shortcut> shortcutFor(BrowserShortcutId id) const;
  Keyboard::Shortcut defaultShortcutFor(BrowserShortcutId id) const;
  void apply(AbstractAction *action, BrowserShortcutId id) const;

  bool isCustomized(BrowserShortcutId id) const;
  const BrowserShortcutDef &definition(BrowserShortcutId id) const;
  std::span<const BrowserShortcutDef> definitions() const;
  static QString viewGroupTitle(BrowserShortcutViewGroup group);
  static QString viewGroupId(BrowserShortcutViewGroup group);

  QString validateBinding(BrowserShortcutId id, const Keyboard::Shortcut &candidate) const;
  QString currentConflictText(BrowserShortcutId id) const;

  bool setShortcut(BrowserShortcutId id, const Keyboard::Shortcut &shortcut);
  bool clearShortcut(BrowserShortcutId id);
  bool resetShortcut(BrowserShortcutId id);
  bool resetAll();

private:
  struct SlotState {
    bool overridden = false;
    std::optional<Keyboard::Shortcut> shortcut;
  };

  void resetSlotsToDefaults();
  bool saveToDisk() const;
  static std::optional<BrowserShortcutId> findByKey(const QString &key);

  std::filesystem::path m_storagePath;
  std::array<SlotState, kCount> m_slots{};
};

} // namespace vicinae::browser_ui

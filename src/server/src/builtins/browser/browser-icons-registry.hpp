#pragma once
#include "services/builtin-icon/builtin-icon.hpp"
#include "theme/colors.hpp"
#include <QColor>
#include <QString>
#include <QStringView>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>

namespace vicinae::browser_ui {

enum class BrowserIconGroup : uint8_t {
  WebSearch = 0,
  TabsStatus,
  ViewsAndFallbacks,
};

enum class BrowserIconId : uint8_t {
  WebSearch = 0,
  WebOpenUrl,
  WebSuggestion,
  WebInternalPage,
  LuckySearch,

  TabActiveDot,
  TabPinned,
  TabDiscarded,
  TabFrozen,
  TabPopupWindow,
  TabAudioPlaying,
  TabAudioMuted,
  CollapsedGroup,

  BookmarkFolder,
  TabFallback,
  BookmarkFallback,
  HistoryFallback,
  DownloadItem,
  SessionWindow,
  SessionFallback,
  MediaFallback,
  ReadingListFallback,
  WindowNormal,
  WindowPopup,
  TabGroupOverview,
  PageInputFocus,
  PageInputSubmit,
  PageInputSuggestion,

  Count
};

struct BrowserIconDef {
  BrowserIconId id;
  const char *key;
  const char *label;
  BrowserIconGroup group;
  const char *defaultIconName;
  const char *defaultColorSpec;
  bool dynamicGroupDefault = false;
};

class BrowserIconsRegistry {
public:
  static constexpr size_t kCount = static_cast<size_t>(BrowserIconId::Count);

  static BrowserIconsRegistry *instance();

  explicit BrowserIconsRegistry(std::filesystem::path storagePath = {});

  void initializeStorage(std::filesystem::path storagePath);
  bool reload();

  uint64_t generation() const { return m_generation; }

  const QString &iconNameFor(BrowserIconId id) const;
  const QString &colorSpecFor(BrowserIconId id) const;
  QString displayColorFor(BrowserIconId id) const;
  std::optional<ColorLike> colorFor(BrowserIconId id) const;

  bool isCustomized(BrowserIconId id) const;
  const BrowserIconDef &definition(BrowserIconId id) const;
  std::span<const BrowserIconDef> definitions() const;
  static QString groupTitle(BrowserIconGroup group);

  static bool isValidIconName(QStringView name);
  static bool isValidColorSpec(const QString &spec);
  static std::optional<ColorLike> parseColorSpec(const QString &spec);

  QString validateSlot(const QString &iconName, const QString &colorSpec) const;
  bool setSlot(BrowserIconId id, const QString &iconName, const QString &colorSpec);
  bool resetSlot(BrowserIconId id);
  bool resetAll();

private:
  struct SlotState {
    bool overridden = false;
    QString iconName;
    QString colorSpec;
    std::optional<ColorLike> color;
  };

  void resetSlotsToDefaults();
  bool saveToDisk() const;
  static std::optional<BrowserIconId> findByKey(const QString &key);
  static std::optional<ColorLike> colorForDef(const BrowserIconDef &def, const QString &spec);

  std::filesystem::path m_storagePath;
  std::array<SlotState, kCount> m_slots{};
  uint64_t m_generation = 1;
};

} // namespace vicinae::browser_ui

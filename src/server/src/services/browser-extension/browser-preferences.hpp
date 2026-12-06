#pragma once
#include <cstdint>
#include <string>

namespace vicinae::browser {

enum class LuckySearchProvider : std::uint8_t { Google, DuckDuckGo };

struct BrowserPreferences {
  LuckySearchProvider luckyProvider = LuckySearchProvider::Google;
  bool includeAllWindows = false;
  bool groupByDomain = false;
  bool openInBackground = false;
  bool clearSearchOnEnter = true;
  bool autoRedirectBookmarks = false;
  std::string bookmarksRedirectFolder = "Bookmarks Bar";
  bool confirmBeforeClosingWindow = true;
};

} // namespace vicinae::browser

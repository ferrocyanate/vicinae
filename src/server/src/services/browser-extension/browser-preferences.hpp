#pragma once
#include <string>

namespace vicinae::browser {

struct BrowserPreferences {
  bool includeAllWindows = false;
  bool groupByDomain = false;
  bool openInBackground = false;
  bool clearSearchOnEnter = true;
  bool autoRedirectBookmarks = false;
  std::string bookmarksRedirectFolder = "Bookmarks Bar";
  bool confirmBeforeClosingWindow = true;
};

} // namespace vicinae::browser

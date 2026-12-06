#pragma once
#include <QCoreApplication>
#include <glaze/core/meta.hpp>
#include "command/preference-schema.hpp"
#include "services/browser-extension/browser-preferences.hpp"

template <> struct glz::meta<vicinae::browser::LuckySearchProvider> {
  using enum vicinae::browser::LuckySearchProvider;
  static constexpr auto value = glz::enumerate("google", Google, "duckduckgo", DuckDuckGo);
};

template <> struct PreferenceSchema<vicinae::browser::BrowserPreferences> {
  Q_DECLARE_TR_FUNCTIONS(BrowserPreferences)

public:
  PreferenceMeta luckyProvider{
      .title = tr("I'm Feeling Lucky provider"),
      .description = tr("Search engine used when prefixing a query with a leading space in Web Search mode"),
      .options =
          [] {
            using P = vicinae::browser::LuckySearchProvider;
            return std::vector<Preference::DropdownData::Option>{
                option(P::Google, tr("Google (I'm Feeling Lucky)")),
                option(P::DuckDuckGo, tr("DuckDuckGo (!Bang Redirect)")),
            };
          },
  };
  PreferenceMeta includeAllWindows{
      .title = tr("Show All Windows View"),
      .description =
          tr("Show the combined All Windows view in the Switch Tabs scope dropdown and Tab cycle loop"),
  };
  PreferenceMeta groupByDomain{
      .title = tr("Group Tabs by Domain"),
      .description = tr("Organize open tabs into website domain sections inside Switch Tabs"),
  };
  PreferenceMeta openInBackground{
      .title = tr("Open Links in Background by Default"),
      .description =
          tr("Open new tabs from search, bookmarks, or history without immediately switching focus"),
  };
  PreferenceMeta clearSearchOnEnter{
      .title = tr("Clear Search Bar After Tab Action"),
      .description = tr("Clear search/filter text automatically after activating or launching a result"),
  };
  PreferenceMeta autoRedirectBookmarks{
      .title = tr("Auto-Redirect Bookmarks to Folder"),
      .description = tr("Open Bookmarks view directly inside your default bookmarks folder"),
  };
  PreferenceMeta bookmarksRedirectFolder{
      .title = tr("Default Bookmarks Folder"),
      .description = tr("Folder name used when Auto-Redirect Bookmarks is enabled (e.g. Bookmarks Bar)"),
  };
  PreferenceMeta confirmBeforeClosingWindow{
      .title = tr("Confirm Before Closing Window"),
      .description = tr("Prompt before closing an entire browser window via Ctrl+X"),
  };
};

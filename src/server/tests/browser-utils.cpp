#include <catch2/catch_test_macros.hpp>
#include <glaze/json.hpp>
#include "../src/builtins/browser/browser-icons-registry.hpp"
#include "../src/builtins/browser/browser-shortcuts-registry.hpp"
#include "../src/config/ui-layout-config.hpp"
#include "../src/ui/image/accent-extractor.hpp"
#include "../src/favicon/google-placeholder.hpp"
#include <QBuffer>
#include "../src/services/browser-extension/browser-preferences.hpp"
#include "../src/services/browser-extension/url-utils.hpp"
#include "../src/services/browser-extension/local-state-store.hpp"
#include <filesystem>

using namespace vicinae::browser;
using namespace vicinae::browser_ui;

TEST_CASE("stripTrackingParams removes tracking params while preserving functional ones", "[browser-utils]") {
  CHECK(stripTrackingParams("https://example.com/article?utm_source=x&id=42&fbclid=abc#section") ==
        "https://example.com/article?id=42#section");
  CHECK(stripTrackingParams("https://example.com/article?utm_source=x&gclid=123") ==
        "https://example.com/article");
  CHECK(stripTrackingParams("chrome://settings/passwords?search=sync") ==
        "chrome://settings/passwords?search=sync");
}

TEST_CASE("canonicalizeUrl normalizes scheme, host, default ports, and trailing slashes", "[browser-utils]") {
  CHECK(canonicalizeUrl("HTTPS://GitHub.COM:443/user/repo/?utm_medium=cpc") ==
        canonicalizeUrl("https://github.com/user/repo"));
  CHECK(canonicalizeUrl("http://example.com:80/", false) == "http://example.com/");
}

TEST_CASE("normalizeNavigableUrl distinguishes domains from search queries", "[browser-utils]") {
  CHECK(normalizeNavigableUrl("github.com/vicinae") == "https://github.com/vicinae");
  CHECK(normalizeNavigableUrl("localhost:3000/api") == "http://localhost:3000/api");
  CHECK(normalizeNavigableUrl("chrome://flags") == "chrome://flags");
  CHECK(normalizeNavigableUrl("how to center a div") == std::nullopt);
  CHECK(normalizeNavigableUrl("react") == std::nullopt);
}

TEST_CASE("formatters produce clean links, byte counts, durations, and filenames", "[browser-utils]") {
  CHECK(formatMarkdownLink("Docs [v2]", "https://a.test/?utm_source=y&q=1") ==
        "[Docs \\[v2\\]](https://a.test/?q=1)");
  CHECK(formatOrgLink("Home", "https://a.test/?fbclid=9") == "[[https://a.test/][Home]]");
  CHECK(formatBytes(1536) == "1.5 KB");
  CHECK(formatDuration(125) == "2:05");
  CHECK(formatDuration(3665) == "1:01:05");
  CHECK(formatPlaybackRate(1.25) == "1.25x");
  CHECK(formatPlaybackRate(1.5) == "1.5x");
  CHECK(sanitizeFilenameComponent("  my/report\\2026.pdf  ") == "myreport2026.pdf");
  CHECK(sanitizeFilenameComponent("..") == "");
}

TEST_CASE("BrowserLocalStateStore persists frecency and tab aliases across reloads", "[browser-utils]") {
  const auto tempFile = std::filesystem::temp_directory_path() / "vicinae-browser-local-state-test.json";
  std::filesystem::remove(tempFile);

  {
    BrowserLocalStateStore store(tempFile);
    store.recordVisit("https://github.com/vicinaehq/vicinae?utm_source=x", 1'000'000);
    store.recordVisit("https://github.com/vicinaehq/vicinae", 1'000'500);
    store.recordVisit("https://old.example.com", 0);

    CHECK(store.frecencyScore("https://github.com/vicinaehq/vicinae", 1'001'000) >
          store.frecencyScore("https://old.example.com", 50 * 24LL * 3600LL * 1000LL));

    store.setTabAlias("browser1:12", "https://github.com/vicinaehq/vicinae?fbclid=1", "Vicinae Repo");
    CHECK(store.tabAlias("browser1:12", "https://github.com/vicinaehq/vicinae") == "Vicinae Repo");
    CHECK(store.flush());
  }

  {
    BrowserLocalStateStore reloaded(tempFile);
    CHECK(reloaded.frecencyScore("https://github.com/vicinaehq/vicinae", 1'001'000) > 0.0);
    // Persisted URL alias survives browser restart even with a new runtime tabId
    CHECK(reloaded.tabAlias("browser1:99", "https://github.com/vicinaehq/vicinae") == "Vicinae Repo");
    reloaded.setTabAlias("browser1:99", "https://github.com/vicinaehq/vicinae", "");
    CHECK(reloaded.tabAlias("browser1:99", "https://github.com/vicinaehq/vicinae") == std::nullopt);
  }

  std::filesystem::remove(tempFile);
}

TEST_CASE("browserInternalScheme and buildWebSearchUrl handle schemes and Google Search", "[browser-utils]") {
  CHECK(browserInternalScheme("Brave Browser") == "brave");
  CHECK(browserInternalScheme("Vivaldi Snapshot") == "vivaldi");
  CHECK(browserInternalScheme("Google Chrome") == "chrome");
  CHECK(browserInternalScheme("Helium") == "chrome");

  const auto pages = internalBrowserPages("brave");
  REQUIRE_FALSE(pages.empty());
  CHECK(pages.front().url.starts_with("brave://"));

  CHECK(buildWebSearchUrl("qt 6", false) == "https://www.google.com/search?q=qt%206");
  CHECK(buildWebSearchUrl("qt 6", true) == "https://www.google.com/search?q=qt%206&btnI=1");
  CHECK(luckyFallbackSearchUrl("https://www.google.com/search?q=c%2B%2B%20std&btnI=1") ==
        "https://www.google.com/search?q=c%2B%2B%20std");
}

TEST_CASE("extractGoogleLuckyTarget unwraps redirects, allows Google services, and rejects challenges",
          "[browser-utils]") {
  CHECK(isGoogleLuckyUrl("https://www.google.com/search?q=qt&btnI=1"));
  CHECK_FALSE(isGoogleLuckyUrl("https://www.google.com/search?q=qt"));

  CHECK(isGoogleChallengeOrSearchLoopUrl("https://www.google.com/sorry/index?continue=x"));
  CHECK(isGoogleChallengeOrSearchLoopUrl("https://www.google.com/httpservice/retry/enablejs"));
  CHECK(isGoogleChallengeOrSearchLoopUrl("https://www.google.com/search?q=youtube"));
  CHECK_FALSE(isGoogleChallengeOrSearchLoopUrl("https://translate.google.co.in/"));

  CHECK(extractGoogleLuckyTarget(302, "https://doc.qt.io/qt-6/", "") == "https://doc.qt.io/qt-6/");
  CHECK(extractGoogleLuckyTarget(
            302, "https://www.google.com/url?q=https%3A%2F%2Fgithub.com%2Fvicinaehq%2Fvicinae&sa=U", "") ==
        "https://github.com/vicinaehq/vicinae");

  // Google-owned services must resolve directly instead of falling back to Redirect Notice
  CHECK(extractGoogleLuckyTarget(302, "https://www.google.com/url?q=https://translate.google.co.in/", "") ==
        "https://translate.google.co.in/");
  CHECK(extractGoogleLuckyTarget(302, "https://www.google.com/url?q=https://docs.google.com/document/create",
                                 "") == "https://docs.google.com/document/create");
  CHECK(extractGoogleLuckyTarget(
            302,
            "https://www.google.com/url?q=https://accounts.google.com/InteractiveLogin%3Fservice%3Dmail", "") ==
        "https://accounts.google.com/InteractiveLogin?service=mail");
  CHECK(extractGoogleLuckyTarget(302, "https://www.google.com/url?q=https://www.google.com/", "") ==
        "https://www.google.com/");

  // Preserve inner %2B without corrupting into '+'
  CHECK(extractGoogleLuckyTarget(
            302, "https://www.google.com/url?q=https://example.com/search%3Fq%3Dc%252B%252B%26page%3D2&sa=U",
            "") == "https://example.com/search?q=c%2B%2B&page=2");

  const std::string noticeHtml =
      R"(<html><head><title>Redirect Notice</title></head><body>Redirecting you to <a href="/url?q=https%3A%2F%2Fexample.org%2Fdocs%3Fa%3D1%26b%3D2&amp;sa=D">link</a></body></html>)";
  CHECK(extractGoogleLuckyTarget(200, "", noticeHtml) == "https://example.org/docs?a=1&b=2");

  const std::string localizedNoticeHtml =
      R"(<html><body><a href="https://www.google.co.in/url?q=https://maps.google.com/&amp;sa=U">here</a></body></html>)";
  CHECK(extractGoogleLuckyTarget(200, "", localizedNoticeHtml) == "https://maps.google.com/");

  const std::string metaHtml =
      R"(<html><head><meta content="0;url=https://vicinae.com/" http-equiv="refresh"></head></html>)";
  CHECK(extractGoogleLuckyTarget(200, "", metaHtml) == "https://vicinae.com/");

  CHECK(extractGoogleLuckyTarget(302, "https://www.google.com/sorry/index?continue=x", "") == std::nullopt);
  CHECK(extractGoogleLuckyTarget(302, "https://www.google.com/search?q=youtube", "") == std::nullopt);
  CHECK(extractGoogleLuckyTarget(302, "https://www.google.com/httpservice/retry/enablejs", "") ==
        std::nullopt);
  CHECK(extractGoogleLuckyTarget(200, "", "<html><a href=\"/httpservice/retry/enablejs\">js</a></html>") ==
        std::nullopt);
  CHECK(extractGoogleLuckyTarget(200, "", "<html><body>Normal Google footer</body></html>") == std::nullopt);
}

TEST_CASE("BrowserShortcutsRegistry has zero default conflicts and persists overrides",
          "[browser-shortcuts]") {
  const auto tempFile = std::filesystem::temp_directory_path() / "vicinae-browser-shortcuts-test.json";
  std::filesystem::remove(tempFile);

  {
    BrowserShortcutsRegistry reg(tempFile);
    const auto defs = reg.definitions();
    REQUIRE(defs.size() == BrowserShortcutsRegistry::kCount);
    for (size_t i = 0; i < defs.size(); ++i) {
      const auto &def = defs[i];
      INFO("Checking default shortcut: " << def.key);
      CHECK(def.id == static_cast<BrowserShortcutId>(i));
      CHECK(reg.currentConflictText(def.id).isEmpty());
    }

    CHECK(reg.defaultShortcutFor(BrowserShortcutId::GroupCloseAll) ==
          Keyboard::Shortcut(Qt::Key_X, Qt::ControlModifier));
    CHECK(reg.definition(BrowserShortcutId::GroupOpen).icon == BuiltinIcon::Layers);
    CHECK(reg.defaultShortcutFor(BrowserShortcutId::WebOpenCurrentTab) ==
          Keyboard::Shortcut(Qt::Key_Return, Qt::ControlModifier));
    CHECK(reg.defaultShortcutFor(BrowserShortcutId::BookmarksOpenCurrentTab) ==
          Keyboard::Shortcut(Qt::Key_Return, Qt::ShiftModifier));
    CHECK(reg.defaultShortcutFor(BrowserShortcutId::BookmarksMove) ==
          Keyboard::Shortcut(Qt::Key_M, Qt::ControlModifier | Qt::ShiftModifier));
    CHECK(reg.defaultShortcutFor(BrowserShortcutId::BookmarksParentFolder) ==
          Keyboard::Shortcut(Qt::Key_Space, Qt::ShiftModifier));
    CHECK(reg.defaultShortcutFor(BrowserShortcutId::HistoryOpenCurrentTab) ==
          Keyboard::Shortcut(Qt::Key_Return, Qt::ShiftModifier));
    CHECK(reg.defaultShortcutFor(BrowserShortcutId::WebOpenBackground) ==
          Keyboard::Shortcut(Qt::Key_Backslash));
    CHECK(reg.defaultShortcutFor(BrowserShortcutId::TabClose) ==
          Keyboard::Shortcut(Qt::Key_Return, Qt::ControlModifier));
    CHECK_FALSE(BrowserPreferences{}.includeAllWindows);

    // Unassigned-by-default actions resolve cleanly to std::nullopt without overriding
    CHECK_FALSE(reg.shortcutFor(BrowserShortcutId::TabMoveToWindow).has_value());
    CHECK_FALSE(reg.isCustomized(BrowserShortcutId::TabMoveToWindow));
    CHECK_FALSE(reg.shortcutFor(BrowserShortcutId::HistoryClearLastHour).has_value());
    CHECK_FALSE(reg.shortcutFor(BrowserShortcutId::HistoryClearLast24Hours).has_value());
    CHECK_FALSE(reg.shortcutFor(BrowserShortcutId::HistoryClearLast7Days).has_value());
    CHECK(reg.shortcutFor(BrowserShortcutId::DownloadsRevealFile) == Keyboard::Shortcut::enter());

    const Keyboard::Shortcut customMoveWin(Qt::Key_W, Qt::ControlModifier | Qt::AltModifier);
    REQUIRE(reg.setShortcut(BrowserShortcutId::TabMoveToWindow, customMoveWin));
    CHECK(reg.shortcutFor(BrowserShortcutId::TabMoveToWindow) == customMoveWin);
    CHECK(reg.isCustomized(BrowserShortcutId::TabMoveToWindow));

    // Same-panel collision is rejected (HubNavShared overlaps TabsRow)
    const auto tabCloseDefault = reg.defaultShortcutFor(BrowserShortcutId::TabClose);
    CHECK_FALSE(reg.validateBinding(BrowserShortcutId::HubOpenSessions, tabCloseDefault).isEmpty());

    // Disjoint-panel binding is allowed without conflict
    const Keyboard::Shortcut customSessions(Qt::Key_H, Qt::ControlModifier | Qt::AltModifier);
    CHECK(reg.validateBinding(BrowserShortcutId::HubOpenSessions, customSessions).isEmpty());
    REQUIRE(reg.setShortcut(BrowserShortcutId::HubOpenSessions, customSessions));
    CHECK(reg.shortcutFor(BrowserShortcutId::HubOpenSessions) == customSessions);

    REQUIRE(reg.clearShortcut(BrowserShortcutId::TabFocusPopup));
    CHECK_FALSE(reg.shortcutFor(BrowserShortcutId::TabFocusPopup).has_value());
    CHECK(reg.isCustomized(BrowserShortcutId::TabFocusPopup));
  }

  {
    BrowserShortcutsRegistry reloaded(tempFile);
    CHECK(reloaded.shortcutFor(BrowserShortcutId::HubOpenSessions) ==
          Keyboard::Shortcut(Qt::Key_H, Qt::ControlModifier | Qt::AltModifier));
    CHECK(reloaded.isCustomized(BrowserShortcutId::HubOpenSessions));
    CHECK(reloaded.shortcutFor(BrowserShortcutId::TabMoveToWindow) ==
          Keyboard::Shortcut(Qt::Key_W, Qt::ControlModifier | Qt::AltModifier));
    CHECK_FALSE(reloaded.shortcutFor(BrowserShortcutId::TabFocusPopup).has_value());
    CHECK(reloaded.isCustomized(BrowserShortcutId::TabFocusPopup));

    // Clearing an unassigned-by-default action returns cleanly to non-customized default state
    REQUIRE(reloaded.clearShortcut(BrowserShortcutId::TabMoveToWindow));
    CHECK_FALSE(reloaded.shortcutFor(BrowserShortcutId::TabMoveToWindow).has_value());
    CHECK_FALSE(reloaded.isCustomized(BrowserShortcutId::TabMoveToWindow));

    REQUIRE(reloaded.resetShortcut(BrowserShortcutId::HubOpenSessions));
    CHECK(reloaded.shortcutFor(BrowserShortcutId::HubOpenSessions) ==
          Keyboard::Shortcut(Qt::Key_Space, Qt::ControlModifier));
    CHECK_FALSE(reloaded.isCustomized(BrowserShortcutId::HubOpenSessions));

    REQUIRE(reloaded.resetAll());
    CHECK(reloaded.shortcutFor(BrowserShortcutId::TabFocusPopup).has_value());
  }

  std::filesystem::remove(tempFile);
}

TEST_CASE("BrowserIconsRegistry validates icons, hex/named colors, and persists overrides",
          "[browser-icons]") {
  using vicinae::browser_ui::BrowserIconId;
  using vicinae::browser_ui::BrowserIconsRegistry;

  const auto tempFile = std::filesystem::temp_directory_path() / "vicinae-browser-icons-test.json";
  std::filesystem::remove(tempFile);

  {
    BrowserIconsRegistry reg(tempFile);

    const auto defs = reg.definitions();
    REQUIRE(defs.size() == BrowserIconsRegistry::kCount);
    for (size_t i = 0; i < defs.size(); ++i) {
      CHECK(defs[i].id == static_cast<BrowserIconId>(i));
    }

    CHECK(reg.iconNameFor(BrowserIconId::WebSearch) == "arrow-right-circle-filled");
    CHECK(reg.colorSpecFor(BrowserIconId::WebSearch) == "green");
    CHECK(reg.iconNameFor(BrowserIconId::LuckySearch) == "brush");
    CHECK(reg.colorSpecFor(BrowserIconId::LuckySearch) == "pink");
    CHECK(reg.iconNameFor(BrowserIconId::TabDiscarded) == "livestream-disabled-01");
    CHECK(reg.colorSpecFor(BrowserIconId::TabDiscarded) == "secondary-text");
    CHECK(reg.iconNameFor(BrowserIconId::TabFallback) == "center");
    CHECK(reg.iconNameFor(BrowserIconId::BookmarkFallback) == "center");
    CHECK(reg.iconNameFor(BrowserIconId::CollapsedGroup) == "layers");
    CHECK_FALSE(reg.colorFor(BrowserIconId::CollapsedGroup).has_value());
    CHECK_FALSE(reg.isCustomized(BrowserIconId::WebSearch));

    CHECK(BrowserIconsRegistry::isValidIconName(u"globe-01"));
    CHECK(BrowserIconsRegistry::isValidIconName(u"bookmark"));
    CHECK_FALSE(BrowserIconsRegistry::isValidIconName(u""));
    CHECK_FALSE(BrowserIconsRegistry::isValidIconName(u"nonexistent-icon-xyz"));

    CHECK(BrowserIconsRegistry::isValidColorSpec("#FF4D8D"));
    CHECK(BrowserIconsRegistry::isValidColorSpec("#abc"));
    CHECK(BrowserIconsRegistry::isValidColorSpec("cyan"));
    CHECK(BrowserIconsRegistry::isValidColorSpec("secondary-text"));
    CHECK(BrowserIconsRegistry::isValidColorSpec("default"));
    CHECK(BrowserIconsRegistry::isValidColorSpec(""));
    CHECK_FALSE(BrowserIconsRegistry::isValidColorSpec("not-a-color"));
    CHECK_FALSE(BrowserIconsRegistry::isValidColorSpec("#12"));

    CHECK_FALSE(reg.validateSlot("nonexistent-icon-xyz", "green").isEmpty());
    CHECK_FALSE(reg.validateSlot("moon", "not-a-color").isEmpty());
    CHECK(reg.validateSlot("moon", "#FF4D8D").isEmpty());
    CHECK_FALSE(reg.setSlot(BrowserIconId::WebSearch, "nonexistent-icon-xyz", "green"));
    CHECK_FALSE(reg.setSlot(BrowserIconId::WebSearch, "moon", "not-a-color"));

    REQUIRE(reg.setSlot(BrowserIconId::WebSearch, "bookmark", "#FF4D8D"));
    CHECK(reg.isCustomized(BrowserIconId::WebSearch));
    CHECK(reg.iconNameFor(BrowserIconId::WebSearch) == "bookmark");
    CHECK(reg.colorSpecFor(BrowserIconId::WebSearch) == "#FF4D8D");
    REQUIRE(reg.colorFor(BrowserIconId::WebSearch).has_value());

    REQUIRE(reg.setSlot(BrowserIconId::TabDiscarded, "snowflake", "cyan"));
    REQUIRE(reg.setSlot(BrowserIconId::LuckySearch, "clock", "none"));
    CHECK(reg.colorSpecFor(BrowserIconId::LuckySearch).isEmpty());
    CHECK_FALSE(reg.colorFor(BrowserIconId::LuckySearch).has_value());

    BrowserIconsRegistry reloaded(tempFile);
    CHECK(reloaded.isCustomized(BrowserIconId::WebSearch));
    CHECK(reloaded.iconNameFor(BrowserIconId::WebSearch) == "bookmark");
    CHECK(reloaded.colorSpecFor(BrowserIconId::WebSearch) == "#FF4D8D");
    REQUIRE(reloaded.colorFor(BrowserIconId::WebSearch).has_value());

    CHECK(reloaded.iconNameFor(BrowserIconId::TabDiscarded) == "snowflake");
    CHECK(reloaded.colorSpecFor(BrowserIconId::TabDiscarded) == "cyan");

    CHECK(reloaded.iconNameFor(BrowserIconId::LuckySearch) == "clock");
    CHECK(reloaded.colorSpecFor(BrowserIconId::LuckySearch).isEmpty());
    CHECK_FALSE(reloaded.colorFor(BrowserIconId::LuckySearch).has_value());

    REQUIRE(reloaded.setSlot(BrowserIconId::LuckySearch, "clock", "default"));
    CHECK(reloaded.colorSpecFor(BrowserIconId::LuckySearch) == "pink");
    CHECK(reloaded.colorFor(BrowserIconId::LuckySearch).has_value());

    REQUIRE(reloaded.resetSlot(BrowserIconId::WebSearch));
    CHECK_FALSE(reloaded.isCustomized(BrowserIconId::WebSearch));
    CHECK(reloaded.iconNameFor(BrowserIconId::WebSearch) == "arrow-right-circle-filled");
    CHECK(reloaded.colorSpecFor(BrowserIconId::WebSearch) == "green");

    REQUIRE(reloaded.resetAll());
    CHECK_FALSE(reloaded.isCustomized(BrowserIconId::TabDiscarded));
    CHECK(reloaded.iconNameFor(BrowserIconId::TabDiscarded) == "livestream-disabled-01");
    CHECK_FALSE(reloaded.isCustomized(BrowserIconId::LuckySearch));
  }

  std::filesystem::remove(tempFile);
}

TEST_CASE("UiLayoutConfig partial JSON overrides preserve defaults via snake_case keys", "[ui-config]") {
  const std::string json = R"json({
    "overlay_search_bar": true,
    "border": { "inner_width": 2, "pill_outer_alpha": 0.4 },
    "search_bar": {
      "margin_left": 20,
      "ask_ai_text_size": 10.5,
      "ask_ai_spacing": 6,
      "ask_ai_offset_x": -2,
      "ask_ai_offset_y": 1,
      "loading_bar_height": 2.0,
      "loading_bar_glow_height": 10,
      "loading_bar_glow_alpha": 0.5,
      "loading_bar_duration_ms": 1100,
      "loading_bar_beam_ratio": 0.4,
      "loading_bar_color": "#38bdf8",
      "leading_icon": { "enabled": true, "name": "raycast", "size": 18, "offset_x": 2 }
    },
    "list": {
      "item_spacing": 6,
      "icon_size": 24,
      "accessory_icon_size": 16,
      "alias_height": 22,
      "alias_horizontal_padding": 8,
      "alias_space_icon_size": 15,
      "alias_offset_x": 2,
      "alias_offset_y": -1,
      "alias_content_offset_x": 1,
      "alias_content_offset_y": 1
    },
    "selection": { "color": "#3b82f6", "opacity": 0.2, "subtitle_color": "#e2e8f0" },
    "hover": { "opacity": 0.08, "subtitle_color": "#cbd5e1" },
    "typography": { "title_size": 12.5, "subtitle_size": 10.0 },
    "keycaps": {
      "height": 22,
      "icon_size": 16,
      "status_bar_icon_size": 15,
      "offset_x": -3,
      "offset_y": 1,
      "content_offset_x": 1,
      "content_offset_y": -1,
      "tab_height": 24,
      "tab_min_width": 30,
      "tab_radius": 7,
      "tab_offset_x": 2,
      "tab_offset_y": -1,
      "status_bar_offset_x": 1,
      "status_bar_offset_y": -1
    },
    "status_bar": {
      "pill_height": 38,
      "pill_button_inner_radius": 5,
      "pill_button_inset": 4,
      "pill_button_divider_spacing": 3,
      "morph_duration_ms": 200,
      "toast_glow_fade_stop": 0.65
    },
    "popups": { "action_panel_radius": 16, "blur_enabled": true, "frosted_opacity": 0.7 },
    "animations": {
      "enabled": true,
      "speed_scale": 0.85,
      "compact_morph": { "enabled": true, "duration_ms": 250, "easing": "out_back", "blur_region_sync": "snap" },
      "open_pop": { "duration_ms": 180, "start_scale": 0.94, "start_opacity": 0.9, "offset_y": -10 },
      "close_pop": { "enabled": true, "duration_ms": 110, "end_scale": 0.95, "end_opacity": 0.7, "offset_y": -6 },
      "bang_pop": {
        "trigger_on_bang": true,
        "trigger_on_lucky": false,
        "min_scale": 0.965,
        "rebounce_scale": 1.022,
        "splash_alpha": 0.26,
        "outer_splash_spread": 48,
        "fallback_color": "#ff5500",
        "splash_origin": "zen",
        "splash_spread": 0.9
      },
      "page_transition": { "duration_ms": 160, "slide_distance": 24 },
      "completer_pop": { "duration_ms": 150, "start_scale": 0.9 },
      "quick_access_pop": { "duration_ms": 100, "start_scale": 0.82 },
      "popover_pop": {
        "enabled": true,
        "open_duration_ms": 140,
        "close_duration_ms": 80,
        "start_scale": 0.91,
        "end_scale": 0.92,
        "start_opacity": 0.2,
        "end_opacity": 0.05,
        "overshoot": 1.25
      }
    }
  })json";

  config::Partial<config::UiLayoutConfig> patch;
  const auto readErr = glz::read_json(patch, json);
  REQUIRE_FALSE(readErr);

  config::UiLayoutConfig defaults;
  CHECK(defaults.animations.bangPop.triggerOnLucky);
  CHECK(defaults.animations.popoverPop.enabled);
  CHECK(defaults.animations.popoverPop.openDurationMs == 155);
  CHECK(defaults.animations.popoverPop.closeDurationMs == 95);
  std::string mergedBuf;
  REQUIRE_FALSE(glz::write_json(glz::merge{defaults, patch}, mergedBuf));

  config::UiLayoutConfig merged;
  REQUIRE_FALSE(glz::read_json(merged, mergedBuf));

  CHECK(merged.overlaySearchBar);
  CHECK(merged.scrollFadeEnabled);
  CHECK(merged.border.innerWidth == 2);
  CHECK(merged.border.outerWidth == 1);
  CHECK(merged.searchBar.marginLeft == 20);
  CHECK(merged.searchBar.marginRight == 16);
  CHECK(merged.searchBar.askAiTextSize == 10.5F);
  CHECK(merged.searchBar.askAiSpacing == 6);
  CHECK(merged.searchBar.askAiOffsetX == -2);
  CHECK(merged.searchBar.askAiOffsetY == 1);
  CHECK(merged.searchBar.loadingBarHeight == 2.0F);
  CHECK(merged.searchBar.loadingBarGlowHeight == 10);
  CHECK(merged.searchBar.loadingBarGlowAlpha == 0.5F);
  CHECK(merged.searchBar.loadingBarDurationMs == 1100);
  CHECK(merged.searchBar.loadingBarBeamRatio == 0.4F);
  CHECK(merged.searchBar.loadingBarColor == "#38bdf8");
  CHECK(merged.searchBar.leadingIcon.enabled);
  CHECK(merged.searchBar.leadingIcon.name == "raycast");
  CHECK(merged.searchBar.leadingIcon.size == 18);
  CHECK(merged.searchBar.leadingIcon.offsetX == 2);
  CHECK(merged.list.itemSpacing == 6);
  CHECK(merged.list.itemHeight == 38);
  CHECK(merged.list.iconSize == 24);
  CHECK(merged.list.accessoryIconSize == 16);
  CHECK(merged.list.aliasHeight == 22);
  CHECK(merged.list.aliasHorizontalPadding == 8);
  CHECK(merged.list.aliasSpaceIconSize == 15);
  CHECK(merged.list.aliasOffsetX == 2);
  CHECK(merged.list.aliasOffsetY == -1);
  CHECK(merged.list.aliasContentOffsetX == 1);
  CHECK(merged.list.aliasContentOffsetY == 1);
  CHECK(merged.selection.color == "#3b82f6");
  CHECK(merged.selection.subtitleColor == "#e2e8f0");
  CHECK(merged.hover.subtitleColor == "#cbd5e1");
  CHECK(merged.typography.titleSize == 12.5F);
  CHECK(merged.keycaps.iconSize == 16);
  CHECK(merged.keycaps.statusBarIconSize == 15);
  CHECK(merged.keycaps.offsetX == -3);
  CHECK(merged.keycaps.offsetY == 1);
  CHECK(merged.keycaps.contentOffsetX == 1);
  CHECK(merged.keycaps.contentOffsetY == -1);
  CHECK(merged.keycaps.tabHeight == 24);
  CHECK(merged.keycaps.tabMinWidth == 30);
  CHECK(merged.keycaps.tabRadius == 7);
  CHECK(merged.keycaps.tabOffsetX == 2);
  CHECK(merged.keycaps.tabOffsetY == -1);
  CHECK(merged.keycaps.statusBarOffsetX == 1);
  CHECK(merged.keycaps.statusBarOffsetY == -1);
  CHECK(merged.statusBar.pillHeight == 38);
  CHECK(merged.statusBar.pillButtonInnerRadius == 5);
  CHECK(merged.statusBar.pillButtonInset == 4);
  CHECK(merged.statusBar.pillButtonDividerSpacing == 3);
  CHECK(merged.statusBar.morphDurationMs == 200);
  CHECK(merged.popups.actionPanelRadius == 16);
  CHECK(merged.animations.enabled);
  CHECK(merged.animations.speedScale == 0.85F);
  CHECK(merged.animations.compactMorph.durationMs == 250);
  CHECK(merged.animations.compactMorph.easing == "out_back");
  CHECK(merged.animations.compactMorph.blurRegionSync == "snap");
  CHECK(merged.animations.openPop.startScale == 0.94F);
  CHECK(merged.animations.openPop.startOpacity == 0.9F);
  CHECK(merged.animations.openPop.offsetY == -10);
  CHECK(merged.animations.closePop.enabled);
  CHECK(merged.animations.closePop.durationMs == 110);
  CHECK(merged.animations.closePop.endScale == 0.95F);
  CHECK(merged.animations.closePop.endOpacity == 0.7F);
  CHECK(merged.animations.closePop.offsetY == -6);
  CHECK(merged.animations.bangPop.minScale == 0.965F);
  CHECK(merged.animations.bangPop.rebounceScale == 1.022F);
  CHECK(merged.animations.bangPop.splashAlpha == 0.26F);
  CHECK(merged.animations.bangPop.outerSplashSpread == 48);
  CHECK(merged.animations.bangPop.fallbackColor == "#ff5500");
  CHECK(merged.animations.bangPop.splashOrigin == "zen");
  CHECK(merged.animations.bangPop.splashSpread == 0.9F);
  CHECK(merged.animations.bangPop.triggerOnAlias);
  CHECK(merged.animations.bangPop.triggerOnBang);
  CHECK_FALSE(merged.animations.bangPop.triggerOnLucky);
  CHECK(merged.animations.pageTransition.slideDistance == 24);
  CHECK(merged.animations.completerPop.startScale == 0.9F);
  CHECK(merged.animations.quickAccessPop.startScale == 0.82F);
  CHECK(merged.animations.popoverPop.enabled);
  CHECK(merged.animations.popoverPop.openDurationMs == 140);
  CHECK(merged.animations.popoverPop.closeDurationMs == 80);
  CHECK(merged.animations.popoverPop.startScale == 0.91F);
  CHECK(merged.animations.popoverPop.endScale == 0.92F);
  CHECK(merged.animations.popoverPop.startOpacity == 0.2F);
  CHECK(merged.animations.popoverPop.endOpacity == 0.05F);
  CHECK(merged.animations.popoverPop.overshoot == 1.25F);
}

TEST_CASE("ImageAccent extracts saturated brand colors while skipping grayscale", "[ui-accent]") {
  QImage whiteAndOrange(16, 16, QImage::Format_ARGB32);
  whiteAndOrange.fill(Qt::white);
  for (int y = 5; y < 11; ++y) {
    for (int x = 5; x < 11; ++x) {
      whiteAndOrange.setPixelColor(x, y, QColor(255, 92, 20));
    }
  }
  const QColor accent = ImageAccent::extractDominantAccent(whiteAndOrange, true);
  REQUIRE(accent.isValid());
  CHECK(accent.hue() >= 10);
  CHECK(accent.hue() <= 35);

  QImage monoIcon(16, 16, QImage::Format_ARGB32);
  monoIcon.fill(Qt::transparent);
  for (int y = 4; y < 12; ++y) {
    for (int x = 4; x < 12; ++x) {
      monoIcon.setPixelColor(x, y, QColor(220, 220, 220));
    }
  }
  CHECK_FALSE(ImageAccent::extractDominantAccent(monoIcon, true).isValid());
}

TEST_CASE("Google placeholder favicon detector rejects default 16x16 globe and reloaded copies",
          "[favicon]") {
  // Exact 726-byte 16x16 default globe PNG served by Google /s2/favicons when no icon exists.
  const QByteArray globePng = QByteArray::fromBase64(
      "iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAACXBIWXMAAAsSAAALEgHS3X78AAACiElEQVQ4EaVTzU8TURCf2"
      "tJuS7tQtlRb6UKBIkQwkRRSEzkQgyEc6lkOKgcOph78Y+CgjXjDs2i44FXY9AMTlQRUELZapVlouy3d7kKtb0Zr0MSLTvL2"
      "zb75eL838xtTvV6H/xELBptMJojeXLCXyobnyog4YhzXYvmCFi6qVSfaeRdXdrfaU1areV5KykmX06rcvzumjY/1ggkR3Jh"
      "+bNf1mr8v1D5bLuvR3qDgFbvbBJYIrE1mCIoCrKxsHuzK+Rzvsi29+6DEbTZz9unijEYI8ObBgXOzlcrx9OAlXyDYKUCzw"
      "wrDQx1wVDGg089Dt+gR3mxmhcUnaWeoxwMbm/vzDFzmDEKMMNhquRqduT1KwXiGt0vre6iSeAUHNDE0d26NBtAXY9BACQy"
      "jFusKuL2Ry+IPb/Y9ZglwuVscdHaknUChqLF/O4jn3V5dP4mhgRJgwSYm+gV0Oi3XrvYB30yvhGa7BS70eGFHPoTJyQHhM"
      "K+F0ZesRVVznvXw5Ixv7/C10moEo6OZXbWvlFAF9FVZDOqEABUMRIkMd8GnLwVWg9/RkJF9sA4oDfYQAuzzjqzwvnaRUFx"
      "n/X2ZlmGLXAE7AL52B4xHgqAUqrC1nSNuoJkQtLkdqReszz/9aRvq90NOKdOS1nch8TpL555WDp49f3uAMXhACRjD5j4yk"
      "uCtf5PP7Fm1b0DIsl/VHGezzP1KwOiZQobFF9YyjSRYQETRENSlVzI8iK9mWlzckpSSCQHVALmN9Az1euDho9Xo8vKGd2r"
      "qooA8yBcrwHgCqYR0kMkWci08t/R+W4ljDCanWTg9TJGwGNaNk3vYZ7VUdeKsYJGFNkfSzjXNrSX20s4/h6kB81/271ghG"
      "17l+rPTAAAAAElFTkSuQmCC");
  REQUIRE(globePng.size() == 726);
  CHECK(vicinae::favicon::isGooglePlaceholderPng(globePng));

  const QImage decoded = QImage::fromData(globePng, "PNG");
  REQUIRE_FALSE(decoded.isNull());
  CHECK(vicinae::favicon::isGooglePlaceholderImage(decoded));

  // Verify round-tripping through QImage PNG save/load (as FaviconService::store does) still matches.
  QByteArray reencoded;
  QBuffer buf(&reencoded);
  REQUIRE(buf.open(QIODevice::WriteOnly));
  REQUIRE(decoded.save(&buf, "PNG"));
  const QImage reloaded = QImage::fromData(reencoded, "PNG");
  REQUIRE_FALSE(reloaded.isNull());
  CHECK(vicinae::favicon::isGooglePlaceholderImage(reloaded));

  // Real 16x16 or larger icons and null images must not be treated as placeholders.
  QImage real16(16, 16, QImage::Format_ARGB32);
  real16.fill(QColor(0x25, 0x63, 0xEB));
  CHECK_FALSE(vicinae::favicon::isGooglePlaceholderImage(real16));
  CHECK_FALSE(vicinae::favicon::isGooglePlaceholderImage(QImage(32, 32, QImage::Format_ARGB32)));
  CHECK_FALSE(vicinae::favicon::isGooglePlaceholderImage(QImage{}));
  CHECK_FALSE(vicinae::favicon::isGooglePlaceholderPng("not-a-placeholder"));
}

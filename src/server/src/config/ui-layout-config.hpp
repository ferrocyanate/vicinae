#pragma once
#include <glaze/util/key_transformers.hpp>
#include <optional>
#include <string>

namespace config {

template <typename T> struct Partial;

struct BorderStyleConfig {
  int innerWidth = -1;
  int outerWidth = 1;
  float innerAlpha = -1.0F;
  float outerAlpha = -1.0F;
  std::string innerColor;
  std::string outerColor;

  int pillInnerWidth = 1;
  int pillOuterWidth = 1;
  float pillInnerAlpha = -1.0F;
  float pillOuterAlpha = -1.0F;
  std::string pillInnerColor;
  std::string pillOuterColor;

  int hudInnerWidth = 1;
  int hudOuterWidth = 1;
  float hudInnerAlpha = -1.0F;
  float hudOuterAlpha = -1.0F;
  std::string hudInnerColor;
  std::string hudOuterColor;
};

template <> struct Partial<BorderStyleConfig> {
  std::optional<int> innerWidth;
  std::optional<int> outerWidth;
  std::optional<float> innerAlpha;
  std::optional<float> outerAlpha;
  std::optional<std::string> innerColor;
  std::optional<std::string> outerColor;
  std::optional<int> pillInnerWidth;
  std::optional<int> pillOuterWidth;
  std::optional<float> pillInnerAlpha;
  std::optional<float> pillOuterAlpha;
  std::optional<std::string> pillInnerColor;
  std::optional<std::string> pillOuterColor;
  std::optional<int> hudInnerWidth;
  std::optional<int> hudOuterWidth;
  std::optional<float> hudInnerAlpha;
  std::optional<float> hudOuterAlpha;
  std::optional<std::string> hudInnerColor;
  std::optional<std::string> hudOuterColor;
};

struct SearchLeadingIconConfig {
  bool enabled = false;
  bool showOnSubpages = true;
  std::string name = "raycast";
  int size = 20;
  int offsetX = 0;
  int offsetY = 0;
  int spacing = 10;
  float opacity = 0.9F;
  std::string color;
};

template <> struct Partial<SearchLeadingIconConfig> {
  std::optional<bool> enabled;
  std::optional<bool> showOnSubpages;
  std::optional<std::string> name;
  std::optional<int> size;
  std::optional<int> offsetX;
  std::optional<int> offsetY;
  std::optional<int> spacing;
  std::optional<float> opacity;
  std::optional<std::string> color;
};

struct SearchBarLayoutConfig {
  int height = 60;
  int marginTop = 0;
  int marginBottom = 0;
  int marginLeft = 16;
  int marginRight = 16;
  int spacing = 12;
  int completerSpacing = 4;
  int backIconSize = 22;
  int accessorySpacing = 8;
  int accessoryMaxWidth = 220;
  int dividerVisible = -1;
  int dividerHeight = 1;
  float loadingBarHeight = 1.5F;
  int loadingBarGlowHeight = 8;
  float loadingBarGlowAlpha = 0.42F;
  int loadingBarDurationMs = 1250;
  float loadingBarBeamRatio = 0.36F;
  std::string loadingBarColor;
  float textSize = 0.0F;
  float textSizeScale = 1.2F;
  int textWeight = 400;
  float askAiTextSize = 0.0F;
  int askAiSpacing = -1;
  int askAiOffsetX = 0;
  int askAiOffsetY = 0;
  SearchLeadingIconConfig leadingIcon;
};

template <> struct Partial<SearchBarLayoutConfig> {
  std::optional<int> height;
  std::optional<int> marginTop;
  std::optional<int> marginBottom;
  std::optional<int> marginLeft;
  std::optional<int> marginRight;
  std::optional<int> spacing;
  std::optional<int> completerSpacing;
  std::optional<int> backIconSize;
  std::optional<int> accessorySpacing;
  std::optional<int> accessoryMaxWidth;
  std::optional<int> dividerVisible;
  std::optional<int> dividerHeight;
  std::optional<float> loadingBarHeight;
  std::optional<int> loadingBarGlowHeight;
  std::optional<float> loadingBarGlowAlpha;
  std::optional<int> loadingBarDurationMs;
  std::optional<float> loadingBarBeamRatio;
  std::optional<std::string> loadingBarColor;
  std::optional<float> textSize;
  std::optional<float> textSizeScale;
  std::optional<int> textWeight;
  std::optional<float> askAiTextSize;
  std::optional<int> askAiSpacing;
  std::optional<int> askAiOffsetX;
  std::optional<int> askAiOffsetY;
  std::optional<Partial<SearchLeadingIconConfig>> leadingIcon;
};

struct ListLayoutConfig {
  int marginTop = 0;
  int marginBottom = 0;
  int marginLeft = 0;
  int marginRight = 0;
  int viewportTopPadding = 4;
  int viewportBottomPadding = 4;

  int itemHeight = 38;
  int itemSpacing = 2;
  int rowInset = 8;
  int rowRadius = 10;
  int rowLeftPadding = 12;
  int rowRightPadding = 14;
  int rowTopPadding = 0;
  int rowBottomPadding = 0;
  int rowIconSpacing = 10;
  int rowTextSpacing = 6;
  int shortcutLeadingSpace = 8;

  int iconSize = 26;
  int activeDotSize = 4;
  int activeDotOffset = 1;
  std::string activeDotColor;

  int accessorySpacing = 6;
  int accessoryIconSize = 18;
  int accessoryInlineIconSize = 14;
  int accessoryInlineGap = 4;
  int accessoryHeight = 0;
  int accessoryRadius = 4;
  int accessoryPadX = 6;
  int accessoryPadY = 3;
  float accessoryFillAlpha = 0.20F;

  int aliasHeight = 20;
  int aliasMinWidth = 0;
  int aliasHorizontalPadding = 6;
  float aliasFontSize = 0.0F;
  float aliasFontDelta = -1.0F;
  int aliasFontWeight = 500;
  int aliasRadius = 4;
  int aliasBorderWidth = 1;
  float aliasSurfaceAlpha = 0.08F;
  float aliasBorderAlpha = 0.14F;
  int aliasSpaceIconSize = -1;
  int aliasOffsetX = 0;
  int aliasOffsetY = 0;
  int aliasContentOffsetX = 0;
  int aliasContentOffsetY = 0;
  int quickAccessSize = 20;
  int quickAccessRadius = 5;

  int sectionHeaderHeight = 26;
  int sectionLeftPadding = 16;
  int sectionRightPadding = 16;

  int calcHeight = 110;
  int calcArrowSize = 20;
};

template <> struct Partial<ListLayoutConfig> {
  std::optional<int> marginTop;
  std::optional<int> marginBottom;
  std::optional<int> marginLeft;
  std::optional<int> marginRight;
  std::optional<int> viewportTopPadding;
  std::optional<int> viewportBottomPadding;
  std::optional<int> itemHeight;
  std::optional<int> itemSpacing;
  std::optional<int> rowInset;
  std::optional<int> rowRadius;
  std::optional<int> rowLeftPadding;
  std::optional<int> rowRightPadding;
  std::optional<int> rowTopPadding;
  std::optional<int> rowBottomPadding;
  std::optional<int> rowIconSpacing;
  std::optional<int> rowTextSpacing;
  std::optional<int> shortcutLeadingSpace;
  std::optional<int> iconSize;
  std::optional<int> activeDotSize;
  std::optional<int> activeDotOffset;
  std::optional<std::string> activeDotColor;
  std::optional<int> accessorySpacing;
  std::optional<int> accessoryIconSize;
  std::optional<int> accessoryInlineIconSize;
  std::optional<int> accessoryInlineGap;
  std::optional<int> accessoryHeight;
  std::optional<int> accessoryRadius;
  std::optional<int> accessoryPadX;
  std::optional<int> accessoryPadY;
  std::optional<float> accessoryFillAlpha;
  std::optional<int> aliasHeight;
  std::optional<int> aliasMinWidth;
  std::optional<int> aliasHorizontalPadding;
  std::optional<float> aliasFontSize;
  std::optional<float> aliasFontDelta;
  std::optional<int> aliasFontWeight;
  std::optional<int> aliasRadius;
  std::optional<int> aliasBorderWidth;
  std::optional<float> aliasSurfaceAlpha;
  std::optional<float> aliasBorderAlpha;
  std::optional<int> aliasSpaceIconSize;
  std::optional<int> aliasOffsetX;
  std::optional<int> aliasOffsetY;
  std::optional<int> aliasContentOffsetX;
  std::optional<int> aliasContentOffsetY;
  std::optional<int> quickAccessSize;
  std::optional<int> quickAccessRadius;
  std::optional<int> sectionHeaderHeight;
  std::optional<int> sectionLeftPadding;
  std::optional<int> sectionRightPadding;
  std::optional<int> calcHeight;
  std::optional<int> calcArrowSize;
};

struct RowStateStyleConfig {
  std::string color;
  float opacity = -1.0F;
  int borderWidth = 0;
  std::string borderColor;
  float borderOpacity = -1.0F;
  std::string textColor;
  std::string subtitleColor;
  std::string accessoryTextColor;
};

template <> struct Partial<RowStateStyleConfig> {
  std::optional<std::string> color;
  std::optional<float> opacity;
  std::optional<int> borderWidth;
  std::optional<std::string> borderColor;
  std::optional<float> borderOpacity;
  std::optional<std::string> textColor;
  std::optional<std::string> subtitleColor;
  std::optional<std::string> accessoryTextColor;
};

struct TypographyConfig {
  float titleSize = 0.0F;
  float titleDelta = 0.0F;
  int titleWeight = 400;
  std::string titleColor;
  float subtitleSize = 0.0F;
  float subtitleDelta = 0.0F;
  int subtitleWeight = 400;
  std::string subtitleColor;
  float accessorySize = 0.0F;
  float accessoryDelta = 0.0F;
  int accessoryWeight = 400;
  float sectionSize = 0.0F;
  float sectionDelta = 0.0F;
  int sectionWeight = 600;
  std::string sectionColor;
};

template <> struct Partial<TypographyConfig> {
  std::optional<float> titleSize;
  std::optional<float> titleDelta;
  std::optional<int> titleWeight;
  std::optional<std::string> titleColor;
  std::optional<float> subtitleSize;
  std::optional<float> subtitleDelta;
  std::optional<int> subtitleWeight;
  std::optional<std::string> subtitleColor;
  std::optional<float> accessorySize;
  std::optional<float> accessoryDelta;
  std::optional<int> accessoryWeight;
  std::optional<float> sectionSize;
  std::optional<float> sectionDelta;
  std::optional<int> sectionWeight;
  std::optional<std::string> sectionColor;
};

struct KeycapsConfig {
  int height = 20;
  int statusBarHeight = 20;
  int minWidth = 20;
  int horizontalPadding = 6;
  int compactPadding = 5;
  int radius = 6;
  int spacing = 4;
  float fontSize = 0.0F;
  float fontDelta = -0.25F;
  int fontWeight = 500;
  int iconSize = 14;
  int statusBarIconSize = 14;
  float surfaceAlpha = -1.0F;
  float borderAlpha = -1.0F;
  int borderWidth = 1;
  int offsetX = 0;
  int offsetY = 0;
  int contentOffsetX = 0;
  int contentOffsetY = 0;

  int tabHeight = -1;
  int tabMinWidth = -1;
  int tabHorizontalPadding = -1;
  int tabRadius = -1;
  float tabFontSize = -1.0F;
  int tabFontWeight = -1;
  int tabBorderWidth = -1;
  int tabOffsetX = 0;
  int tabOffsetY = 0;
  int statusBarOffsetX = 0;
  int statusBarOffsetY = 0;
};

template <> struct Partial<KeycapsConfig> {
  std::optional<int> height;
  std::optional<int> statusBarHeight;
  std::optional<int> minWidth;
  std::optional<int> horizontalPadding;
  std::optional<int> compactPadding;
  std::optional<int> radius;
  std::optional<int> spacing;
  std::optional<float> fontSize;
  std::optional<float> fontDelta;
  std::optional<int> fontWeight;
  std::optional<int> iconSize;
  std::optional<int> statusBarIconSize;
  std::optional<float> surfaceAlpha;
  std::optional<float> borderAlpha;
  std::optional<int> borderWidth;
  std::optional<int> offsetX;
  std::optional<int> offsetY;
  std::optional<int> contentOffsetX;
  std::optional<int> contentOffsetY;
  std::optional<int> tabHeight;
  std::optional<int> tabMinWidth;
  std::optional<int> tabHorizontalPadding;
  std::optional<int> tabRadius;
  std::optional<float> tabFontSize;
  std::optional<int> tabFontWeight;
  std::optional<int> tabBorderWidth;
  std::optional<int> tabOffsetX;
  std::optional<int> tabOffsetY;
  std::optional<int> statusBarOffsetX;
  std::optional<int> statusBarOffsetY;
};

struct StatusBarLayoutConfig {
  int pillHeight = 34;
  int pillRadius = -1;
  int horizontalInset = 10;
  int bottomInset = 8;
  int contentBottomInset = 24;
  int pillGap = 8;
  int pillPaddingX = 12;
  int pillButtonHeight = 26;
  int pillButtonRadius = -1;
  int pillButtonInnerRadius = 6;
  int pillButtonInset = -1;
  int pillButtonPaddingX = 8;
  int pillButtonSpacing = 6;
  int pillButtonDividerSpacing = 4;
  int barHeight = 48;
  int menuButtonSize = 34;
  int menuIconSize = 18;
  int navIconSize = 18;
  int navIconSpacing = 8;
  int toastDotSize = 8;
  int toastSpacing = 10;
  float textSize = 0.0F;
  int textWeight = 400;
  int primaryTextWeight = 500;
  bool blurEnabled = true;
  int blurDownsample = 10;
  int backdropPad = 64;
  float backgroundOpacity = 0.72F;
  std::string tintColor;
  int morphDurationMs = 160;
  float toastGlowPeakAlpha = 0.22F;
  float toastGlowFadeStop = 0.70F;
  int toastGlowInset = 3;
};

template <> struct Partial<StatusBarLayoutConfig> {
  std::optional<int> pillHeight;
  std::optional<int> pillRadius;
  std::optional<int> horizontalInset;
  std::optional<int> bottomInset;
  std::optional<int> contentBottomInset;
  std::optional<int> pillGap;
  std::optional<int> pillPaddingX;
  std::optional<int> pillButtonHeight;
  std::optional<int> pillButtonRadius;
  std::optional<int> pillButtonInnerRadius;
  std::optional<int> pillButtonInset;
  std::optional<int> pillButtonPaddingX;
  std::optional<int> pillButtonSpacing;
  std::optional<int> pillButtonDividerSpacing;
  std::optional<int> barHeight;
  std::optional<int> menuButtonSize;
  std::optional<int> menuIconSize;
  std::optional<int> navIconSize;
  std::optional<int> navIconSpacing;
  std::optional<int> toastDotSize;
  std::optional<int> toastSpacing;
  std::optional<float> textSize;
  std::optional<int> textWeight;
  std::optional<int> primaryTextWeight;
  std::optional<bool> blurEnabled;
  std::optional<int> blurDownsample;
  std::optional<int> backdropPad;
  std::optional<float> backgroundOpacity;
  std::optional<std::string> tintColor;
  std::optional<int> morphDurationMs;
  std::optional<float> toastGlowPeakAlpha;
  std::optional<float> toastGlowFadeStop;
  std::optional<int> toastGlowInset;
};

struct PopupsLayoutConfig {
  int actionPanelWidth = 400;
  float actionPanelMaxHeightRatio = 0.55F;
  int actionPanelRadius = 14;
  int actionPanelGap = 6;
  int actionItemHeight = 32;
  int actionItemSpacing = 2;
  int actionItemRadius = 9;
  int actionItemInset = 6;
  int actionItemPaddingX = 16;
  int actionIconSize = 18;
  float actionTextSize = 0.0F;
  int actionFilterHeight = 36;
  int actionFilterIconSize = 14;

  int dropdownMinWidth = 200;
  int dropdownRadius = -1;
  int dropdownItemHeight = 30;
  int dropdownItemSpacing = 2;
  int dropdownItemRadius = 8;
  int dropdownIconSize = 16;
  int dropdownSectionHeight = 24;
  int dropdownFilterHeight = 28;

  bool blurEnabled = true;
  float backdropOpacity = 1.0F;
  float opacity = 0.85F;
  float frostedOpacity = 0.85F;
  int borderInnerWidth = 1;
  int borderOuterWidth = 1;
  float borderInnerAlpha = -1.0F;
  float borderOuterAlpha = -1.0F;
};

template <> struct Partial<PopupsLayoutConfig> {
  std::optional<int> actionPanelWidth;
  std::optional<float> actionPanelMaxHeightRatio;
  std::optional<int> actionPanelRadius;
  std::optional<int> actionPanelGap;
  std::optional<int> actionItemHeight;
  std::optional<int> actionItemSpacing;
  std::optional<int> actionItemRadius;
  std::optional<int> actionItemInset;
  std::optional<int> actionItemPaddingX;
  std::optional<int> actionIconSize;
  std::optional<float> actionTextSize;
  std::optional<int> actionFilterHeight;
  std::optional<int> actionFilterIconSize;
  std::optional<int> dropdownMinWidth;
  std::optional<int> dropdownRadius;
  std::optional<int> dropdownItemHeight;
  std::optional<int> dropdownItemSpacing;
  std::optional<int> dropdownItemRadius;
  std::optional<int> dropdownIconSize;
  std::optional<int> dropdownSectionHeight;
  std::optional<int> dropdownFilterHeight;
  std::optional<bool> blurEnabled;
  std::optional<float> backdropOpacity;
  std::optional<float> opacity;
  std::optional<float> frostedOpacity;
  std::optional<int> borderInnerWidth;
  std::optional<int> borderOuterWidth;
  std::optional<float> borderInnerAlpha;
  std::optional<float> borderOuterAlpha;
};

struct GridLayoutConfig {
  int itemRadius = 10;
  int spacing = 8;
  int horizontalPadding = 20;
  int selectionBorderWidth = 2;
  int hoverBorderWidth = 2;
};

template <> struct Partial<GridLayoutConfig> {
  std::optional<int> itemRadius;
  std::optional<int> spacing;
  std::optional<int> horizontalPadding;
  std::optional<int> selectionBorderWidth;
  std::optional<int> hoverBorderWidth;
};

struct ScrollbarLayoutConfig {
  int width = 6;
  int radius = 3;
  float opacity = 1.0F;
  std::string color;
};

template <> struct Partial<ScrollbarLayoutConfig> {
  std::optional<int> width;
  std::optional<int> radius;
  std::optional<float> opacity;
  std::optional<std::string> color;
};

struct CompactMorphAnimConfig {
  bool enabled = true;
  int durationMs = 230;
  std::string easing = "out_expo"; // out_expo, out_back, out_cubic
  float overshoot = 0.6F;
  std::string blurRegionSync = "live"; // live, snap
};

template <> struct Partial<CompactMorphAnimConfig> {
  std::optional<bool> enabled;
  std::optional<int> durationMs;
  std::optional<std::string> easing;
  std::optional<float> overshoot;
  std::optional<std::string> blurRegionSync;
};

struct OpenPopAnimConfig {
  bool enabled = true;
  int durationMs = 170;
  float startScale = 0.955F;
  float startOpacity = 0.88F;
  float overshoot = 1.1F;
  int offsetY = -8;
};

template <> struct Partial<OpenPopAnimConfig> {
  std::optional<bool> enabled;
  std::optional<int> durationMs;
  std::optional<float> startScale;
  std::optional<float> startOpacity;
  std::optional<float> overshoot;
  std::optional<int> offsetY;
};

struct ClosePopAnimConfig {
  bool enabled = true;
  int durationMs = 105;
  float endScale = 0.955F;
  float endOpacity = 0.72F;
  int offsetY = -8;
};

template <> struct Partial<ClosePopAnimConfig> {
  std::optional<bool> enabled;
  std::optional<int> durationMs;
  std::optional<float> endScale;
  std::optional<float> endOpacity;
  std::optional<int> offsetY;
};

struct BangPopAnimConfig {
  bool enabled = true;
  bool triggerOnAlias = true;
  bool triggerOnCompleter = true;
  bool triggerOnAiTab = true;
  bool triggerOnActivate = true;
  bool triggerOnBang = true;
  bool triggerOnLucky = true;
  float minScale = 0.962F;
  float rebounceScale = 1.028F;
  int minDurationMs = 65;
  int rebounceDurationMs = 210;
  float splashAlpha = 0.34F;
  float borderGlowAlpha = 0.88F;
  float shadowGlowAlpha = 0.85F;
  int outerSplashSpread = 44;
  int decayDurationMs = 380;
  bool autoIconColor = true;
  std::string fallbackColor;
  std::string splashOrigin = "center";
  float splashSpread = 1.15F;
};

template <> struct Partial<BangPopAnimConfig> {
  std::optional<bool> enabled;
  std::optional<bool> triggerOnAlias;
  std::optional<bool> triggerOnCompleter;
  std::optional<bool> triggerOnAiTab;
  std::optional<bool> triggerOnActivate;
  std::optional<bool> triggerOnBang;
  std::optional<bool> triggerOnLucky;
  std::optional<float> minScale;
  std::optional<float> rebounceScale;
  std::optional<int> minDurationMs;
  std::optional<int> rebounceDurationMs;
  std::optional<float> splashAlpha;
  std::optional<float> borderGlowAlpha;
  std::optional<float> shadowGlowAlpha;
  std::optional<int> outerSplashSpread;
  std::optional<int> decayDurationMs;
  std::optional<bool> autoIconColor;
  std::optional<std::string> fallbackColor;
  std::optional<std::string> splashOrigin;
  std::optional<float> splashSpread;
};

struct PageTransitionAnimConfig {
  bool enabled = true;
  int durationMs = 150;
  int slideDistance = 22;
};

template <> struct Partial<PageTransitionAnimConfig> {
  std::optional<bool> enabled;
  std::optional<int> durationMs;
  std::optional<int> slideDistance;
};

struct CompleterPopAnimConfig {
  bool enabled = true;
  int durationMs = 160;
  float startScale = 0.88F;
};

template <> struct Partial<CompleterPopAnimConfig> {
  std::optional<bool> enabled;
  std::optional<int> durationMs;
  std::optional<float> startScale;
};

struct QuickAccessPopAnimConfig {
  bool enabled = true;
  int durationMs = 110;
  float startScale = 0.78F;
};

template <> struct Partial<QuickAccessPopAnimConfig> {
  std::optional<bool> enabled;
  std::optional<int> durationMs;
  std::optional<float> startScale;
};

struct PopoverPopAnimConfig {
  bool enabled = true;
  int openDurationMs = 155;
  int closeDurationMs = 95;
  float startScale = 0.93F;
  float endScale = 0.94F;
  float startOpacity = 0.15F;
  float endOpacity = 0.0F;
  float overshoot = 1.15F;
};

template <> struct Partial<PopoverPopAnimConfig> {
  std::optional<bool> enabled;
  std::optional<int> openDurationMs;
  std::optional<int> closeDurationMs;
  std::optional<float> startScale;
  std::optional<float> endScale;
  std::optional<float> startOpacity;
  std::optional<float> endOpacity;
  std::optional<float> overshoot;
};

struct AnimationsConfig {
  bool enabled = true;
  float speedScale = 1.0F;
  CompactMorphAnimConfig compactMorph;
  OpenPopAnimConfig openPop;
  ClosePopAnimConfig closePop;
  BangPopAnimConfig bangPop;
  PageTransitionAnimConfig pageTransition;
  CompleterPopAnimConfig completerPop;
  QuickAccessPopAnimConfig quickAccessPop;
  PopoverPopAnimConfig popoverPop;
};

template <> struct Partial<AnimationsConfig> {
  std::optional<bool> enabled;
  std::optional<float> speedScale;
  std::optional<Partial<CompactMorphAnimConfig>> compactMorph;
  std::optional<Partial<OpenPopAnimConfig>> openPop;
  std::optional<Partial<ClosePopAnimConfig>> closePop;
  std::optional<Partial<BangPopAnimConfig>> bangPop;
  std::optional<Partial<PageTransitionAnimConfig>> pageTransition;
  std::optional<Partial<CompleterPopAnimConfig>> completerPop;
  std::optional<Partial<QuickAccessPopAnimConfig>> quickAccessPop;
  std::optional<Partial<PopoverPopAnimConfig>> popoverPop;
};

struct UiLayoutConfig {
  bool scrollFadeEnabled = true;
  bool overlaySearchBar = false;
  BorderStyleConfig border;
  SearchBarLayoutConfig searchBar;
  ListLayoutConfig list;
  RowStateStyleConfig selection;
  RowStateStyleConfig hover;
  TypographyConfig typography;
  KeycapsConfig keycaps;
  StatusBarLayoutConfig statusBar;
  PopupsLayoutConfig popups;
  GridLayoutConfig grid;
  ScrollbarLayoutConfig scrollbar;
  AnimationsConfig animations;
};

template <> struct Partial<UiLayoutConfig> {
  std::optional<bool> scrollFadeEnabled;
  std::optional<bool> overlaySearchBar;
  std::optional<Partial<BorderStyleConfig>> border;
  std::optional<Partial<SearchBarLayoutConfig>> searchBar;
  std::optional<Partial<ListLayoutConfig>> list;
  std::optional<Partial<RowStateStyleConfig>> selection;
  std::optional<Partial<RowStateStyleConfig>> hover;
  std::optional<Partial<TypographyConfig>> typography;
  std::optional<Partial<KeycapsConfig>> keycaps;
  std::optional<Partial<StatusBarLayoutConfig>> statusBar;
  std::optional<Partial<PopupsLayoutConfig>> popups;
  std::optional<Partial<GridLayoutConfig>> grid;
  std::optional<Partial<ScrollbarLayoutConfig>> scrollbar;
  std::optional<Partial<AnimationsConfig>> animations;
};

} // namespace config

#define VICINAE_UI_SNAKE_CASIFY(T)                                                                           \
  template <> struct glz::meta<T> : glz::snake_case {};                                                      \
  template <> struct glz::meta<config::Partial<T>> : glz::snake_case {};

VICINAE_UI_SNAKE_CASIFY(config::BorderStyleConfig);
VICINAE_UI_SNAKE_CASIFY(config::SearchLeadingIconConfig);
VICINAE_UI_SNAKE_CASIFY(config::SearchBarLayoutConfig);
VICINAE_UI_SNAKE_CASIFY(config::ListLayoutConfig);
VICINAE_UI_SNAKE_CASIFY(config::RowStateStyleConfig);
VICINAE_UI_SNAKE_CASIFY(config::TypographyConfig);
VICINAE_UI_SNAKE_CASIFY(config::KeycapsConfig);
VICINAE_UI_SNAKE_CASIFY(config::StatusBarLayoutConfig);
VICINAE_UI_SNAKE_CASIFY(config::PopupsLayoutConfig);
VICINAE_UI_SNAKE_CASIFY(config::GridLayoutConfig);
VICINAE_UI_SNAKE_CASIFY(config::ScrollbarLayoutConfig);
VICINAE_UI_SNAKE_CASIFY(config::CompactMorphAnimConfig);
VICINAE_UI_SNAKE_CASIFY(config::OpenPopAnimConfig);
VICINAE_UI_SNAKE_CASIFY(config::ClosePopAnimConfig);
VICINAE_UI_SNAKE_CASIFY(config::BangPopAnimConfig);
VICINAE_UI_SNAKE_CASIFY(config::PageTransitionAnimConfig);
VICINAE_UI_SNAKE_CASIFY(config::CompleterPopAnimConfig);
VICINAE_UI_SNAKE_CASIFY(config::QuickAccessPopAnimConfig);
VICINAE_UI_SNAKE_CASIFY(config::PopoverPopAnimConfig);
VICINAE_UI_SNAKE_CASIFY(config::AnimationsConfig);
VICINAE_UI_SNAKE_CASIFY(config::UiLayoutConfig);

#undef VICINAE_UI_SNAKE_CASIFY

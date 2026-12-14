#pragma once
#include "config/config.hpp"
#include "ui/image/image-url.hpp"
#include <QColor>
#include <QObject>
#include <QtQml/qqmlregistration.h>
#include <string>

class UiLayoutBridge : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("")

  Q_PROPERTY(QString windowStyle READ windowStyle NOTIFY changed)
  Q_PROPERTY(bool macOSStyle READ macOSStyle NOTIFY changed)
  Q_PROPERTY(bool scrollFadeEnabled READ scrollFadeEnabled NOTIFY changed)
  Q_PROPERTY(bool overlaySearchBar READ overlaySearchBar NOTIFY changed)

  // Borders (window, pills, HUD)
  Q_PROPERTY(int borderInnerWidth READ borderInnerWidth NOTIFY changed)
  Q_PROPERTY(int borderOuterWidth READ borderOuterWidth NOTIFY changed)
  Q_PROPERTY(qreal borderInnerAlpha READ borderInnerAlpha NOTIFY changed)
  Q_PROPERTY(qreal borderOuterAlpha READ borderOuterAlpha NOTIFY changed)
  Q_PROPERTY(bool hasBorderInnerColor READ hasBorderInnerColor NOTIFY changed)
  Q_PROPERTY(QColor borderInnerColor READ borderInnerColor NOTIFY changed)
  Q_PROPERTY(bool hasBorderOuterColor READ hasBorderOuterColor NOTIFY changed)
  Q_PROPERTY(QColor borderOuterColor READ borderOuterColor NOTIFY changed)

  Q_PROPERTY(int pillInnerWidth READ pillInnerWidth NOTIFY changed)
  Q_PROPERTY(int pillOuterWidth READ pillOuterWidth NOTIFY changed)
  Q_PROPERTY(qreal pillInnerAlpha READ pillInnerAlpha NOTIFY changed)
  Q_PROPERTY(qreal pillOuterAlpha READ pillOuterAlpha NOTIFY changed)
  Q_PROPERTY(bool hasPillInnerColor READ hasPillInnerColor NOTIFY changed)
  Q_PROPERTY(QColor pillInnerColor READ pillInnerColor NOTIFY changed)
  Q_PROPERTY(bool hasPillOuterColor READ hasPillOuterColor NOTIFY changed)
  Q_PROPERTY(QColor pillOuterColor READ pillOuterColor NOTIFY changed)

  Q_PROPERTY(int hudInnerWidth READ hudInnerWidth NOTIFY changed)
  Q_PROPERTY(int hudOuterWidth READ hudOuterWidth NOTIFY changed)
  Q_PROPERTY(qreal hudInnerAlpha READ hudInnerAlpha NOTIFY changed)
  Q_PROPERTY(qreal hudOuterAlpha READ hudOuterAlpha NOTIFY changed)
  Q_PROPERTY(bool hasHudInnerColor READ hasHudInnerColor NOTIFY changed)
  Q_PROPERTY(QColor hudInnerColor READ hudInnerColor NOTIFY changed)
  Q_PROPERTY(bool hasHudOuterColor READ hasHudOuterColor NOTIFY changed)
  Q_PROPERTY(QColor hudOuterColor READ hudOuterColor NOTIFY changed)

  // SearchBar
  Q_PROPERTY(int searchBarHeight READ searchBarHeight NOTIFY changed)
  Q_PROPERTY(int searchBarMarginTop READ searchBarMarginTop NOTIFY changed)
  Q_PROPERTY(int searchBarMarginBottom READ searchBarMarginBottom NOTIFY changed)
  Q_PROPERTY(int searchBarMarginLeft READ searchBarMarginLeft NOTIFY changed)
  Q_PROPERTY(int searchBarMarginRight READ searchBarMarginRight NOTIFY changed)
  Q_PROPERTY(int searchBarSpacing READ searchBarSpacing NOTIFY changed)
  Q_PROPERTY(int searchBarCompleterSpacing READ searchBarCompleterSpacing NOTIFY changed)
  Q_PROPERTY(int searchBarBackIconSize READ searchBarBackIconSize NOTIFY changed)
  Q_PROPERTY(int searchBarAccessorySpacing READ searchBarAccessorySpacing NOTIFY changed)
  Q_PROPERTY(int searchBarAccessoryMaxWidth READ searchBarAccessoryMaxWidth NOTIFY changed)
  Q_PROPERTY(int searchBarDividerVisible READ searchBarDividerVisible NOTIFY changed)
  Q_PROPERTY(int searchBarDividerHeight READ searchBarDividerHeight NOTIFY changed)
  Q_PROPERTY(qreal searchBarLoadingBarHeight READ searchBarLoadingBarHeight NOTIFY changed)
  Q_PROPERTY(int searchBarLoadingBarGlowHeight READ searchBarLoadingBarGlowHeight NOTIFY changed)
  Q_PROPERTY(qreal searchBarLoadingBarGlowAlpha READ searchBarLoadingBarGlowAlpha NOTIFY changed)
  Q_PROPERTY(int searchBarLoadingBarDurationMs READ searchBarLoadingBarDurationMs NOTIFY changed)
  Q_PROPERTY(qreal searchBarLoadingBarBeamRatio READ searchBarLoadingBarBeamRatio NOTIFY changed)
  Q_PROPERTY(bool hasSearchBarLoadingBarColor READ hasSearchBarLoadingBarColor NOTIFY changed)
  Q_PROPERTY(QColor searchBarLoadingBarColor READ searchBarLoadingBarColor NOTIFY changed)
  Q_PROPERTY(qreal searchBarTextSize READ searchBarTextSize NOTIFY changed)
  Q_PROPERTY(qreal searchBarTextSizeScale READ searchBarTextSizeScale NOTIFY changed)
  Q_PROPERTY(int searchBarTextWeight READ searchBarTextWeight NOTIFY changed)
  Q_PROPERTY(qreal searchBarAskAiTextSize READ searchBarAskAiTextSize NOTIFY changed)
  Q_PROPERTY(int searchBarAskAiSpacing READ searchBarAskAiSpacing NOTIFY changed)
  Q_PROPERTY(int searchBarAskAiOffsetX READ searchBarAskAiOffsetX NOTIFY changed)
  Q_PROPERTY(int searchBarAskAiOffsetY READ searchBarAskAiOffsetY NOTIFY changed)

  Q_PROPERTY(bool searchLeadingIconEnabled READ searchLeadingIconEnabled NOTIFY changed)
  Q_PROPERTY(bool searchLeadingIconOnSubpages READ searchLeadingIconOnSubpages NOTIFY changed)
  Q_PROPERTY(QString searchLeadingIconName READ searchLeadingIconName NOTIFY changed)
  Q_PROPERTY(ImageUrl searchLeadingIcon READ searchLeadingIcon NOTIFY changed)
  Q_PROPERTY(bool searchLeadingIconKeepOriginalColor READ searchLeadingIconKeepOriginalColor NOTIFY changed)
  Q_PROPERTY(int searchLeadingIconSize READ searchLeadingIconSize NOTIFY changed)
  Q_PROPERTY(int searchLeadingIconOffsetX READ searchLeadingIconOffsetX NOTIFY changed)
  Q_PROPERTY(int searchLeadingIconOffsetY READ searchLeadingIconOffsetY NOTIFY changed)
  Q_PROPERTY(int searchLeadingIconSpacing READ searchLeadingIconSpacing NOTIFY changed)
  Q_PROPERTY(qreal searchLeadingIconOpacity READ searchLeadingIconOpacity NOTIFY changed)
  Q_PROPERTY(bool hasSearchLeadingIconColor READ hasSearchLeadingIconColor NOTIFY changed)
  Q_PROPERTY(QColor searchLeadingIconColor READ searchLeadingIconColor NOTIFY changed)

  // List & Item geometry
  Q_PROPERTY(int listMarginTop READ listMarginTop NOTIFY changed)
  Q_PROPERTY(int listMarginBottom READ listMarginBottom NOTIFY changed)
  Q_PROPERTY(int listMarginLeft READ listMarginLeft NOTIFY changed)
  Q_PROPERTY(int listMarginRight READ listMarginRight NOTIFY changed)
  Q_PROPERTY(int listViewportTopPadding READ listViewportTopPadding NOTIFY changed)
  Q_PROPERTY(int listViewportBottomPadding READ listViewportBottomPadding NOTIFY changed)
  Q_PROPERTY(int listItemHeight READ listItemHeight NOTIFY changed)
  Q_PROPERTY(int listItemSpacing READ listItemSpacing NOTIFY changed)
  Q_PROPERTY(int listRowInset READ listRowInset NOTIFY changed)
  Q_PROPERTY(int listRowRadius READ listRowRadius NOTIFY changed)
  Q_PROPERTY(int listRowLeftPadding READ listRowLeftPadding NOTIFY changed)
  Q_PROPERTY(int listRowRightPadding READ listRowRightPadding NOTIFY changed)
  Q_PROPERTY(int listRowTopPadding READ listRowTopPadding NOTIFY changed)
  Q_PROPERTY(int listRowBottomPadding READ listRowBottomPadding NOTIFY changed)
  Q_PROPERTY(int listRowIconSpacing READ listRowIconSpacing NOTIFY changed)
  Q_PROPERTY(int listRowTextSpacing READ listRowTextSpacing NOTIFY changed)
  Q_PROPERTY(int listShortcutLeadingSpace READ listShortcutLeadingSpace NOTIFY changed)

  Q_PROPERTY(int listIconSize READ listIconSize NOTIFY changed)
  Q_PROPERTY(int listActiveDotSize READ listActiveDotSize NOTIFY changed)
  Q_PROPERTY(int listActiveDotOffset READ listActiveDotOffset NOTIFY changed)
  Q_PROPERTY(bool hasListActiveDotColor READ hasListActiveDotColor NOTIFY changed)
  Q_PROPERTY(QColor listActiveDotColor READ listActiveDotColor NOTIFY changed)

  Q_PROPERTY(int accessorySpacing READ accessorySpacing NOTIFY changed)
  Q_PROPERTY(int accessoryIconSize READ accessoryIconSize NOTIFY changed)
  Q_PROPERTY(int accessoryInlineIconSize READ accessoryInlineIconSize NOTIFY changed)
  Q_PROPERTY(int accessoryInlineGap READ accessoryInlineGap NOTIFY changed)
  Q_PROPERTY(int accessoryHeight READ accessoryHeight NOTIFY changed)
  Q_PROPERTY(int accessoryRadius READ accessoryRadius NOTIFY changed)
  Q_PROPERTY(int accessoryPadX READ accessoryPadX NOTIFY changed)
  Q_PROPERTY(int accessoryPadY READ accessoryPadY NOTIFY changed)
  Q_PROPERTY(qreal accessoryFillAlpha READ accessoryFillAlpha NOTIFY changed)

  Q_PROPERTY(int aliasHeight READ aliasHeight NOTIFY changed)
  Q_PROPERTY(int aliasMinWidth READ aliasMinWidth NOTIFY changed)
  Q_PROPERTY(int aliasHorizontalPadding READ aliasHorizontalPadding NOTIFY changed)
  Q_PROPERTY(qreal aliasFontSize READ aliasFontSize NOTIFY changed)
  Q_PROPERTY(qreal aliasFontDelta READ aliasFontDelta NOTIFY changed)
  Q_PROPERTY(int aliasFontWeight READ aliasFontWeight NOTIFY changed)
  Q_PROPERTY(int aliasRadius READ aliasRadius NOTIFY changed)
  Q_PROPERTY(int aliasBorderWidth READ aliasBorderWidth NOTIFY changed)
  Q_PROPERTY(qreal aliasSurfaceAlpha READ aliasSurfaceAlpha NOTIFY changed)
  Q_PROPERTY(qreal aliasBorderAlpha READ aliasBorderAlpha NOTIFY changed)
  Q_PROPERTY(int aliasSpaceIconSize READ aliasSpaceIconSize NOTIFY changed)
  Q_PROPERTY(int aliasOffsetX READ aliasOffsetX NOTIFY changed)
  Q_PROPERTY(int aliasOffsetY READ aliasOffsetY NOTIFY changed)
  Q_PROPERTY(int aliasContentOffsetX READ aliasContentOffsetX NOTIFY changed)
  Q_PROPERTY(int aliasContentOffsetY READ aliasContentOffsetY NOTIFY changed)
  Q_PROPERTY(int quickAccessSize READ quickAccessSize NOTIFY changed)
  Q_PROPERTY(int quickAccessRadius READ quickAccessRadius NOTIFY changed)

  Q_PROPERTY(int sectionHeaderHeight READ sectionHeaderHeight NOTIFY changed)
  Q_PROPERTY(int sectionLeftPadding READ sectionLeftPadding NOTIFY changed)
  Q_PROPERTY(int sectionRightPadding READ sectionRightPadding NOTIFY changed)
  Q_PROPERTY(int calcHeight READ calcHeight NOTIFY changed)
  Q_PROPERTY(int calcArrowSize READ calcArrowSize NOTIFY changed)

  // Selection & Hover styling
  Q_PROPERTY(bool hasSelectionColor READ hasSelectionColor NOTIFY changed)
  Q_PROPERTY(QColor selectionColor READ selectionColor NOTIFY changed)
  Q_PROPERTY(qreal selectionOpacity READ selectionOpacity NOTIFY changed)
  Q_PROPERTY(int selectionBorderWidth READ selectionBorderWidth NOTIFY changed)
  Q_PROPERTY(bool hasSelectionBorderColor READ hasSelectionBorderColor NOTIFY changed)
  Q_PROPERTY(QColor selectionBorderColor READ selectionBorderColor NOTIFY changed)
  Q_PROPERTY(qreal selectionBorderOpacity READ selectionBorderOpacity NOTIFY changed)
  Q_PROPERTY(bool hasSelectionTextColor READ hasSelectionTextColor NOTIFY changed)
  Q_PROPERTY(QColor selectionTextColor READ selectionTextColor NOTIFY changed)
  Q_PROPERTY(bool hasSelectionSubtitleColor READ hasSelectionSubtitleColor NOTIFY changed)
  Q_PROPERTY(QColor selectionSubtitleColor READ selectionSubtitleColor NOTIFY changed)
  Q_PROPERTY(bool hasSelectionAccessoryTextColor READ hasSelectionAccessoryTextColor NOTIFY changed)
  Q_PROPERTY(QColor selectionAccessoryTextColor READ selectionAccessoryTextColor NOTIFY changed)

  Q_PROPERTY(bool hasHoverColor READ hasHoverColor NOTIFY changed)
  Q_PROPERTY(QColor hoverColor READ hoverColor NOTIFY changed)
  Q_PROPERTY(qreal hoverOpacity READ hoverOpacity NOTIFY changed)
  Q_PROPERTY(int hoverBorderWidth READ hoverBorderWidth NOTIFY changed)
  Q_PROPERTY(bool hasHoverBorderColor READ hasHoverBorderColor NOTIFY changed)
  Q_PROPERTY(QColor hoverBorderColor READ hoverBorderColor NOTIFY changed)
  Q_PROPERTY(qreal hoverBorderOpacity READ hoverBorderOpacity NOTIFY changed)
  Q_PROPERTY(bool hasHoverTextColor READ hasHoverTextColor NOTIFY changed)
  Q_PROPERTY(QColor hoverTextColor READ hoverTextColor NOTIFY changed)
  Q_PROPERTY(bool hasHoverSubtitleColor READ hasHoverSubtitleColor NOTIFY changed)
  Q_PROPERTY(QColor hoverSubtitleColor READ hoverSubtitleColor NOTIFY changed)

  // Typography
  Q_PROPERTY(qreal titleFontSize READ titleFontSize NOTIFY changed)
  Q_PROPERTY(qreal titleFontDelta READ titleFontDelta NOTIFY changed)
  Q_PROPERTY(int titleFontWeight READ titleFontWeight NOTIFY changed)
  Q_PROPERTY(bool hasTitleColor READ hasTitleColor NOTIFY changed)
  Q_PROPERTY(QColor titleColor READ titleColor NOTIFY changed)

  Q_PROPERTY(qreal subtitleFontSize READ subtitleFontSize NOTIFY changed)
  Q_PROPERTY(qreal subtitleFontDelta READ subtitleFontDelta NOTIFY changed)
  Q_PROPERTY(int subtitleFontWeight READ subtitleFontWeight NOTIFY changed)
  Q_PROPERTY(bool hasSubtitleColor READ hasSubtitleColor NOTIFY changed)
  Q_PROPERTY(QColor subtitleColor READ subtitleColor NOTIFY changed)

  Q_PROPERTY(qreal accessoryFontSize READ accessoryFontSize NOTIFY changed)
  Q_PROPERTY(qreal accessoryFontDelta READ accessoryFontDelta NOTIFY changed)
  Q_PROPERTY(int accessoryFontWeight READ accessoryFontWeight NOTIFY changed)

  Q_PROPERTY(qreal sectionFontSize READ sectionFontSize NOTIFY changed)
  Q_PROPERTY(qreal sectionFontDelta READ sectionFontDelta NOTIFY changed)
  Q_PROPERTY(int sectionFontWeight READ sectionFontWeight NOTIFY changed)
  Q_PROPERTY(bool hasSectionColor READ hasSectionColor NOTIFY changed)
  Q_PROPERTY(QColor sectionColor READ sectionColor NOTIFY changed)

  // Keycaps & Enter icon
  Q_PROPERTY(int keycapHeight READ keycapHeight NOTIFY changed)
  Q_PROPERTY(int statusBarKeycapHeight READ statusBarKeycapHeight NOTIFY changed)
  Q_PROPERTY(int keycapMinWidth READ keycapMinWidth NOTIFY changed)
  Q_PROPERTY(int keycapHorizontalPadding READ keycapHorizontalPadding NOTIFY changed)
  Q_PROPERTY(int keycapCompactPadding READ keycapCompactPadding NOTIFY changed)
  Q_PROPERTY(int keycapRadius READ keycapRadius NOTIFY changed)
  Q_PROPERTY(int keycapSpacing READ keycapSpacing NOTIFY changed)
  Q_PROPERTY(qreal keycapFontSize READ keycapFontSize NOTIFY changed)
  Q_PROPERTY(qreal keycapFontDelta READ keycapFontDelta NOTIFY changed)
  Q_PROPERTY(int keycapFontWeight READ keycapFontWeight NOTIFY changed)
  Q_PROPERTY(int keycapIconSize READ keycapIconSize NOTIFY changed)
  Q_PROPERTY(int statusBarKeycapIconSize READ statusBarKeycapIconSize NOTIFY changed)
  Q_PROPERTY(qreal keycapSurfaceAlpha READ keycapSurfaceAlpha NOTIFY changed)
  Q_PROPERTY(qreal keycapBorderAlpha READ keycapBorderAlpha NOTIFY changed)
  Q_PROPERTY(int keycapBorderWidth READ keycapBorderWidth NOTIFY changed)
  Q_PROPERTY(int keycapOffsetX READ keycapOffsetX NOTIFY changed)
  Q_PROPERTY(int keycapOffsetY READ keycapOffsetY NOTIFY changed)
  Q_PROPERTY(int keycapContentOffsetX READ keycapContentOffsetX NOTIFY changed)
  Q_PROPERTY(int keycapContentOffsetY READ keycapContentOffsetY NOTIFY changed)
  Q_PROPERTY(int tabKeycapHeight READ tabKeycapHeight NOTIFY changed)
  Q_PROPERTY(int tabKeycapMinWidth READ tabKeycapMinWidth NOTIFY changed)
  Q_PROPERTY(int tabKeycapHorizontalPadding READ tabKeycapHorizontalPadding NOTIFY changed)
  Q_PROPERTY(int tabKeycapRadius READ tabKeycapRadius NOTIFY changed)
  Q_PROPERTY(qreal tabKeycapFontSize READ tabKeycapFontSize NOTIFY changed)
  Q_PROPERTY(int tabKeycapFontWeight READ tabKeycapFontWeight NOTIFY changed)
  Q_PROPERTY(int tabKeycapBorderWidth READ tabKeycapBorderWidth NOTIFY changed)
  Q_PROPERTY(int tabKeycapOffsetX READ tabKeycapOffsetX NOTIFY changed)
  Q_PROPERTY(int tabKeycapOffsetY READ tabKeycapOffsetY NOTIFY changed)
  Q_PROPERTY(int statusBarKeycapOffsetX READ statusBarKeycapOffsetX NOTIFY changed)
  Q_PROPERTY(int statusBarKeycapOffsetY READ statusBarKeycapOffsetY NOTIFY changed)

  // StatusBar pills
  Q_PROPERTY(int statusBarPillHeight READ statusBarPillHeight NOTIFY changed)
  Q_PROPERTY(int statusBarPillRadius READ statusBarPillRadius NOTIFY changed)
  Q_PROPERTY(int statusBarHorizontalInset READ statusBarHorizontalInset NOTIFY changed)
  Q_PROPERTY(int statusBarBottomInset READ statusBarBottomInset NOTIFY changed)
  Q_PROPERTY(int statusBarContentBottomInset READ statusBarContentBottomInset NOTIFY changed)
  Q_PROPERTY(int statusBarPillGap READ statusBarPillGap NOTIFY changed)
  Q_PROPERTY(int statusBarPillPaddingX READ statusBarPillPaddingX NOTIFY changed)
  Q_PROPERTY(int statusBarPillButtonHeight READ statusBarPillButtonHeight NOTIFY changed)
  Q_PROPERTY(int statusBarPillButtonRadius READ statusBarPillButtonRadius NOTIFY changed)
  Q_PROPERTY(int statusBarPillButtonInnerRadius READ statusBarPillButtonInnerRadius NOTIFY changed)
  Q_PROPERTY(int statusBarPillButtonInset READ statusBarPillButtonInset NOTIFY changed)
  Q_PROPERTY(int statusBarPillButtonPaddingX READ statusBarPillButtonPaddingX NOTIFY changed)
  Q_PROPERTY(int statusBarPillButtonSpacing READ statusBarPillButtonSpacing NOTIFY changed)
  Q_PROPERTY(int statusBarPillButtonDividerSpacing READ statusBarPillButtonDividerSpacing NOTIFY changed)
  Q_PROPERTY(int statusBarHeight READ statusBarHeight NOTIFY changed)
  Q_PROPERTY(int statusBarMenuButtonSize READ statusBarMenuButtonSize NOTIFY changed)
  Q_PROPERTY(int statusBarMenuIconSize READ statusBarMenuIconSize NOTIFY changed)
  Q_PROPERTY(int statusBarNavIconSize READ statusBarNavIconSize NOTIFY changed)
  Q_PROPERTY(int statusBarNavIconSpacing READ statusBarNavIconSpacing NOTIFY changed)
  Q_PROPERTY(int statusBarToastDotSize READ statusBarToastDotSize NOTIFY changed)
  Q_PROPERTY(int statusBarToastSpacing READ statusBarToastSpacing NOTIFY changed)
  Q_PROPERTY(qreal statusBarTextSize READ statusBarTextSize NOTIFY changed)
  Q_PROPERTY(int statusBarTextWeight READ statusBarTextWeight NOTIFY changed)
  Q_PROPERTY(int statusBarPrimaryTextWeight READ statusBarPrimaryTextWeight NOTIFY changed)
  Q_PROPERTY(bool statusBarBlurEnabled READ statusBarBlurEnabled NOTIFY changed)
  Q_PROPERTY(int statusBarBlurDownsample READ statusBarBlurDownsample NOTIFY changed)
  Q_PROPERTY(int statusBarBackdropPad READ statusBarBackdropPad NOTIFY changed)
  Q_PROPERTY(qreal statusBarBackgroundOpacity READ statusBarBackgroundOpacity NOTIFY changed)
  Q_PROPERTY(bool hasStatusBarTintColor READ hasStatusBarTintColor NOTIFY changed)
  Q_PROPERTY(QColor statusBarTintColor READ statusBarTintColor NOTIFY changed)
  Q_PROPERTY(int statusBarMorphDurationMs READ statusBarMorphDurationMs NOTIFY changed)
  Q_PROPERTY(qreal toastGlowPeakAlpha READ toastGlowPeakAlpha NOTIFY changed)
  Q_PROPERTY(qreal toastGlowFadeStop READ toastGlowFadeStop NOTIFY changed)
  Q_PROPERTY(int toastGlowInset READ toastGlowInset NOTIFY changed)

  // Popups & Dropdowns
  Q_PROPERTY(int actionPanelWidth READ actionPanelWidth NOTIFY changed)
  Q_PROPERTY(qreal actionPanelMaxHeightRatio READ actionPanelMaxHeightRatio NOTIFY changed)
  Q_PROPERTY(int actionPanelRadius READ actionPanelRadius NOTIFY changed)
  Q_PROPERTY(int actionPanelGap READ actionPanelGap NOTIFY changed)
  Q_PROPERTY(int actionItemHeight READ actionItemHeight NOTIFY changed)
  Q_PROPERTY(int actionItemSpacing READ actionItemSpacing NOTIFY changed)
  Q_PROPERTY(int actionItemRadius READ actionItemRadius NOTIFY changed)
  Q_PROPERTY(int actionItemInset READ actionItemInset NOTIFY changed)
  Q_PROPERTY(int actionItemPaddingX READ actionItemPaddingX NOTIFY changed)
  Q_PROPERTY(int actionIconSize READ actionIconSize NOTIFY changed)
  Q_PROPERTY(qreal actionTextSize READ actionTextSize NOTIFY changed)
  Q_PROPERTY(int actionFilterHeight READ actionFilterHeight NOTIFY changed)
  Q_PROPERTY(int actionFilterIconSize READ actionFilterIconSize NOTIFY changed)

  Q_PROPERTY(int dropdownMinWidth READ dropdownMinWidth NOTIFY changed)
  Q_PROPERTY(int dropdownRadius READ dropdownRadius NOTIFY changed)
  Q_PROPERTY(int dropdownItemHeight READ dropdownItemHeight NOTIFY changed)
  Q_PROPERTY(int dropdownItemSpacing READ dropdownItemSpacing NOTIFY changed)
  Q_PROPERTY(int dropdownItemRadius READ dropdownItemRadius NOTIFY changed)
  Q_PROPERTY(int dropdownIconSize READ dropdownIconSize NOTIFY changed)
  Q_PROPERTY(int dropdownSectionHeight READ dropdownSectionHeight NOTIFY changed)
  Q_PROPERTY(int dropdownFilterHeight READ dropdownFilterHeight NOTIFY changed)

  Q_PROPERTY(bool popupBlurEnabled READ popupBlurEnabled NOTIFY changed)
  Q_PROPERTY(qreal popupBackdropOpacity READ popupBackdropOpacity NOTIFY changed)
  Q_PROPERTY(qreal popupOpacity READ popupOpacity NOTIFY changed)
  Q_PROPERTY(qreal popupFrostedOpacity READ popupFrostedOpacity NOTIFY changed)
  Q_PROPERTY(int popupBorderInnerWidth READ popupBorderInnerWidth NOTIFY changed)
  Q_PROPERTY(int popupBorderOuterWidth READ popupBorderOuterWidth NOTIFY changed)
  Q_PROPERTY(qreal popupBorderInnerAlpha READ popupBorderInnerAlpha NOTIFY changed)
  Q_PROPERTY(qreal popupBorderOuterAlpha READ popupBorderOuterAlpha NOTIFY changed)

  // Grid & Scrollbar
  Q_PROPERTY(int gridItemRadius READ gridItemRadius NOTIFY changed)
  Q_PROPERTY(int gridSpacing READ gridSpacing NOTIFY changed)
  Q_PROPERTY(int gridHorizontalPadding READ gridHorizontalPadding NOTIFY changed)
  Q_PROPERTY(int gridSelectionBorderWidth READ gridSelectionBorderWidth NOTIFY changed)
  Q_PROPERTY(int gridHoverBorderWidth READ gridHoverBorderWidth NOTIFY changed)

  Q_PROPERTY(int scrollbarWidth READ scrollbarWidth NOTIFY changed)
  Q_PROPERTY(int scrollbarRadius READ scrollbarRadius NOTIFY changed)
  Q_PROPERTY(qreal scrollbarOpacity READ scrollbarOpacity NOTIFY changed)
  Q_PROPERTY(bool hasScrollbarColor READ hasScrollbarColor NOTIFY changed)
  Q_PROPERTY(QColor scrollbarColor READ scrollbarColor NOTIFY changed)

  // Animations (Raycast v2 compact morph, Arc bang pop, Zen open/page motion)
  Q_PROPERTY(bool animationsEnabled READ animationsEnabled NOTIFY changed)
  Q_PROPERTY(qreal animSpeedScale READ animSpeedScale NOTIFY changed)

  Q_PROPERTY(bool compactMorphEnabled READ compactMorphEnabled NOTIFY changed)
  Q_PROPERTY(int compactMorphDurationMs READ compactMorphDurationMs NOTIFY changed)
  Q_PROPERTY(QString compactMorphEasing READ compactMorphEasing NOTIFY changed)
  Q_PROPERTY(qreal compactMorphOvershoot READ compactMorphOvershoot NOTIFY changed)
  Q_PROPERTY(bool compactMorphBlurSyncLive READ compactMorphBlurSyncLive NOTIFY changed)

  Q_PROPERTY(bool openPopEnabled READ openPopEnabled NOTIFY changed)
  Q_PROPERTY(int openPopDurationMs READ openPopDurationMs NOTIFY changed)
  Q_PROPERTY(qreal openPopStartScale READ openPopStartScale NOTIFY changed)
  Q_PROPERTY(qreal openPopStartOpacity READ openPopStartOpacity NOTIFY changed)
  Q_PROPERTY(qreal openPopOvershoot READ openPopOvershoot NOTIFY changed)
  Q_PROPERTY(int openPopOffsetY READ openPopOffsetY NOTIFY changed)

  Q_PROPERTY(bool closePopEnabled READ closePopEnabled NOTIFY changed)
  Q_PROPERTY(int closePopDurationMs READ closePopDurationMs NOTIFY changed)
  Q_PROPERTY(qreal closePopEndScale READ closePopEndScale NOTIFY changed)
  Q_PROPERTY(qreal closePopEndOpacity READ closePopEndOpacity NOTIFY changed)
  Q_PROPERTY(int closePopOffsetY READ closePopOffsetY NOTIFY changed)

  Q_PROPERTY(bool bangPopEnabled READ bangPopEnabled NOTIFY changed)
  Q_PROPERTY(bool bangPopTriggerOnAlias READ bangPopTriggerOnAlias NOTIFY changed)
  Q_PROPERTY(bool bangPopTriggerOnCompleter READ bangPopTriggerOnCompleter NOTIFY changed)
  Q_PROPERTY(bool bangPopTriggerOnAiTab READ bangPopTriggerOnAiTab NOTIFY changed)
  Q_PROPERTY(bool bangPopTriggerOnActivate READ bangPopTriggerOnActivate NOTIFY changed)
  Q_PROPERTY(bool bangPopTriggerOnBang READ bangPopTriggerOnBang NOTIFY changed)
  Q_PROPERTY(bool bangPopTriggerOnLucky READ bangPopTriggerOnLucky NOTIFY changed)
  Q_PROPERTY(qreal bangPopMinScale READ bangPopMinScale NOTIFY changed)
  Q_PROPERTY(qreal bangPopRebounceScale READ bangPopRebounceScale NOTIFY changed)
  Q_PROPERTY(int bangPopMinDurationMs READ bangPopMinDurationMs NOTIFY changed)
  Q_PROPERTY(int bangPopRebounceDurationMs READ bangPopRebounceDurationMs NOTIFY changed)
  Q_PROPERTY(qreal bangPopSplashAlpha READ bangPopSplashAlpha NOTIFY changed)
  Q_PROPERTY(qreal bangPopBorderGlowAlpha READ bangPopBorderGlowAlpha NOTIFY changed)
  Q_PROPERTY(qreal bangPopShadowGlowAlpha READ bangPopShadowGlowAlpha NOTIFY changed)
  Q_PROPERTY(int bangPopOuterSplashSpread READ bangPopOuterSplashSpread NOTIFY changed)
  Q_PROPERTY(int bangPopDecayDurationMs READ bangPopDecayDurationMs NOTIFY changed)
  Q_PROPERTY(bool bangPopAutoIconColor READ bangPopAutoIconColor NOTIFY changed)
  Q_PROPERTY(bool hasBangPopFallbackColor READ hasBangPopFallbackColor NOTIFY changed)
  Q_PROPERTY(QColor bangPopFallbackColor READ bangPopFallbackColor NOTIFY changed)
  Q_PROPERTY(QString bangPopSplashOrigin READ bangPopSplashOrigin NOTIFY changed)
  Q_PROPERTY(qreal bangPopSplashSpread READ bangPopSplashSpread NOTIFY changed)

  Q_PROPERTY(bool pageTransitionEnabled READ pageTransitionEnabled NOTIFY changed)
  Q_PROPERTY(int pageTransitionDurationMs READ pageTransitionDurationMs NOTIFY changed)
  Q_PROPERTY(int pageTransitionSlideDistance READ pageTransitionSlideDistance NOTIFY changed)

  Q_PROPERTY(bool completerPopEnabled READ completerPopEnabled NOTIFY changed)
  Q_PROPERTY(int completerPopDurationMs READ completerPopDurationMs NOTIFY changed)
  Q_PROPERTY(qreal completerPopStartScale READ completerPopStartScale NOTIFY changed)

  Q_PROPERTY(bool quickAccessPopEnabled READ quickAccessPopEnabled NOTIFY changed)
  Q_PROPERTY(int quickAccessPopDurationMs READ quickAccessPopDurationMs NOTIFY changed)
  Q_PROPERTY(qreal quickAccessPopStartScale READ quickAccessPopStartScale NOTIFY changed)

  Q_PROPERTY(bool popoverPopEnabled READ popoverPopEnabled NOTIFY changed)
  Q_PROPERTY(int popoverPopOpenDurationMs READ popoverPopOpenDurationMs NOTIFY changed)
  Q_PROPERTY(int popoverPopCloseDurationMs READ popoverPopCloseDurationMs NOTIFY changed)
  Q_PROPERTY(qreal popoverPopStartScale READ popoverPopStartScale NOTIFY changed)
  Q_PROPERTY(qreal popoverPopEndScale READ popoverPopEndScale NOTIFY changed)
  Q_PROPERTY(qreal popoverPopStartOpacity READ popoverPopStartOpacity NOTIFY changed)
  Q_PROPERTY(qreal popoverPopEndOpacity READ popoverPopEndOpacity NOTIFY changed)
  Q_PROPERTY(qreal popoverPopOvershoot READ popoverPopOvershoot NOTIFY changed)

signals:
  void changed();

public:
  explicit UiLayoutBridge(bool opaqueSurfaces = false, QObject *parent = nullptr);

  QString windowStyle() const;
  bool macOSStyle() const;
  bool scrollFadeEnabled() const;
  bool overlaySearchBar() const;

  int borderInnerWidth() const;
  int borderOuterWidth() const;
  qreal borderInnerAlpha() const;
  qreal borderOuterAlpha() const;
  bool hasBorderInnerColor() const;
  QColor borderInnerColor() const;
  bool hasBorderOuterColor() const;
  QColor borderOuterColor() const;

  int pillInnerWidth() const;
  int pillOuterWidth() const;
  qreal pillInnerAlpha() const;
  qreal pillOuterAlpha() const;
  bool hasPillInnerColor() const;
  QColor pillInnerColor() const;
  bool hasPillOuterColor() const;
  QColor pillOuterColor() const;

  int hudInnerWidth() const;
  int hudOuterWidth() const;
  qreal hudInnerAlpha() const;
  qreal hudOuterAlpha() const;
  bool hasHudInnerColor() const;
  QColor hudInnerColor() const;
  bool hasHudOuterColor() const;
  QColor hudOuterColor() const;

  int searchBarHeight() const;
  int searchBarMarginTop() const;
  int searchBarMarginBottom() const;
  int searchBarMarginLeft() const;
  int searchBarMarginRight() const;
  int searchBarSpacing() const;
  int searchBarCompleterSpacing() const;
  int searchBarBackIconSize() const;
  int searchBarAccessorySpacing() const;
  int searchBarAccessoryMaxWidth() const;
  int searchBarDividerVisible() const;
  int searchBarDividerHeight() const;
  qreal searchBarLoadingBarHeight() const;
  int searchBarLoadingBarGlowHeight() const;
  qreal searchBarLoadingBarGlowAlpha() const;
  int searchBarLoadingBarDurationMs() const;
  qreal searchBarLoadingBarBeamRatio() const;
  bool hasSearchBarLoadingBarColor() const;
  QColor searchBarLoadingBarColor() const;
  qreal searchBarTextSize() const;
  qreal searchBarTextSizeScale() const;
  int searchBarTextWeight() const;
  qreal searchBarAskAiTextSize() const;
  int searchBarAskAiSpacing() const;
  int searchBarAskAiOffsetX() const;
  int searchBarAskAiOffsetY() const;

  bool searchLeadingIconEnabled() const;
  bool searchLeadingIconOnSubpages() const;
  QString searchLeadingIconName() const;
  ImageUrl searchLeadingIcon() const;
  bool searchLeadingIconKeepOriginalColor() const;
  int searchLeadingIconSize() const;
  int searchLeadingIconOffsetX() const;
  int searchLeadingIconOffsetY() const;
  int searchLeadingIconSpacing() const;
  qreal searchLeadingIconOpacity() const;
  bool hasSearchLeadingIconColor() const;
  QColor searchLeadingIconColor() const;

  int listMarginTop() const;
  int listMarginBottom() const;
  int listMarginLeft() const;
  int listMarginRight() const;
  int listViewportTopPadding() const;
  int listViewportBottomPadding() const;
  int listItemHeight() const;
  int listItemSpacing() const;
  int listRowInset() const;
  int listRowRadius() const;
  int listRowLeftPadding() const;
  int listRowRightPadding() const;
  int listRowTopPadding() const;
  int listRowBottomPadding() const;
  int listRowIconSpacing() const;
  int listRowTextSpacing() const;
  int listShortcutLeadingSpace() const;

  int listIconSize() const;
  int listActiveDotSize() const;
  int listActiveDotOffset() const;
  bool hasListActiveDotColor() const;
  QColor listActiveDotColor() const;

  int accessorySpacing() const;
  int accessoryIconSize() const;
  int accessoryInlineIconSize() const;
  int accessoryInlineGap() const;
  int accessoryHeight() const;
  int accessoryRadius() const;
  int accessoryPadX() const;
  int accessoryPadY() const;
  qreal accessoryFillAlpha() const;

  int aliasHeight() const;
  int aliasMinWidth() const;
  int aliasHorizontalPadding() const;
  qreal aliasFontSize() const;
  qreal aliasFontDelta() const;
  int aliasFontWeight() const;
  int aliasRadius() const;
  int aliasBorderWidth() const;
  qreal aliasSurfaceAlpha() const;
  qreal aliasBorderAlpha() const;
  int aliasSpaceIconSize() const;
  int aliasOffsetX() const;
  int aliasOffsetY() const;
  int aliasContentOffsetX() const;
  int aliasContentOffsetY() const;
  int quickAccessSize() const;
  int quickAccessRadius() const;

  int sectionHeaderHeight() const;
  int sectionLeftPadding() const;
  int sectionRightPadding() const;
  int calcHeight() const;
  int calcArrowSize() const;

  bool hasSelectionColor() const;
  QColor selectionColor() const;
  qreal selectionOpacity() const;
  int selectionBorderWidth() const;
  bool hasSelectionBorderColor() const;
  QColor selectionBorderColor() const;
  qreal selectionBorderOpacity() const;
  bool hasSelectionTextColor() const;
  QColor selectionTextColor() const;
  bool hasSelectionSubtitleColor() const;
  QColor selectionSubtitleColor() const;
  bool hasSelectionAccessoryTextColor() const;
  QColor selectionAccessoryTextColor() const;

  bool hasHoverColor() const;
  QColor hoverColor() const;
  qreal hoverOpacity() const;
  int hoverBorderWidth() const;
  bool hasHoverBorderColor() const;
  QColor hoverBorderColor() const;
  qreal hoverBorderOpacity() const;
  bool hasHoverTextColor() const;
  QColor hoverTextColor() const;
  bool hasHoverSubtitleColor() const;
  QColor hoverSubtitleColor() const;

  qreal titleFontSize() const;
  qreal titleFontDelta() const;
  int titleFontWeight() const;
  bool hasTitleColor() const;
  QColor titleColor() const;

  qreal subtitleFontSize() const;
  qreal subtitleFontDelta() const;
  int subtitleFontWeight() const;
  bool hasSubtitleColor() const;
  QColor subtitleColor() const;

  qreal accessoryFontSize() const;
  qreal accessoryFontDelta() const;
  int accessoryFontWeight() const;

  qreal sectionFontSize() const;
  qreal sectionFontDelta() const;
  int sectionFontWeight() const;
  bool hasSectionColor() const;
  QColor sectionColor() const;

  int keycapHeight() const;
  int statusBarKeycapHeight() const;
  int keycapMinWidth() const;
  int keycapHorizontalPadding() const;
  int keycapCompactPadding() const;
  int keycapRadius() const;
  int keycapSpacing() const;
  qreal keycapFontSize() const;
  qreal keycapFontDelta() const;
  int keycapFontWeight() const;
  int keycapIconSize() const;
  int statusBarKeycapIconSize() const;
  qreal keycapSurfaceAlpha() const;
  qreal keycapBorderAlpha() const;
  int keycapBorderWidth() const;
  int keycapOffsetX() const;
  int keycapOffsetY() const;
  int keycapContentOffsetX() const;
  int keycapContentOffsetY() const;
  int tabKeycapHeight() const;
  int tabKeycapMinWidth() const;
  int tabKeycapHorizontalPadding() const;
  int tabKeycapRadius() const;
  qreal tabKeycapFontSize() const;
  int tabKeycapFontWeight() const;
  int tabKeycapBorderWidth() const;
  int tabKeycapOffsetX() const;
  int tabKeycapOffsetY() const;
  int statusBarKeycapOffsetX() const;
  int statusBarKeycapOffsetY() const;

  int statusBarPillHeight() const;
  int statusBarPillRadius() const;
  int statusBarHorizontalInset() const;
  int statusBarBottomInset() const;
  int statusBarContentBottomInset() const;
  int statusBarPillGap() const;
  int statusBarPillPaddingX() const;
  int statusBarPillButtonHeight() const;
  int statusBarPillButtonRadius() const;
  int statusBarPillButtonInnerRadius() const;
  int statusBarPillButtonInset() const;
  int statusBarPillButtonPaddingX() const;
  int statusBarPillButtonSpacing() const;
  int statusBarPillButtonDividerSpacing() const;
  int statusBarHeight() const;
  int statusBarMenuButtonSize() const;
  int statusBarMenuIconSize() const;
  int statusBarNavIconSize() const;
  int statusBarNavIconSpacing() const;
  int statusBarToastDotSize() const;
  int statusBarToastSpacing() const;
  qreal statusBarTextSize() const;
  int statusBarTextWeight() const;
  int statusBarPrimaryTextWeight() const;
  bool statusBarBlurEnabled() const;
  int statusBarBlurDownsample() const;
  int statusBarBackdropPad() const;
  qreal statusBarBackgroundOpacity() const;
  bool hasStatusBarTintColor() const;
  QColor statusBarTintColor() const;
  int statusBarMorphDurationMs() const;
  qreal toastGlowPeakAlpha() const;
  qreal toastGlowFadeStop() const;
  int toastGlowInset() const;

  int actionPanelWidth() const;
  qreal actionPanelMaxHeightRatio() const;
  int actionPanelRadius() const;
  int actionPanelGap() const;
  int actionItemHeight() const;
  int actionItemSpacing() const;
  int actionItemRadius() const;
  int actionItemInset() const;
  int actionItemPaddingX() const;
  int actionIconSize() const;
  qreal actionTextSize() const;
  int actionFilterHeight() const;
  int actionFilterIconSize() const;

  int dropdownMinWidth() const;
  int dropdownRadius() const;
  int dropdownItemHeight() const;
  int dropdownItemSpacing() const;
  int dropdownItemRadius() const;
  int dropdownIconSize() const;
  int dropdownSectionHeight() const;
  int dropdownFilterHeight() const;

  bool popupBlurEnabled() const;
  qreal popupBackdropOpacity() const;
  qreal popupOpacity() const;
  qreal popupFrostedOpacity() const;
  int popupBorderInnerWidth() const;
  int popupBorderOuterWidth() const;
  qreal popupBorderInnerAlpha() const;
  qreal popupBorderOuterAlpha() const;

  int gridItemRadius() const;
  int gridSpacing() const;
  int gridHorizontalPadding() const;
  int gridSelectionBorderWidth() const;
  int gridHoverBorderWidth() const;

  int scrollbarWidth() const;
  int scrollbarRadius() const;
  qreal scrollbarOpacity() const;
  bool hasScrollbarColor() const;
  QColor scrollbarColor() const;

  bool animationsEnabled() const;
  qreal animSpeedScale() const;

  bool compactMorphEnabled() const;
  int compactMorphDurationMs() const;
  QString compactMorphEasing() const;
  qreal compactMorphOvershoot() const;
  bool compactMorphBlurSyncLive() const;

  bool openPopEnabled() const;
  int openPopDurationMs() const;
  qreal openPopStartScale() const;
  qreal openPopStartOpacity() const;
  qreal openPopOvershoot() const;
  int openPopOffsetY() const;

  bool closePopEnabled() const;
  int closePopDurationMs() const;
  qreal closePopEndScale() const;
  qreal closePopEndOpacity() const;
  int closePopOffsetY() const;

  bool bangPopEnabled() const;
  bool bangPopTriggerOnAlias() const;
  bool bangPopTriggerOnCompleter() const;
  bool bangPopTriggerOnAiTab() const;
  bool bangPopTriggerOnActivate() const;
  bool bangPopTriggerOnBang() const;
  bool bangPopTriggerOnLucky() const;
  qreal bangPopMinScale() const;
  qreal bangPopRebounceScale() const;
  int bangPopMinDurationMs() const;
  int bangPopRebounceDurationMs() const;
  qreal bangPopSplashAlpha() const;
  qreal bangPopBorderGlowAlpha() const;
  qreal bangPopShadowGlowAlpha() const;
  int bangPopOuterSplashSpread() const;
  int bangPopDecayDurationMs() const;
  bool bangPopAutoIconColor() const;
  bool hasBangPopFallbackColor() const;
  QColor bangPopFallbackColor() const;
  QString bangPopSplashOrigin() const;
  qreal bangPopSplashSpread() const;

  bool pageTransitionEnabled() const;
  int pageTransitionDurationMs() const;
  int pageTransitionSlideDistance() const;

  bool completerPopEnabled() const;
  int completerPopDurationMs() const;
  qreal completerPopStartScale() const;

  bool quickAccessPopEnabled() const;
  int quickAccessPopDurationMs() const;
  qreal quickAccessPopStartScale() const;

  bool popoverPopEnabled() const;
  int popoverPopOpenDurationMs() const;
  int popoverPopCloseDurationMs() const;
  qreal popoverPopStartScale() const;
  qreal popoverPopEndScale() const;
  qreal popoverPopStartOpacity() const;
  qreal popoverPopEndOpacity() const;
  qreal popoverPopOvershoot() const;

private:
  int scaledDurationMs(bool featureEnabled, int rawMs) const;
  static const config::WindowConfig &winCfg();
  static const config::UiLayoutConfig &uiCfg();
  static bool parseColor(const std::string &hex, QColor *out = nullptr);
  static QColor resolveColor(const std::string &hex);
  static int clampWeight(int weight);

  const bool m_opaqueSurfaces;
};

pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

LauncherAppearance {
    readonly property int effectiveInnerBorderWidth: Config.ui.borderInnerWidth >= 0 ? Config.ui.borderInnerWidth : 1

    searchBarHeight: Config.ui.searchBarHeight
    searchDividerVisible: Config.ui.searchBarDividerVisible >= 0 ? (Config.ui.searchBarDividerVisible > 0) : false
    overlaySearchBar: Config.ui.overlaySearchBar
    outerBorderWidth: (Theme.mainWindowOuterBorder.a > 0 || Config.ui.hasBorderOuterColor) ? Config.ui.borderOuterWidth : 0
    contentInset: effectiveInnerBorderWidth + outerBorderWidth
    floatingStatusBar: true
    contentBottomInset: Config.ui.statusBarContentBottomInset

    rowInset: Config.ui.listRowInset
    rowRadius: Config.ui.listRowRadius
    rowLeftPadding: Config.ui.listRowLeftPadding
    rowRightPadding: Config.ui.listRowRightPadding
    rowTextSpacing: Config.ui.listRowTextSpacing
    sectionHeaderHeight: Config.ui.sectionHeaderHeight

    selectedText: Config.ui.hasSelectionTextColor ? Config.ui.selectionTextColor : (Config.blurEnabled ? Theme.foreground : Theme.listItemSelectionFg)
    selectedSecondaryText: Config.ui.hasSelectionSubtitleColor ? Config.ui.selectionSubtitleColor : (Config.blurEnabled ? Theme.textMuted : Theme.listItemSecondarySelectionFg)
    hoveredText: Config.ui.hasHoverTextColor ? Config.ui.hoverTextColor : (Config.blurEnabled ? Theme.foreground : Theme.listItemHoverFg)
    hoveredSecondaryText: Config.ui.hasHoverSubtitleColor ? Config.ui.hoverSubtitleColor : (Config.blurEnabled ? Theme.textMuted : Theme.listItemSecondaryHoverFg)

    delegateBackdrop: "transparent"

    selectionFill: Config.withAlpha(
        Config.ui.hasSelectionColor ? Config.ui.selectionColor : (Config.blurEnabled ? Theme.foreground : Theme.listItemSelectionBg),
        Config.ui.selectionOpacity >= 0 ? Config.ui.selectionOpacity : (Config.blurEnabled ? (Theme.isDark ? 0.13 : 0.10) : Config.surfaceOpacity))
    hoverFill: Config.withAlpha(
        Config.ui.hasHoverColor ? Config.ui.hoverColor : (Config.blurEnabled ? Theme.foreground : Theme.listItemHoverBg),
        Config.ui.hoverOpacity >= 0 ? Config.ui.hoverOpacity : (Config.blurEnabled ? (Theme.isDark ? 0.065 : 0.05) : Config.surfaceOpacity * 0.55))

    gridSelectionBorderWidth: Config.ui.gridSelectionBorderWidth
    gridHoverBorderWidth: Config.ui.gridHoverBorderWidth
}

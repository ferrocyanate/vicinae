pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

QtObject {
    property bool active: true
    property color windowBackground: Config.withAlpha(Theme.background, Config.windowOpacity)
    property Component dividerComponent: null
    property int searchBarHeight: Config.ui.searchBarHeight
    property bool searchDividerVisible: Config.ui.searchBarDividerVisible >= 0 ? (Config.ui.searchBarDividerVisible > 0) : true
    property bool overlaySearchBar: Config.ui.overlaySearchBar
    property int innerBorderWidth: Config.ui.borderInnerWidth >= 0 ? Config.ui.borderInnerWidth : Config.borderWidth
    property int outerBorderWidth: (Theme.mainWindowOuterBorder.a > 0 || Config.ui.hasBorderOuterColor) ? Config.ui.borderOuterWidth : 0
    property int contentInset: innerBorderWidth + outerBorderWidth
    property bool floatingStatusBar: Config.floatingStatusBar
    property int contentBottomInset: 0

    property int rowInset: Config.ui.listRowInset
    property int rowRadius: Config.ui.listRowRadius
    property int rowLeftPadding: Config.ui.listRowLeftPadding
    property int rowRightPadding: Config.ui.listRowRightPadding
    property int rowTextSpacing: Config.ui.listRowTextSpacing
    property int sectionHeaderHeight: Config.ui.sectionHeaderHeight
    property color selectedText: Config.ui.hasSelectionTextColor ? Config.ui.selectionTextColor : Theme.listItemSelectionFg
    property color selectedSecondaryText: Config.ui.hasSelectionSubtitleColor ? Config.ui.selectionSubtitleColor : Theme.listItemSecondarySelectionFg
    property color hoveredText: Config.ui.hasHoverTextColor ? Config.ui.hoverTextColor : Theme.listItemHoverFg
    property color hoveredSecondaryText: Config.ui.hasHoverSubtitleColor ? Config.ui.hoverSubtitleColor : Theme.listItemSecondaryHoverFg
    property color gridSelectionOutline: Theme.gridItemSelectionOutline
    property color gridHoverOutline: Theme.gridItemHoverOutline
    property int gridSelectionBorderWidth: Config.ui.gridSelectionBorderWidth
    property int gridHoverBorderWidth: Config.ui.gridHoverBorderWidth
    property color gridFill: Config.withAlpha(Theme.gridItemBackground, Config.surfaceOpacity)
    property color gridSelectionFill: gridFill
    property color gridHoverFill: gridFill
    property Component gridContentEffect: null
    property color delegateBackdrop: Config.withAlpha(Theme.background, Config.windowOpacity)
    property color selectionFill: Config.withAlpha(
        Config.ui.hasSelectionColor ? Config.ui.selectionColor : Theme.listItemSelectionBg,
        Config.ui.selectionOpacity >= 0 ? Config.ui.selectionOpacity : Config.surfaceOpacity)
    property color hoverFill: Config.withAlpha(
        Config.ui.hasHoverColor ? Config.ui.hoverColor : Theme.listItemHoverBg,
        Config.ui.hoverOpacity >= 0 ? Config.ui.hoverOpacity : Config.surfaceOpacity)
}

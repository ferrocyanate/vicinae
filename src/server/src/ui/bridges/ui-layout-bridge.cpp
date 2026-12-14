#include "ui/bridges/ui-layout-bridge.hpp"
#include "service-registry.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace {

int positiveOr(int val, int fallback) { return val > 0 ? val : fallback; }

} // namespace

UiLayoutBridge::UiLayoutBridge(bool opaqueSurfaces, QObject *parent)
    : QObject(parent), m_opaqueSurfaces(opaqueSurfaces) {}

const config::WindowConfig &UiLayoutBridge::winCfg() {
  return ServiceRegistry::instance()->config()->value().launcherWindow;
}

const config::UiLayoutConfig &UiLayoutBridge::uiCfg() { return winCfg().layout; }

bool UiLayoutBridge::parseColor(const std::string &raw, QColor *out) {
  if (raw.empty()) return false;
  const QString s = QString::fromStdString(raw).trimmed();
  if (s.isEmpty() || s.compare(QLatin1String("original"), Qt::CaseInsensitive) == 0 ||
      s.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0) {
    return false;
  }
  const QColor c = QColor::fromString(s);
  if (!c.isValid()) return false;
  if (out) *out = c;
  return true;
}

QColor UiLayoutBridge::resolveColor(const std::string &raw) {
  QColor c;
  parseColor(raw, &c);
  return c;
}

int UiLayoutBridge::clampWeight(int weight) { return std::clamp(weight, 100, 900); }

QString UiLayoutBridge::windowStyle() const { return QString::fromStdString(winCfg().style); }
bool UiLayoutBridge::macOSStyle() const {
  return QString::fromStdString(winCfg().style).trimmed().compare(QLatin1String("standard"),
                                                                  Qt::CaseInsensitive) != 0;
}
bool UiLayoutBridge::scrollFadeEnabled() const { return uiCfg().scrollFadeEnabled; }
bool UiLayoutBridge::overlaySearchBar() const { return uiCfg().overlaySearchBar; }

int UiLayoutBridge::borderInnerWidth() const { return uiCfg().border.innerWidth; }
int UiLayoutBridge::borderOuterWidth() const { return std::max(0, uiCfg().border.outerWidth); }
qreal UiLayoutBridge::borderInnerAlpha() const { return uiCfg().border.innerAlpha; }
qreal UiLayoutBridge::borderOuterAlpha() const { return uiCfg().border.outerAlpha; }
bool UiLayoutBridge::hasBorderInnerColor() const { return parseColor(uiCfg().border.innerColor); }
QColor UiLayoutBridge::borderInnerColor() const { return resolveColor(uiCfg().border.innerColor); }
bool UiLayoutBridge::hasBorderOuterColor() const { return parseColor(uiCfg().border.outerColor); }
QColor UiLayoutBridge::borderOuterColor() const { return resolveColor(uiCfg().border.outerColor); }

int UiLayoutBridge::pillInnerWidth() const { return std::max(0, uiCfg().border.pillInnerWidth); }
int UiLayoutBridge::pillOuterWidth() const { return std::max(0, uiCfg().border.pillOuterWidth); }
qreal UiLayoutBridge::pillInnerAlpha() const { return uiCfg().border.pillInnerAlpha; }
qreal UiLayoutBridge::pillOuterAlpha() const { return uiCfg().border.pillOuterAlpha; }
bool UiLayoutBridge::hasPillInnerColor() const { return parseColor(uiCfg().border.pillInnerColor); }
QColor UiLayoutBridge::pillInnerColor() const { return resolveColor(uiCfg().border.pillInnerColor); }
bool UiLayoutBridge::hasPillOuterColor() const { return parseColor(uiCfg().border.pillOuterColor); }
QColor UiLayoutBridge::pillOuterColor() const { return resolveColor(uiCfg().border.pillOuterColor); }

int UiLayoutBridge::hudInnerWidth() const { return std::max(0, uiCfg().border.hudInnerWidth); }
int UiLayoutBridge::hudOuterWidth() const { return std::max(0, uiCfg().border.hudOuterWidth); }
qreal UiLayoutBridge::hudInnerAlpha() const { return uiCfg().border.hudInnerAlpha; }
qreal UiLayoutBridge::hudOuterAlpha() const { return uiCfg().border.hudOuterAlpha; }
bool UiLayoutBridge::hasHudInnerColor() const { return parseColor(uiCfg().border.hudInnerColor); }
QColor UiLayoutBridge::hudInnerColor() const { return resolveColor(uiCfg().border.hudInnerColor); }
bool UiLayoutBridge::hasHudOuterColor() const { return parseColor(uiCfg().border.hudOuterColor); }
QColor UiLayoutBridge::hudOuterColor() const { return resolveColor(uiCfg().border.hudOuterColor); }

int UiLayoutBridge::searchBarHeight() const { return std::max(28, uiCfg().searchBar.height); }
int UiLayoutBridge::searchBarMarginTop() const { return uiCfg().searchBar.marginTop; }
int UiLayoutBridge::searchBarMarginBottom() const { return uiCfg().searchBar.marginBottom; }
int UiLayoutBridge::searchBarMarginLeft() const { return uiCfg().searchBar.marginLeft; }
int UiLayoutBridge::searchBarMarginRight() const { return uiCfg().searchBar.marginRight; }
int UiLayoutBridge::searchBarSpacing() const { return std::max(0, uiCfg().searchBar.spacing); }
int UiLayoutBridge::searchBarCompleterSpacing() const {
  return std::max(0, uiCfg().searchBar.completerSpacing);
}
int UiLayoutBridge::searchBarBackIconSize() const { return positiveOr(uiCfg().searchBar.backIconSize, 22); }
int UiLayoutBridge::searchBarAccessorySpacing() const {
  return std::max(0, uiCfg().searchBar.accessorySpacing);
}
int UiLayoutBridge::searchBarAccessoryMaxWidth() const {
  return positiveOr(uiCfg().searchBar.accessoryMaxWidth, 220);
}
int UiLayoutBridge::searchBarDividerVisible() const { return uiCfg().searchBar.dividerVisible; }
int UiLayoutBridge::searchBarDividerHeight() const { return std::max(0, uiCfg().searchBar.dividerHeight); }
qreal UiLayoutBridge::searchBarLoadingBarHeight() const {
  return std::clamp<qreal>(uiCfg().searchBar.loadingBarHeight, 1.0, 4.0);
}
int UiLayoutBridge::searchBarLoadingBarGlowHeight() const {
  return std::clamp(uiCfg().searchBar.loadingBarGlowHeight, 1, 24);
}
qreal UiLayoutBridge::searchBarLoadingBarGlowAlpha() const {
  return std::clamp<qreal>(uiCfg().searchBar.loadingBarGlowAlpha, 0.0, 1.0);
}
int UiLayoutBridge::searchBarLoadingBarDurationMs() const {
  return std::clamp(uiCfg().searchBar.loadingBarDurationMs, 300, 4000);
}
qreal UiLayoutBridge::searchBarLoadingBarBeamRatio() const {
  return std::clamp<qreal>(uiCfg().searchBar.loadingBarBeamRatio, 0.12, 0.80);
}
bool UiLayoutBridge::hasSearchBarLoadingBarColor() const {
  return parseColor(uiCfg().searchBar.loadingBarColor);
}
QColor UiLayoutBridge::searchBarLoadingBarColor() const {
  return resolveColor(uiCfg().searchBar.loadingBarColor);
}
qreal UiLayoutBridge::searchBarTextSize() const { return std::max(0.0F, uiCfg().searchBar.textSize); }
qreal UiLayoutBridge::searchBarTextSizeScale() const {
  return uiCfg().searchBar.textSizeScale > 0.0F ? uiCfg().searchBar.textSizeScale : 1.2;
}
int UiLayoutBridge::searchBarTextWeight() const { return clampWeight(uiCfg().searchBar.textWeight); }
qreal UiLayoutBridge::searchBarAskAiTextSize() const {
  return std::max(0.0F, uiCfg().searchBar.askAiTextSize);
}
int UiLayoutBridge::searchBarAskAiSpacing() const {
  return uiCfg().searchBar.askAiSpacing >= 0 ? uiCfg().searchBar.askAiSpacing : searchBarAccessorySpacing();
}
int UiLayoutBridge::searchBarAskAiOffsetX() const { return uiCfg().searchBar.askAiOffsetX; }
int UiLayoutBridge::searchBarAskAiOffsetY() const { return uiCfg().searchBar.askAiOffsetY; }

bool UiLayoutBridge::searchLeadingIconEnabled() const { return uiCfg().searchBar.leadingIcon.enabled; }
bool UiLayoutBridge::searchLeadingIconOnSubpages() const {
  return uiCfg().searchBar.leadingIcon.showOnSubpages;
}
QString UiLayoutBridge::searchLeadingIconName() const {
  return QString::fromStdString(uiCfg().searchBar.leadingIcon.name).trimmed();
}

ImageUrl UiLayoutBridge::searchLeadingIcon() const {
  QString raw = QString::fromStdString(uiCfg().searchBar.leadingIcon.name).trimmed();
  if (raw.isEmpty()) return ImageUrl(ImageURL::builtin(BuiltinIcon::Raycast));

  if (raw.startsWith(QStringLiteral("file://"))) raw = QUrl(raw).toLocalFile();
  if (raw.startsWith(QStringLiteral("~/"))) raw = QDir::homePath() + raw.mid(1);
  if (raw.startsWith(u'/') || QFileInfo::exists(raw)) {
    return ImageUrl(ImageURL::local(raw));
  }

  ImageURL url = ImageURL::builtinByName(raw);
  if (url.type() == ImageURLType::Invalid) { url = ImageURL::builtin(BuiltinIcon::MagnifyingGlass); }
  return ImageUrl(url);
}

bool UiLayoutBridge::searchLeadingIconKeepOriginalColor() const {
  const QString s = QString::fromStdString(uiCfg().searchBar.leadingIcon.color).trimmed();
  return s.compare(QLatin1String("original"), Qt::CaseInsensitive) == 0 ||
         s.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0;
}

int UiLayoutBridge::searchLeadingIconSize() const {
  return positiveOr(uiCfg().searchBar.leadingIcon.size, 20);
}
int UiLayoutBridge::searchLeadingIconOffsetX() const { return uiCfg().searchBar.leadingIcon.offsetX; }
int UiLayoutBridge::searchLeadingIconOffsetY() const { return uiCfg().searchBar.leadingIcon.offsetY; }
int UiLayoutBridge::searchLeadingIconSpacing() const {
  return std::max(0, uiCfg().searchBar.leadingIcon.spacing);
}
qreal UiLayoutBridge::searchLeadingIconOpacity() const {
  return std::clamp<qreal>(uiCfg().searchBar.leadingIcon.opacity, 0.0, 1.0);
}
bool UiLayoutBridge::hasSearchLeadingIconColor() const {
  return parseColor(uiCfg().searchBar.leadingIcon.color);
}
QColor UiLayoutBridge::searchLeadingIconColor() const {
  return resolveColor(uiCfg().searchBar.leadingIcon.color);
}

int UiLayoutBridge::listMarginTop() const { return uiCfg().list.marginTop; }
int UiLayoutBridge::listMarginBottom() const { return uiCfg().list.marginBottom; }
int UiLayoutBridge::listMarginLeft() const { return uiCfg().list.marginLeft; }
int UiLayoutBridge::listMarginRight() const { return uiCfg().list.marginRight; }
int UiLayoutBridge::listViewportTopPadding() const { return std::max(0, uiCfg().list.viewportTopPadding); }
int UiLayoutBridge::listViewportBottomPadding() const {
  return std::max(0, uiCfg().list.viewportBottomPadding);
}
int UiLayoutBridge::listItemHeight() const { return positiveOr(uiCfg().list.itemHeight, 38); }
int UiLayoutBridge::listItemSpacing() const { return std::max(0, uiCfg().list.itemSpacing); }
int UiLayoutBridge::listRowInset() const { return std::max(0, uiCfg().list.rowInset); }
int UiLayoutBridge::listRowRadius() const { return std::max(0, uiCfg().list.rowRadius); }
int UiLayoutBridge::listRowLeftPadding() const { return std::max(0, uiCfg().list.rowLeftPadding); }
int UiLayoutBridge::listRowRightPadding() const { return std::max(0, uiCfg().list.rowRightPadding); }
int UiLayoutBridge::listRowTopPadding() const { return std::max(0, uiCfg().list.rowTopPadding); }
int UiLayoutBridge::listRowBottomPadding() const { return std::max(0, uiCfg().list.rowBottomPadding); }
int UiLayoutBridge::listRowIconSpacing() const { return std::max(0, uiCfg().list.rowIconSpacing); }
int UiLayoutBridge::listRowTextSpacing() const { return std::max(0, uiCfg().list.rowTextSpacing); }
int UiLayoutBridge::listShortcutLeadingSpace() const {
  return std::max(0, uiCfg().list.shortcutLeadingSpace);
}

int UiLayoutBridge::listIconSize() const { return positiveOr(uiCfg().list.iconSize, 26); }
int UiLayoutBridge::listActiveDotSize() const { return std::max(0, uiCfg().list.activeDotSize); }
int UiLayoutBridge::listActiveDotOffset() const { return uiCfg().list.activeDotOffset; }
bool UiLayoutBridge::hasListActiveDotColor() const { return parseColor(uiCfg().list.activeDotColor); }
QColor UiLayoutBridge::listActiveDotColor() const { return resolveColor(uiCfg().list.activeDotColor); }

int UiLayoutBridge::accessorySpacing() const { return std::max(0, uiCfg().list.accessorySpacing); }
int UiLayoutBridge::accessoryIconSize() const { return positiveOr(uiCfg().list.accessoryIconSize, 18); }
int UiLayoutBridge::accessoryInlineIconSize() const {
  return positiveOr(uiCfg().list.accessoryInlineIconSize, 14);
}
int UiLayoutBridge::accessoryInlineGap() const { return std::max(0, uiCfg().list.accessoryInlineGap); }
int UiLayoutBridge::accessoryHeight() const { return std::max(0, uiCfg().list.accessoryHeight); }
int UiLayoutBridge::accessoryRadius() const { return std::max(0, uiCfg().list.accessoryRadius); }
int UiLayoutBridge::accessoryPadX() const { return std::max(0, uiCfg().list.accessoryPadX); }
int UiLayoutBridge::accessoryPadY() const { return std::max(0, uiCfg().list.accessoryPadY); }
qreal UiLayoutBridge::accessoryFillAlpha() const {
  return std::clamp<qreal>(uiCfg().list.accessoryFillAlpha, 0.0, 1.0);
}

int UiLayoutBridge::aliasHeight() const { return positiveOr(uiCfg().list.aliasHeight, 20); }
int UiLayoutBridge::aliasMinWidth() const { return std::max(0, uiCfg().list.aliasMinWidth); }
int UiLayoutBridge::aliasHorizontalPadding() const {
  return std::max(0, uiCfg().list.aliasHorizontalPadding);
}
qreal UiLayoutBridge::aliasFontSize() const { return std::max(0.0F, uiCfg().list.aliasFontSize); }
qreal UiLayoutBridge::aliasFontDelta() const { return uiCfg().list.aliasFontDelta; }
int UiLayoutBridge::aliasFontWeight() const { return clampWeight(uiCfg().list.aliasFontWeight); }
int UiLayoutBridge::aliasRadius() const { return std::max(0, uiCfg().list.aliasRadius); }
int UiLayoutBridge::aliasBorderWidth() const { return std::max(0, uiCfg().list.aliasBorderWidth); }
qreal UiLayoutBridge::aliasSurfaceAlpha() const {
  return std::clamp<qreal>(uiCfg().list.aliasSurfaceAlpha, 0.0, 1.0);
}
qreal UiLayoutBridge::aliasBorderAlpha() const {
  return std::clamp<qreal>(uiCfg().list.aliasBorderAlpha, 0.0, 1.0);
}
int UiLayoutBridge::aliasSpaceIconSize() const {
  if (uiCfg().list.aliasSpaceIconSize > 0) return uiCfg().list.aliasSpaceIconSize;
  return std::clamp(aliasHeight() - 6, 10, aliasHeight());
}
int UiLayoutBridge::aliasOffsetX() const { return uiCfg().list.aliasOffsetX; }
int UiLayoutBridge::aliasOffsetY() const { return uiCfg().list.aliasOffsetY; }
int UiLayoutBridge::aliasContentOffsetX() const { return uiCfg().list.aliasContentOffsetX; }
int UiLayoutBridge::aliasContentOffsetY() const { return uiCfg().list.aliasContentOffsetY; }
int UiLayoutBridge::quickAccessSize() const { return positiveOr(uiCfg().list.quickAccessSize, 20); }
int UiLayoutBridge::quickAccessRadius() const { return std::max(0, uiCfg().list.quickAccessRadius); }

int UiLayoutBridge::sectionHeaderHeight() const {
  return positiveOr(uiCfg().list.sectionHeaderHeight, 26);
}
int UiLayoutBridge::sectionLeftPadding() const { return std::max(0, uiCfg().list.sectionLeftPadding); }
int UiLayoutBridge::sectionRightPadding() const { return std::max(0, uiCfg().list.sectionRightPadding); }
int UiLayoutBridge::calcHeight() const { return positiveOr(uiCfg().list.calcHeight, 110); }
int UiLayoutBridge::calcArrowSize() const { return positiveOr(uiCfg().list.calcArrowSize, 20); }

bool UiLayoutBridge::hasSelectionColor() const { return parseColor(uiCfg().selection.color); }
QColor UiLayoutBridge::selectionColor() const { return resolveColor(uiCfg().selection.color); }
qreal UiLayoutBridge::selectionOpacity() const { return uiCfg().selection.opacity; }
int UiLayoutBridge::selectionBorderWidth() const { return std::max(0, uiCfg().selection.borderWidth); }
bool UiLayoutBridge::hasSelectionBorderColor() const { return parseColor(uiCfg().selection.borderColor); }
QColor UiLayoutBridge::selectionBorderColor() const { return resolveColor(uiCfg().selection.borderColor); }
qreal UiLayoutBridge::selectionBorderOpacity() const {
  return uiCfg().selection.borderOpacity >= 0.0F ? uiCfg().selection.borderOpacity : 0.25;
}
bool UiLayoutBridge::hasSelectionTextColor() const { return parseColor(uiCfg().selection.textColor); }
QColor UiLayoutBridge::selectionTextColor() const { return resolveColor(uiCfg().selection.textColor); }
bool UiLayoutBridge::hasSelectionSubtitleColor() const {
  return parseColor(uiCfg().selection.subtitleColor);
}
QColor UiLayoutBridge::selectionSubtitleColor() const {
  return resolveColor(uiCfg().selection.subtitleColor);
}
bool UiLayoutBridge::hasSelectionAccessoryTextColor() const {
  return parseColor(uiCfg().selection.accessoryTextColor);
}
QColor UiLayoutBridge::selectionAccessoryTextColor() const {
  return resolveColor(uiCfg().selection.accessoryTextColor);
}

bool UiLayoutBridge::hasHoverColor() const { return parseColor(uiCfg().hover.color); }
QColor UiLayoutBridge::hoverColor() const { return resolveColor(uiCfg().hover.color); }
qreal UiLayoutBridge::hoverOpacity() const { return uiCfg().hover.opacity; }
int UiLayoutBridge::hoverBorderWidth() const { return std::max(0, uiCfg().hover.borderWidth); }
bool UiLayoutBridge::hasHoverBorderColor() const { return parseColor(uiCfg().hover.borderColor); }
QColor UiLayoutBridge::hoverBorderColor() const { return resolveColor(uiCfg().hover.borderColor); }
qreal UiLayoutBridge::hoverBorderOpacity() const {
  return uiCfg().hover.borderOpacity >= 0.0F ? uiCfg().hover.borderOpacity : 0.15;
}
bool UiLayoutBridge::hasHoverTextColor() const { return parseColor(uiCfg().hover.textColor); }
QColor UiLayoutBridge::hoverTextColor() const { return resolveColor(uiCfg().hover.textColor); }
bool UiLayoutBridge::hasHoverSubtitleColor() const { return parseColor(uiCfg().hover.subtitleColor); }
QColor UiLayoutBridge::hoverSubtitleColor() const { return resolveColor(uiCfg().hover.subtitleColor); }

qreal UiLayoutBridge::titleFontSize() const { return std::max(0.0F, uiCfg().typography.titleSize); }
qreal UiLayoutBridge::titleFontDelta() const { return uiCfg().typography.titleDelta; }
int UiLayoutBridge::titleFontWeight() const { return clampWeight(uiCfg().typography.titleWeight); }
bool UiLayoutBridge::hasTitleColor() const { return parseColor(uiCfg().typography.titleColor); }
QColor UiLayoutBridge::titleColor() const { return resolveColor(uiCfg().typography.titleColor); }

qreal UiLayoutBridge::subtitleFontSize() const { return std::max(0.0F, uiCfg().typography.subtitleSize); }
qreal UiLayoutBridge::subtitleFontDelta() const { return uiCfg().typography.subtitleDelta; }
int UiLayoutBridge::subtitleFontWeight() const { return clampWeight(uiCfg().typography.subtitleWeight); }
bool UiLayoutBridge::hasSubtitleColor() const { return parseColor(uiCfg().typography.subtitleColor); }
QColor UiLayoutBridge::subtitleColor() const { return resolveColor(uiCfg().typography.subtitleColor); }

qreal UiLayoutBridge::accessoryFontSize() const { return std::max(0.0F, uiCfg().typography.accessorySize); }
qreal UiLayoutBridge::accessoryFontDelta() const { return uiCfg().typography.accessoryDelta; }
int UiLayoutBridge::accessoryFontWeight() const { return clampWeight(uiCfg().typography.accessoryWeight); }

qreal UiLayoutBridge::sectionFontSize() const { return std::max(0.0F, uiCfg().typography.sectionSize); }
qreal UiLayoutBridge::sectionFontDelta() const { return uiCfg().typography.sectionDelta; }
int UiLayoutBridge::sectionFontWeight() const { return clampWeight(uiCfg().typography.sectionWeight); }
bool UiLayoutBridge::hasSectionColor() const { return parseColor(uiCfg().typography.sectionColor); }
QColor UiLayoutBridge::sectionColor() const { return resolveColor(uiCfg().typography.sectionColor); }

int UiLayoutBridge::keycapHeight() const { return positiveOr(uiCfg().keycaps.height, 20); }
int UiLayoutBridge::statusBarKeycapHeight() const {
  return positiveOr(uiCfg().keycaps.statusBarHeight, 20);
}
int UiLayoutBridge::keycapMinWidth() const { return std::max(0, uiCfg().keycaps.minWidth); }
int UiLayoutBridge::keycapHorizontalPadding() const {
  return std::max(0, uiCfg().keycaps.horizontalPadding);
}
int UiLayoutBridge::keycapCompactPadding() const { return std::max(0, uiCfg().keycaps.compactPadding); }
int UiLayoutBridge::keycapRadius() const { return std::max(0, uiCfg().keycaps.radius); }
int UiLayoutBridge::keycapSpacing() const { return std::max(0, uiCfg().keycaps.spacing); }
qreal UiLayoutBridge::keycapFontSize() const { return std::max(0.0F, uiCfg().keycaps.fontSize); }
qreal UiLayoutBridge::keycapFontDelta() const { return uiCfg().keycaps.fontDelta; }
int UiLayoutBridge::keycapFontWeight() const { return clampWeight(uiCfg().keycaps.fontWeight); }
int UiLayoutBridge::keycapIconSize() const { return positiveOr(uiCfg().keycaps.iconSize, 14); }
int UiLayoutBridge::statusBarKeycapIconSize() const {
  return positiveOr(uiCfg().keycaps.statusBarIconSize, 14);
}
qreal UiLayoutBridge::keycapSurfaceAlpha() const { return uiCfg().keycaps.surfaceAlpha; }
qreal UiLayoutBridge::keycapBorderAlpha() const { return uiCfg().keycaps.borderAlpha; }
int UiLayoutBridge::keycapBorderWidth() const { return std::max(0, uiCfg().keycaps.borderWidth); }
int UiLayoutBridge::keycapOffsetX() const { return uiCfg().keycaps.offsetX; }
int UiLayoutBridge::keycapOffsetY() const { return uiCfg().keycaps.offsetY; }
int UiLayoutBridge::keycapContentOffsetX() const { return uiCfg().keycaps.contentOffsetX; }
int UiLayoutBridge::keycapContentOffsetY() const { return uiCfg().keycaps.contentOffsetY; }
int UiLayoutBridge::tabKeycapHeight() const {
  return uiCfg().keycaps.tabHeight > 0 ? uiCfg().keycaps.tabHeight : keycapHeight();
}
int UiLayoutBridge::tabKeycapMinWidth() const {
  return uiCfg().keycaps.tabMinWidth >= 0 ? uiCfg().keycaps.tabMinWidth : keycapMinWidth();
}
int UiLayoutBridge::tabKeycapHorizontalPadding() const {
  return uiCfg().keycaps.tabHorizontalPadding >= 0 ? uiCfg().keycaps.tabHorizontalPadding
                                                   : keycapHorizontalPadding();
}
int UiLayoutBridge::tabKeycapRadius() const {
  return uiCfg().keycaps.tabRadius >= 0 ? uiCfg().keycaps.tabRadius : keycapRadius();
}
qreal UiLayoutBridge::tabKeycapFontSize() const {
  return uiCfg().keycaps.tabFontSize >= 0.0F ? uiCfg().keycaps.tabFontSize : keycapFontSize();
}
int UiLayoutBridge::tabKeycapFontWeight() const {
  return uiCfg().keycaps.tabFontWeight > 0 ? clampWeight(uiCfg().keycaps.tabFontWeight)
                                           : keycapFontWeight();
}
int UiLayoutBridge::tabKeycapBorderWidth() const {
  return uiCfg().keycaps.tabBorderWidth >= 0 ? uiCfg().keycaps.tabBorderWidth : keycapBorderWidth();
}
int UiLayoutBridge::tabKeycapOffsetX() const { return uiCfg().keycaps.tabOffsetX; }
int UiLayoutBridge::tabKeycapOffsetY() const { return uiCfg().keycaps.tabOffsetY; }
int UiLayoutBridge::statusBarKeycapOffsetX() const { return uiCfg().keycaps.statusBarOffsetX; }
int UiLayoutBridge::statusBarKeycapOffsetY() const { return uiCfg().keycaps.statusBarOffsetY; }

int UiLayoutBridge::statusBarPillHeight() const { return positiveOr(uiCfg().statusBar.pillHeight, 34); }
int UiLayoutBridge::statusBarPillRadius() const { return uiCfg().statusBar.pillRadius; }
int UiLayoutBridge::statusBarHorizontalInset() const {
  return std::max(0, uiCfg().statusBar.horizontalInset);
}
int UiLayoutBridge::statusBarBottomInset() const { return std::max(0, uiCfg().statusBar.bottomInset); }
int UiLayoutBridge::statusBarContentBottomInset() const {
  return std::max(0, uiCfg().statusBar.contentBottomInset);
}
int UiLayoutBridge::statusBarPillGap() const { return std::max(0, uiCfg().statusBar.pillGap); }
int UiLayoutBridge::statusBarPillPaddingX() const { return std::max(0, uiCfg().statusBar.pillPaddingX); }
int UiLayoutBridge::statusBarPillButtonHeight() const { return uiCfg().statusBar.pillButtonHeight; }
int UiLayoutBridge::statusBarPillButtonRadius() const { return uiCfg().statusBar.pillButtonRadius; }
int UiLayoutBridge::statusBarPillButtonInnerRadius() const {
  return uiCfg().statusBar.pillButtonInnerRadius;
}
int UiLayoutBridge::statusBarPillButtonInset() const { return uiCfg().statusBar.pillButtonInset; }
int UiLayoutBridge::statusBarPillButtonPaddingX() const {
  return std::max(0, uiCfg().statusBar.pillButtonPaddingX);
}
int UiLayoutBridge::statusBarPillButtonSpacing() const {
  return std::max(0, uiCfg().statusBar.pillButtonSpacing);
}
int UiLayoutBridge::statusBarPillButtonDividerSpacing() const {
  return std::max(0, uiCfg().statusBar.pillButtonDividerSpacing);
}
int UiLayoutBridge::statusBarHeight() const {
  return std::max(statusBarPillHeight() + statusBarBottomInset(), positiveOr(uiCfg().statusBar.barHeight, 48));
}
int UiLayoutBridge::statusBarMenuButtonSize() const {
  return uiCfg().statusBar.menuButtonSize > 0 ? uiCfg().statusBar.menuButtonSize : statusBarPillHeight();
}
int UiLayoutBridge::statusBarMenuIconSize() const {
  return positiveOr(uiCfg().statusBar.menuIconSize, 18);
}
int UiLayoutBridge::statusBarNavIconSize() const { return positiveOr(uiCfg().statusBar.navIconSize, 18); }
int UiLayoutBridge::statusBarNavIconSpacing() const {
  return std::max(0, uiCfg().statusBar.navIconSpacing);
}
int UiLayoutBridge::statusBarToastDotSize() const { return positiveOr(uiCfg().statusBar.toastDotSize, 8); }
int UiLayoutBridge::statusBarToastSpacing() const { return std::max(0, uiCfg().statusBar.toastSpacing); }
qreal UiLayoutBridge::statusBarTextSize() const { return std::max(0.0F, uiCfg().statusBar.textSize); }
int UiLayoutBridge::statusBarTextWeight() const { return clampWeight(uiCfg().statusBar.textWeight); }
int UiLayoutBridge::statusBarPrimaryTextWeight() const {
  return clampWeight(uiCfg().statusBar.primaryTextWeight);
}
bool UiLayoutBridge::statusBarBlurEnabled() const { return uiCfg().statusBar.blurEnabled; }
int UiLayoutBridge::statusBarBlurDownsample() const {
  return std::clamp(uiCfg().statusBar.blurDownsample, 1, 32);
}
int UiLayoutBridge::statusBarBackdropPad() const { return std::max(0, uiCfg().statusBar.backdropPad); }
qreal UiLayoutBridge::statusBarBackgroundOpacity() const {
  if (m_opaqueSurfaces) return 1.0;
  return std::clamp<qreal>(uiCfg().statusBar.backgroundOpacity, 0.0, 1.0);
}
bool UiLayoutBridge::hasStatusBarTintColor() const { return parseColor(uiCfg().statusBar.tintColor); }
QColor UiLayoutBridge::statusBarTintColor() const { return resolveColor(uiCfg().statusBar.tintColor); }
int UiLayoutBridge::statusBarMorphDurationMs() const {
  return std::max(0, uiCfg().statusBar.morphDurationMs);
}
qreal UiLayoutBridge::toastGlowPeakAlpha() const {
  return std::clamp<qreal>(uiCfg().statusBar.toastGlowPeakAlpha, 0.0, 1.0);
}
qreal UiLayoutBridge::toastGlowFadeStop() const {
  return std::clamp<qreal>(uiCfg().statusBar.toastGlowFadeStop, 0.1, 0.98);
}
int UiLayoutBridge::toastGlowInset() const { return std::max(0, uiCfg().statusBar.toastGlowInset); }

int UiLayoutBridge::actionPanelWidth() const { return positiveOr(uiCfg().popups.actionPanelWidth, 400); }
qreal UiLayoutBridge::actionPanelMaxHeightRatio() const {
  return std::clamp<qreal>(uiCfg().popups.actionPanelMaxHeightRatio, 0.2, 0.95);
}
int UiLayoutBridge::actionPanelRadius() const { return std::max(0, uiCfg().popups.actionPanelRadius); }
int UiLayoutBridge::actionPanelGap() const { return std::max(0, uiCfg().popups.actionPanelGap); }
int UiLayoutBridge::actionItemHeight() const { return positiveOr(uiCfg().popups.actionItemHeight, 32); }
int UiLayoutBridge::actionItemSpacing() const { return std::max(0, uiCfg().popups.actionItemSpacing); }
int UiLayoutBridge::actionItemRadius() const { return std::max(0, uiCfg().popups.actionItemRadius); }
int UiLayoutBridge::actionItemInset() const { return std::max(0, uiCfg().popups.actionItemInset); }
int UiLayoutBridge::actionItemPaddingX() const { return std::max(0, uiCfg().popups.actionItemPaddingX); }
int UiLayoutBridge::actionIconSize() const { return positiveOr(uiCfg().popups.actionIconSize, 18); }
qreal UiLayoutBridge::actionTextSize() const { return std::max(0.0F, uiCfg().popups.actionTextSize); }
int UiLayoutBridge::actionFilterHeight() const {
  return positiveOr(uiCfg().popups.actionFilterHeight, 36);
}
int UiLayoutBridge::actionFilterIconSize() const {
  return positiveOr(uiCfg().popups.actionFilterIconSize, 14);
}

int UiLayoutBridge::dropdownMinWidth() const { return positiveOr(uiCfg().popups.dropdownMinWidth, 200); }
int UiLayoutBridge::dropdownRadius() const {
  return uiCfg().popups.dropdownRadius >= 0 ? uiCfg().popups.dropdownRadius : actionPanelRadius();
}
int UiLayoutBridge::dropdownItemHeight() const {
  return positiveOr(uiCfg().popups.dropdownItemHeight, 30);
}
int UiLayoutBridge::dropdownItemSpacing() const { return std::max(0, uiCfg().popups.dropdownItemSpacing); }
int UiLayoutBridge::dropdownItemRadius() const { return std::max(0, uiCfg().popups.dropdownItemRadius); }
int UiLayoutBridge::dropdownIconSize() const { return positiveOr(uiCfg().popups.dropdownIconSize, 16); }
int UiLayoutBridge::dropdownSectionHeight() const {
  return positiveOr(uiCfg().popups.dropdownSectionHeight, 24);
}
int UiLayoutBridge::dropdownFilterHeight() const {
  return positiveOr(uiCfg().popups.dropdownFilterHeight, 28);
}

bool UiLayoutBridge::popupBlurEnabled() const { return uiCfg().popups.blurEnabled; }
qreal UiLayoutBridge::popupBackdropOpacity() const {
  return std::clamp<qreal>(uiCfg().popups.backdropOpacity, 0.0, 1.0);
}
qreal UiLayoutBridge::popupOpacity() const {
  if (m_opaqueSurfaces) return 1.0;
  return std::clamp<qreal>(uiCfg().popups.opacity, 0.0, 1.0);
}
qreal UiLayoutBridge::popupFrostedOpacity() const {
  if (m_opaqueSurfaces) return 1.0;
  return std::clamp<qreal>(uiCfg().popups.frostedOpacity, 0.0, 1.0);
}
int UiLayoutBridge::popupBorderInnerWidth() const { return std::max(0, uiCfg().popups.borderInnerWidth); }
int UiLayoutBridge::popupBorderOuterWidth() const { return std::max(0, uiCfg().popups.borderOuterWidth); }
qreal UiLayoutBridge::popupBorderInnerAlpha() const { return uiCfg().popups.borderInnerAlpha; }
qreal UiLayoutBridge::popupBorderOuterAlpha() const { return uiCfg().popups.borderOuterAlpha; }

int UiLayoutBridge::gridItemRadius() const { return std::max(0, uiCfg().grid.itemRadius); }
int UiLayoutBridge::gridSpacing() const { return std::max(0, uiCfg().grid.spacing); }
int UiLayoutBridge::gridHorizontalPadding() const {
  return std::max(0, uiCfg().grid.horizontalPadding);
}
int UiLayoutBridge::gridSelectionBorderWidth() const {
  return std::max(0, uiCfg().grid.selectionBorderWidth);
}
int UiLayoutBridge::gridHoverBorderWidth() const { return std::max(0, uiCfg().grid.hoverBorderWidth); }

int UiLayoutBridge::scrollbarWidth() const { return positiveOr(uiCfg().scrollbar.width, 6); }
int UiLayoutBridge::scrollbarRadius() const { return std::max(0, uiCfg().scrollbar.radius); }
qreal UiLayoutBridge::scrollbarOpacity() const {
  return std::clamp<qreal>(uiCfg().scrollbar.opacity, 0.0, 1.0);
}
bool UiLayoutBridge::hasScrollbarColor() const { return parseColor(uiCfg().scrollbar.color); }
QColor UiLayoutBridge::scrollbarColor() const { return resolveColor(uiCfg().scrollbar.color); }

int UiLayoutBridge::scaledDurationMs(bool featureEnabled, int rawMs) const {
  if (!animationsEnabled() || !featureEnabled || rawMs <= 0) return 0;
  return std::max(1, static_cast<int>(std::lround(rawMs * animSpeedScale())));
}

bool UiLayoutBridge::animationsEnabled() const { return uiCfg().animations.enabled; }
qreal UiLayoutBridge::animSpeedScale() const {
  return std::clamp<qreal>(uiCfg().animations.speedScale, 0.1, 5.0);
}

bool UiLayoutBridge::compactMorphEnabled() const {
  return animationsEnabled() && uiCfg().animations.compactMorph.enabled && compactMorphDurationMs() > 0;
}
int UiLayoutBridge::compactMorphDurationMs() const {
  return scaledDurationMs(uiCfg().animations.compactMorph.enabled, uiCfg().animations.compactMorph.durationMs);
}
QString UiLayoutBridge::compactMorphEasing() const {
  return QString::fromStdString(uiCfg().animations.compactMorph.easing).trimmed().toLower();
}
qreal UiLayoutBridge::compactMorphOvershoot() const {
  return std::clamp<qreal>(uiCfg().animations.compactMorph.overshoot, 0.0, 2.5);
}
bool UiLayoutBridge::compactMorphBlurSyncLive() const {
  return QString::fromStdString(uiCfg().animations.compactMorph.blurRegionSync)
             .trimmed()
             .compare(QLatin1String("snap"), Qt::CaseInsensitive) != 0;
}

bool UiLayoutBridge::openPopEnabled() const {
  return animationsEnabled() && uiCfg().animations.openPop.enabled && openPopDurationMs() > 0;
}
int UiLayoutBridge::openPopDurationMs() const {
  return scaledDurationMs(uiCfg().animations.openPop.enabled, uiCfg().animations.openPop.durationMs);
}
qreal UiLayoutBridge::openPopStartScale() const {
  return std::clamp<qreal>(uiCfg().animations.openPop.startScale, 0.75, 1.0);
}
qreal UiLayoutBridge::openPopStartOpacity() const {
  return std::clamp<qreal>(uiCfg().animations.openPop.startOpacity, 0.0, 1.0);
}
qreal UiLayoutBridge::openPopOvershoot() const {
  return std::clamp<qreal>(uiCfg().animations.openPop.overshoot, 0.0, 3.0);
}
int UiLayoutBridge::openPopOffsetY() const { return std::clamp(uiCfg().animations.openPop.offsetY, -40, 40); }

bool UiLayoutBridge::closePopEnabled() const {
  return animationsEnabled() && uiCfg().animations.closePop.enabled && closePopDurationMs() > 0;
}
int UiLayoutBridge::closePopDurationMs() const {
  return scaledDurationMs(uiCfg().animations.closePop.enabled, uiCfg().animations.closePop.durationMs);
}
qreal UiLayoutBridge::closePopEndScale() const {
  return std::clamp<qreal>(uiCfg().animations.closePop.endScale, 0.75, 1.0);
}
qreal UiLayoutBridge::closePopEndOpacity() const {
  return std::clamp<qreal>(uiCfg().animations.closePop.endOpacity, 0.0, 1.0);
}
int UiLayoutBridge::closePopOffsetY() const { return std::clamp(uiCfg().animations.closePop.offsetY, -40, 40); }

bool UiLayoutBridge::bangPopEnabled() const {
  return animationsEnabled() && uiCfg().animations.bangPop.enabled;
}
bool UiLayoutBridge::bangPopTriggerOnAlias() const {
  return bangPopEnabled() && uiCfg().animations.bangPop.triggerOnAlias;
}
bool UiLayoutBridge::bangPopTriggerOnCompleter() const {
  return bangPopEnabled() && uiCfg().animations.bangPop.triggerOnCompleter;
}
bool UiLayoutBridge::bangPopTriggerOnAiTab() const {
  return bangPopEnabled() && uiCfg().animations.bangPop.triggerOnAiTab;
}
bool UiLayoutBridge::bangPopTriggerOnActivate() const {
  return bangPopEnabled() && uiCfg().animations.bangPop.triggerOnActivate;
}
bool UiLayoutBridge::bangPopTriggerOnBang() const {
  return bangPopEnabled() && uiCfg().animations.bangPop.triggerOnBang;
}
bool UiLayoutBridge::bangPopTriggerOnLucky() const {
  return bangPopEnabled() && uiCfg().animations.bangPop.triggerOnLucky;
}
qreal UiLayoutBridge::bangPopMinScale() const {
  return std::clamp<qreal>(uiCfg().animations.bangPop.minScale, 0.85, 1.0);
}
qreal UiLayoutBridge::bangPopRebounceScale() const {
  return std::clamp<qreal>(uiCfg().animations.bangPop.rebounceScale, 1.0, 1.1);
}
int UiLayoutBridge::bangPopMinDurationMs() const {
  return scaledDurationMs(uiCfg().animations.bangPop.enabled, uiCfg().animations.bangPop.minDurationMs);
}
int UiLayoutBridge::bangPopRebounceDurationMs() const {
  return scaledDurationMs(uiCfg().animations.bangPop.enabled, uiCfg().animations.bangPop.rebounceDurationMs);
}
qreal UiLayoutBridge::bangPopSplashAlpha() const {
  return std::clamp<qreal>(uiCfg().animations.bangPop.splashAlpha, 0.0, 1.0);
}
qreal UiLayoutBridge::bangPopBorderGlowAlpha() const {
  return std::clamp<qreal>(uiCfg().animations.bangPop.borderGlowAlpha, 0.0, 1.0);
}
qreal UiLayoutBridge::bangPopShadowGlowAlpha() const {
  return std::clamp<qreal>(uiCfg().animations.bangPop.shadowGlowAlpha, 0.0, 1.0);
}
int UiLayoutBridge::bangPopOuterSplashSpread() const {
  return std::clamp(uiCfg().animations.bangPop.outerSplashSpread, 0, 128);
}
int UiLayoutBridge::bangPopDecayDurationMs() const {
  return scaledDurationMs(uiCfg().animations.bangPop.enabled, uiCfg().animations.bangPop.decayDurationMs);
}
bool UiLayoutBridge::bangPopAutoIconColor() const { return uiCfg().animations.bangPop.autoIconColor; }
bool UiLayoutBridge::hasBangPopFallbackColor() const { return parseColor(uiCfg().animations.bangPop.fallbackColor); }
QColor UiLayoutBridge::bangPopFallbackColor() const { return resolveColor(uiCfg().animations.bangPop.fallbackColor); }

QString UiLayoutBridge::bangPopSplashOrigin() const {
  const auto &raw = uiCfg().animations.bangPop.splashOrigin;
  if (raw == "zen" || raw == "top_left" || raw == "search") return QStringLiteral("zen");
  if (raw == "top") return QStringLiteral("top");
  return QStringLiteral("center");
}

qreal UiLayoutBridge::bangPopSplashSpread() const {
  return std::clamp<qreal>(uiCfg().animations.bangPop.splashSpread, 0.35, 2.5);
}

bool UiLayoutBridge::pageTransitionEnabled() const {
  return animationsEnabled() && uiCfg().animations.pageTransition.enabled && pageTransitionDurationMs() > 0;
}
int UiLayoutBridge::pageTransitionDurationMs() const {
  return scaledDurationMs(uiCfg().animations.pageTransition.enabled,
                          uiCfg().animations.pageTransition.durationMs);
}
int UiLayoutBridge::pageTransitionSlideDistance() const {
  return std::clamp(uiCfg().animations.pageTransition.slideDistance, 0, 120);
}

bool UiLayoutBridge::completerPopEnabled() const {
  return animationsEnabled() && uiCfg().animations.completerPop.enabled && completerPopDurationMs() > 0;
}
int UiLayoutBridge::completerPopDurationMs() const {
  return scaledDurationMs(uiCfg().animations.completerPop.enabled, uiCfg().animations.completerPop.durationMs);
}
qreal UiLayoutBridge::completerPopStartScale() const {
  return std::clamp<qreal>(uiCfg().animations.completerPop.startScale, 0.6, 1.0);
}

bool UiLayoutBridge::quickAccessPopEnabled() const {
  return animationsEnabled() && uiCfg().animations.quickAccessPop.enabled && quickAccessPopDurationMs() > 0;
}
int UiLayoutBridge::quickAccessPopDurationMs() const {
  return scaledDurationMs(uiCfg().animations.quickAccessPop.enabled,
                          uiCfg().animations.quickAccessPop.durationMs);
}
qreal UiLayoutBridge::quickAccessPopStartScale() const {
  return std::clamp<qreal>(uiCfg().animations.quickAccessPop.startScale, 0.5, 1.0);
}

bool UiLayoutBridge::popoverPopEnabled() const {
  return animationsEnabled() && uiCfg().animations.popoverPop.enabled &&
         (popoverPopOpenDurationMs() > 0 || popoverPopCloseDurationMs() > 0);
}
int UiLayoutBridge::popoverPopOpenDurationMs() const {
  return scaledDurationMs(uiCfg().animations.popoverPop.enabled,
                          uiCfg().animations.popoverPop.openDurationMs);
}
int UiLayoutBridge::popoverPopCloseDurationMs() const {
  return scaledDurationMs(uiCfg().animations.popoverPop.enabled,
                          uiCfg().animations.popoverPop.closeDurationMs);
}
qreal UiLayoutBridge::popoverPopStartScale() const {
  return std::clamp<qreal>(uiCfg().animations.popoverPop.startScale, 0.5, 1.0);
}
qreal UiLayoutBridge::popoverPopEndScale() const {
  return std::clamp<qreal>(uiCfg().animations.popoverPop.endScale, 0.5, 1.0);
}
qreal UiLayoutBridge::popoverPopStartOpacity() const {
  return std::clamp<qreal>(uiCfg().animations.popoverPop.startOpacity, 0.0, 1.0);
}
qreal UiLayoutBridge::popoverPopEndOpacity() const {
  return std::clamp<qreal>(uiCfg().animations.popoverPop.endOpacity, 0.0, 1.0);
}
qreal UiLayoutBridge::popoverPopOvershoot() const {
  return std::clamp<qreal>(uiCfg().animations.popoverPop.overshoot, 0.0, 3.0);
}

#include "builtins/browser/browser-icons-registry.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <array>
#include <string>
#include <system_error>
#include <unordered_map>

namespace vicinae::browser_ui {

namespace {

using G = BrowserIconGroup;
using Id = BrowserIconId;

const std::unordered_map<std::string, BuiltinIcon> &reverseIconMap() {
  static const auto map = []() {
    std::unordered_map<std::string, BuiltinIcon> out;
    const auto &forward = BuiltinIconService::mapping();
    out.reserve(forward.size());
    for (const auto &[icon, name] : forward) {
      out.emplace(name, icon);
    }
    return out;
  }();
  return map;
}

const std::array<BrowserIconDef, BrowserIconsRegistry::kCount> &defsTable() {
  static const std::array<BrowserIconDef, BrowserIconsRegistry::kCount> table = {{
      // Web Search & Lucky
      {Id::WebSearch, "web.search", "Web Search Query", G::WebSearch, "arrow-right-circle-filled", "green"},
      {Id::WebOpenUrl, "web.open_url", "Web Search Direct URL", G::WebSearch, "globe-01", "green"},
      {Id::WebSuggestion, "web.suggestion", "Web Search Suggestion", G::WebSearch, "magnifying-glass", "blue"},
      {Id::WebInternalPage, "web.internal_page", "Browser Internal Page (chrome://)", G::WebSearch, "center",
       ""},
      {Id::LuckySearch, "web.lucky", "I'm Feeling Lucky Search", G::WebSearch, "brush", "pink"},

      // Tab Row Status & Media
      {Id::TabActiveDot, "tabs.active_dot", "Active Tab Dot", G::TabsStatus, "dot", "blue"},
      {Id::TabPinned, "tabs.pinned", "Pinned Tab Indicator", G::TabsStatus, "tack", "blue"},
      {Id::TabDiscarded, "tabs.discarded", "Discarded / Sleep Tab Indicator", G::TabsStatus,
       "livestream-disabled-01", "secondary-text"},
      {Id::TabFrozen, "tabs.frozen", "Frozen Tab Indicator", G::TabsStatus, "arrows-expand", "blue"},
      {Id::TabPopupWindow, "tabs.popup_badge", "Popup Window Tab Indicator", G::TabsStatus, "floating-window",
       "purple"},
      {Id::TabAudioPlaying, "tabs.audio_playing", "Playing Audio Speaker", G::TabsStatus, "speaker-on",
       "secondary-text"},
      {Id::TabAudioMuted, "tabs.audio_muted", "Muted Audio Speaker", G::TabsStatus, "speaker-off",
       "secondary-text"},
      {Id::CollapsedGroup, "tabs.collapsed_group", "Collapsed Tab Group Row", G::TabsStatus, "layers", "",
       true},

      // Bookmarks, History & Sub-Views
      {Id::BookmarkFolder, "bookmarks.folder", "Bookmark Folder Row", G::ViewsAndFallbacks, "folder", ""},
      {Id::TabFallback, "fallback.tab", "Tab Favicon Fallback", G::ViewsAndFallbacks, "center", ""},
      {Id::BookmarkFallback, "fallback.bookmark", "Bookmark Favicon Fallback", G::ViewsAndFallbacks, "center",
       ""},
      {Id::HistoryFallback, "fallback.history", "History Favicon Fallback", G::ViewsAndFallbacks, "center", ""},
      {Id::DownloadItem, "views.download", "Downloads Row Icon", G::ViewsAndFallbacks, "download", ""},
      {Id::SessionWindow, "views.session_window", "Closed Window Row Icon", G::ViewsAndFallbacks,
       "app-window", ""},
      {Id::SessionFallback, "fallback.session", "Closed Tab Favicon Fallback", G::ViewsAndFallbacks, "center",
       ""},
      {Id::MediaFallback, "fallback.media", "Media Controls Favicon Fallback", G::ViewsAndFallbacks, "center",
       ""},
      {Id::ReadingListFallback, "fallback.reading_list", "Reading List Favicon Fallback",
       G::ViewsAndFallbacks, "center", ""},
      {Id::WindowNormal, "views.window_normal", "Windows Overview: Normal Window", G::ViewsAndFallbacks,
       "app-window", ""},
      {Id::WindowPopup, "views.window_popup", "Windows Overview: Popup Window", G::ViewsAndFallbacks,
       "floating-window", ""},
      {Id::TabGroupOverview, "views.tab_group", "Windows Overview: Tab Group Row", G::ViewsAndFallbacks, "tag",
       "", true},
      {Id::PageInputFocus, "page_input.focus", "Page Input: Focus Row", G::ViewsAndFallbacks, "arrow-right",
       ""},
      {Id::PageInputSubmit, "page_input.submit", "Page Input: Submit Query", G::ViewsAndFallbacks,
       "magnifying-glass", "green"},
      {Id::PageInputSuggestion, "page_input.suggestion", "Page Input: Suggestion", G::ViewsAndFallbacks,
       "magnifying-glass", "blue"},
  }};
  return table;
}

std::optional<SemanticColor> semanticColorFromText(const QString &lower) {
  static constexpr std::pair<const char *, SemanticColor> kNamed[] = {
      {"blue", SemanticColor::Blue},
      {"green", SemanticColor::Green},
      {"magenta", SemanticColor::Magenta},
      {"purple", SemanticColor::Purple},
      {"orange", SemanticColor::Orange},
      {"red", SemanticColor::Red},
      {"yellow", SemanticColor::Yellow},
      {"cyan", SemanticColor::Cyan},
      {"accent", SemanticColor::Accent},
      {"primary-text", SemanticColor::Foreground},
      {"foreground", SemanticColor::Foreground},
      {"white", SemanticColor::Foreground},
      {"secondary-text", SemanticColor::TextMuted},
      {"muted", SemanticColor::TextMuted},
      {"grey", SemanticColor::TextMuted},
      {"gray", SemanticColor::TextMuted},
  };
  for (const auto &[name, sem] : kNamed) {
    if (lower == QLatin1StringView(name)) return sem;
  }
  return std::nullopt;
}

} // namespace

BrowserIconsRegistry *BrowserIconsRegistry::instance() {
  static BrowserIconsRegistry s_instance;
  return &s_instance;
}

BrowserIconsRegistry::BrowserIconsRegistry(std::filesystem::path storagePath)
    : m_storagePath(std::move(storagePath)) {
  resetSlotsToDefaults();
  if (!m_storagePath.empty()) reload();
}

void BrowserIconsRegistry::initializeStorage(std::filesystem::path storagePath) {
  m_storagePath = std::move(storagePath);
  reload();
}

std::optional<ColorLike> BrowserIconsRegistry::parseColorSpec(const QString &raw) {
  const QString spec = raw.trimmed();
  if (spec.isEmpty()) return std::nullopt;

  const QString lower = spec.toLower();
  if (lower == QLatin1String("default") || lower == QLatin1String("none")) return std::nullopt;
  if (lower == QLatin1String("pink")) {
    return DynamicColor{QStringLiteral("#DB2777"), QStringLiteral("#EC4899")};
  }
  if (const auto sem = semanticColorFromText(lower)) return *sem;
  if (spec.startsWith(u'#')) {
    if (const QColor c = QColor::fromString(spec); c.isValid()) return c;
  }
  return std::nullopt;
}

bool BrowserIconsRegistry::isValidColorSpec(const QString &raw) {
  const QString spec = raw.trimmed();
  if (spec.isEmpty()) return true;
  const QString lower = spec.toLower();
  if (lower == QLatin1String("default") || lower == QLatin1String("none") ||
      lower == QLatin1String("pink")) {
    return true;
  }
  if (semanticColorFromText(lower).has_value()) return true;
  if (spec.startsWith(u'#')) return QColor::fromString(spec).isValid();
  return false;
}

bool BrowserIconsRegistry::isValidIconName(QStringView name) {
  const QString trimmed = name.toString().trimmed().toLower();
  if (trimmed.isEmpty()) return false;
  return reverseIconMap().contains(trimmed.toStdString());
}

std::optional<ColorLike> BrowserIconsRegistry::colorForDef(const BrowserIconDef &, const QString &spec) {
  return parseColorSpec(spec);
}

void BrowserIconsRegistry::resetSlotsToDefaults() {
  const auto &defs = defsTable();
  for (size_t i = 0; i < kCount; ++i) {
    const QString icon = QString::fromLatin1(defs[i].defaultIconName);
    const QString color = QString::fromLatin1(defs[i].defaultColorSpec);
    m_slots[i] = SlotState{
        .overridden = false,
        .iconName = icon,
        .colorSpec = color,
        .color = colorForDef(defs[i], color),
    };
  }
  ++m_generation;
}

bool BrowserIconsRegistry::reload() {
  resetSlotsToDefaults();
  if (m_storagePath.empty()) return false;

  QFile file(QString::fromStdString(m_storagePath.string()));
  if (!file.exists()) return true;
  if (!file.open(QIODevice::ReadOnly)) return false;

  const auto doc = QJsonDocument::fromJson(file.readAll());
  if (!doc.isObject()) return false;

  const auto &defs = defsTable();
  const auto obj = doc.object();
  for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
    const auto id = findByKey(it.key());
    if (!id || !it.value().isObject()) continue;
    const auto slotObj = it.value().toObject();
    const size_t idx = static_cast<size_t>(*id);
    const auto &def = defs[idx];

    QString iconName = QString::fromLatin1(def.defaultIconName);
    if (const auto iconVal = slotObj.value(QStringLiteral("icon")); iconVal.isString()) {
      const QString cand = iconVal.toString().trimmed().toLower();
      if (isValidIconName(cand)) iconName = cand;
    }

    QString colorSpec = QString::fromLatin1(def.defaultColorSpec);
    if (const auto colorVal = slotObj.value(QStringLiteral("color")); colorVal.isString()) {
      const QString cand = colorVal.toString().trimmed();
      if (isValidColorSpec(cand)) { colorSpec = cand; }
    }

    m_slots[idx] = SlotState{
        .overridden = (iconName != QLatin1StringView(def.defaultIconName) ||
                       colorSpec.compare(QLatin1StringView(def.defaultColorSpec), Qt::CaseInsensitive) != 0),
        .iconName = iconName,
        .colorSpec = colorSpec,
        .color = colorForDef(def, colorSpec),
    };
  }
  ++m_generation;
  return true;
}

bool BrowserIconsRegistry::saveToDisk() const {
  if (m_storagePath.empty()) return true;
  std::error_code ec;
  std::filesystem::create_directories(m_storagePath.parent_path(), ec);

  const auto &defs = defsTable();
  QJsonObject obj;
  for (size_t i = 0; i < kCount; ++i) {
    if (!m_slots[i].overridden) continue;
    QJsonObject entry;
    entry.insert(QStringLiteral("icon"), m_slots[i].iconName);
    entry.insert(QStringLiteral("color"), m_slots[i].colorSpec);
    obj.insert(QLatin1StringView(defs[i].key), entry);
  }

  QFile file(QString::fromStdString(m_storagePath.string()));
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
  return file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented)) >= 0;
}

std::optional<BrowserIconId> BrowserIconsRegistry::findByKey(const QString &keyName) {
  for (const auto &def : defsTable()) {
    if (QLatin1StringView(def.key) == keyName) return def.id;
  }
  return std::nullopt;
}

const QString &BrowserIconsRegistry::iconNameFor(BrowserIconId id) const {
  return m_slots[static_cast<size_t>(id)].iconName;
}

const QString &BrowserIconsRegistry::colorSpecFor(BrowserIconId id) const {
  return m_slots[static_cast<size_t>(id)].colorSpec;
}

QString BrowserIconsRegistry::displayColorFor(BrowserIconId id) const {
  const auto &def = definition(id);
  const auto &spec = m_slots[static_cast<size_t>(id)].colorSpec;
  if (spec.isEmpty()) {
    return def.dynamicGroupDefault
               ? QCoreApplication::translate("BrowserIcons", "Group Color")
               : QCoreApplication::translate("BrowserIcons", "Default");
  }
  return spec;
}

std::optional<ColorLike> BrowserIconsRegistry::colorFor(BrowserIconId id) const {
  return m_slots[static_cast<size_t>(id)].color;
}

bool BrowserIconsRegistry::isCustomized(BrowserIconId id) const {
  const size_t idx = static_cast<size_t>(id);
  return idx < kCount && m_slots[idx].overridden;
}

const BrowserIconDef &BrowserIconsRegistry::definition(BrowserIconId id) const {
  return defsTable()[static_cast<size_t>(id)];
}

std::span<const BrowserIconDef> BrowserIconsRegistry::definitions() const { return defsTable(); }

QString BrowserIconsRegistry::groupTitle(BrowserIconGroup group) {
  switch (group) {
  case G::WebSearch:
    return QCoreApplication::translate("BrowserIcons", "Web Search & Lucky");
  case G::TabsStatus:
    return QCoreApplication::translate("BrowserIcons", "Tab Status & Media");
  case G::ViewsAndFallbacks:
    return QCoreApplication::translate("BrowserIcons", "Bookmarks, Views & Fallbacks");
  }
  return {};
}

QString BrowserIconsRegistry::validateSlot(const QString &iconName, const QString &colorSpec) const {
  const QString trimmedIcon = iconName.trimmed().toLower();
  if (trimmedIcon.isEmpty()) {
    return QCoreApplication::translate("BrowserIcons", "Icon name cannot be empty");
  }
  if (!isValidIconName(trimmedIcon)) {
    return QCoreApplication::translate(
               "BrowserIcons", "Unknown icon \"%1\" — copy an exact name from Search Builtin Icons")
        .arg(trimmedIcon);
  }
  if (!isValidColorSpec(colorSpec)) {
    return QCoreApplication::translate(
        "BrowserIcons",
        "Use a hex color (#RRGGBB), theme color (green, blue, red, cyan, orange, yellow, purple, "
        "magenta, pink, primary-text, secondary-text), or leave empty");
  }
  return {};
}

bool BrowserIconsRegistry::setSlot(BrowserIconId id, const QString &iconName, const QString &colorSpec) {
  if (!validateSlot(iconName, colorSpec).isEmpty()) return false;

  const auto &def = definition(id);
  const QString cleanIcon = iconName.trimmed().toLower();
  const QString rawColor = colorSpec.trimmed();
  const QString lowerColor = rawColor.toLower();

  QString cleanColor;
  if (lowerColor == QLatin1String("default")) {
    cleanColor = QString::fromLatin1(def.defaultColorSpec);
  } else if (lowerColor == QLatin1String("none")) {
    cleanColor.clear();
  } else if (rawColor.startsWith(u'#')) {
    cleanColor = rawColor;
  } else {
    cleanColor = lowerColor;
  }

  auto &slot = m_slots[static_cast<size_t>(id)];
  slot = SlotState{
      .overridden = (cleanIcon != QLatin1StringView(def.defaultIconName) ||
                     cleanColor.compare(QLatin1StringView(def.defaultColorSpec), Qt::CaseInsensitive) != 0),
      .iconName = cleanIcon,
      .colorSpec = cleanColor,
      .color = colorForDef(def, cleanColor),
  };
  ++m_generation;
  return saveToDisk();
}

bool BrowserIconsRegistry::resetSlot(BrowserIconId id) {
  const auto &def = definition(id);
  const QString icon = QString::fromLatin1(def.defaultIconName);
  const QString color = QString::fromLatin1(def.defaultColorSpec);
  m_slots[static_cast<size_t>(id)] = SlotState{
      .overridden = false,
      .iconName = icon,
      .colorSpec = color,
      .color = colorForDef(def, color),
  };
  ++m_generation;
  return saveToDisk();
}

bool BrowserIconsRegistry::resetAll() {
  resetSlotsToDefaults();
  return saveToDisk();
}

} // namespace vicinae::browser_ui

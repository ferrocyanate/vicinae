#include "builtins/browser/browser-shortcuts-view-host.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-permission-guard.hpp"
#include "builtins/browser/browser-prompt-form-view-host.hpp"
#include "builtins/vicinae/builtin-icons-view-host.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include "ui/views/view-utils.hpp"
#include <array>

using namespace vicinae::browser_ui;

namespace {

constexpr std::array<BrowserShortcutViewGroup, 12> kGroupOrder = {
    BrowserShortcutViewGroup::TabsRow,         BrowserShortcutViewGroup::TabsMedia,
    BrowserShortcutViewGroup::CollapsedGroups, BrowserShortcutViewGroup::HubNavigation,
    BrowserShortcutViewGroup::WebSearch,       BrowserShortcutViewGroup::PageInput,
    BrowserShortcutViewGroup::Bookmarks,       BrowserShortcutViewGroup::History,
    BrowserShortcutViewGroup::Downloads,       BrowserShortcutViewGroup::Sessions,
    BrowserShortcutViewGroup::WindowsOverview, BrowserShortcutViewGroup::MediaOverview,
};

constexpr QStringView EDITED_SCOPE_ID = u"edited";
constexpr QStringView ICONS_SCOPE_ID = u"icons_colors";

constexpr std::array<BrowserIconGroup, 3> kIconGroupOrder = {
    BrowserIconGroup::WebSearch,
    BrowserIconGroup::TabsStatus,
    BrowserIconGroup::ViewsAndFallbacks,
};

QString formatDefaultColorLabel(const BrowserIconDef &def) {
  const QString spec = QString::fromLatin1(def.defaultColorSpec);
  if (spec.isEmpty()) {
    return def.dynamicGroupDefault ? QCoreApplication::translate("BrowserIcons", "Group Color")
                                   : QCoreApplication::translate("BrowserIcons", "Default");
  }
  return spec;
}

} // namespace

QString BrowserShortcutsGroupSection::displaySubtitle(const BrowserShortcutRow &item) const {
  if (!item.conflictText.isEmpty()) return item.conflictText;
  if (item.customized) return tr("Customized • Default: %1").arg(item.defaultText);
  return {};
}

AccessoryList BrowserShortcutsGroupSection::displayAccessories(const BrowserShortcutRow &item) const {
  AccessoryList list;
  if (!item.conflictText.isEmpty()) {
    list.push_back({
        .text = tr("Conflict"),
        .color = SemanticColor::Red,
        .tooltip = item.conflictText,
        .fillBackground = true,
    });
  }
  if (item.customized) {
    list.push_back({
        .text = tr("Custom"),
        .color = SemanticColor::Blue,
        .tooltip = tr("Default: %1").arg(item.defaultText),
        .fillBackground = true,
    });
  }
  list.push_back({
      .text = item.shortcut ? item.shortcut->toDisplayString() : tr("Unassigned"),
      .color = item.shortcut ? std::optional<ColorLike>{} : std::optional<ColorLike>{SemanticColor::TextMuted},
      .fillBackground = true,
  });
  return list;
}

std::unique_ptr<ActionPanelState>
BrowserShortcutsGroupSection::buildActionPanel(const BrowserShortcutRow &item) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto *sec = panel->createSection();

  auto *recordAct = new StaticAction(tr("Record Shortcut..."), BuiltinIcon::Keyboard,
                                     [cb = m_callbacks.onRecord, id = item.id](ApplicationContext *) {
                                       if (cb) cb(id);
                                     });
  recordAct->setShortcut(Keyboard::Shortcut::enter());
  sec->addAction(recordAct);

  if (item.customized) {
    auto *resetAct =
        new StaticAction(tr("Reset to Default (%1)").arg(item.defaultText), BuiltinIcon::ArrowCounterClockwise,
                         [cb = m_callbacks.onReset, id = item.id](ApplicationContext *) {
                           if (cb) cb(id);
                         });
    resetAct->setShortcut(Keyboard::Shortcut(Qt::Key_R, Qt::ControlModifier));
    sec->addAction(resetAct);
  }

  if (item.shortcut.has_value()) {
    auto *clearAct = new StaticAction(tr("Unassign Shortcut"), BuiltinIcon::Xmark,
                                      [cb = m_callbacks.onClear, id = item.id](ApplicationContext *) {
                                        if (cb) cb(id);
                                      });
    clearAct->setShortcut(Keyboard::Shortcut(Qt::Key_D, Qt::ControlModifier));
    sec->addAction(clearAct);
  }

  auto *dangerSec = panel->createSection();
  auto *resetAllAct =
      new StaticAction(tr("Reset All Browser Shortcuts to Defaults..."), BuiltinIcon::Trash,
                       [cb = m_callbacks.onResetAll](ApplicationContext *ctx) {
                         if (!ctx) return;
                         ctx->navigation->confirmAlert(
                             tr("Reset all browser shortcuts?"),
                             tr("Every custom shortcut across all browser views will revert to default."),
                             [cb]() {
                               if (cb) cb();
                             });
                       });
  dangerSec->addAction(resetAllAct);

  return panel;
}

QString BrowserIconsSection::displaySubtitle(const BrowserIconRow &item) const {
  if (item.customized) {
    return tr("Customized • Default: %1 • %2").arg(item.defaultIconName, item.defaultDisplayColor);
  }
  return tr("%1 • %2").arg(item.iconName, item.displayColor);
}

AccessoryList BrowserIconsSection::displayAccessories(const BrowserIconRow &item) const {
  AccessoryList list;
  if (item.customized) {
    list.push_back({
        .text = tr("Custom"),
        .color = SemanticColor::Blue,
        .tooltip = tr("Default: %1 • %2").arg(item.defaultIconName, item.defaultDisplayColor),
        .fillBackground = true,
    });
  }
  list.push_back({
      .text = item.iconName,
      .fillBackground = true,
  });
  return list;
}

std::unique_ptr<ActionPanelState>
BrowserIconsSection::buildActionPanel(const BrowserIconRow &item) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto *sec = panel->createSection();

  auto *editAct = new StaticAction(
      tr("Edit Icon & Color..."), BuiltinIcon::Pencil, [item, onUpdated = m_callbacks.onUpdated](ApplicationContext *ctx) {
        if (!ctx) return;
        BrowserPromptConfig cfg{
            .submitLabel = tr("Save Icon & Color"),
            .primaryLabel = tr("Icon Name"),
            .primaryPlaceholder = tr("e.g. globe-01, brush, moon, tack"),
            .primaryInitialValue = item.iconName,
            .primaryInfo = tr("Copy any icon name from \"Search Builtin Icons\" (Default: %1)")
                               .arg(item.defaultIconName),
            .hasSecondary = true,
            .secondaryLabel = tr("Color (Hex or Theme Name)"),
            .secondaryPlaceholder = tr("#FF4D8D, green, blue, pink, or leave empty for default"),
            .secondaryInitialValue = item.colorSpec,
        };
        auto *form = new BrowserPromptFormViewHost(
            std::move(cfg),
            [ctx, id = item.id, label = item.label, onUpdated](const QString &iconName,
                                                               const QString &colorSpec,
                                                               const QString &) -> std::optional<QString> {
              auto *reg = BrowserIconsRegistry::instance();
              if (const QString err = reg->validateSlot(iconName, colorSpec); !err.isEmpty()) { return err; }
              if (!reg->setSlot(id, iconName, colorSpec)) { return tr("Failed to save icon customization"); }
              if (onUpdated) onUpdated(id);
              if (auto *toast = ctx->services->toastService()) {
                toast->success(tr("Updated icon for \"%1\"").arg(label));
              }
              return std::nullopt;
            });
        ctx->navigation->pushView(form);
      });
  editAct->setShortcut(Keyboard::Shortcut::enter());
  sec->addAction(editAct);

  auto *browseAct = new StaticAction(tr("Browse Builtin Icons..."), BuiltinIcon::AppWindowGrid3x3,
                                     [](ApplicationContext *ctx) {
                                       if (ctx) ctx->navigation->pushView(new BuiltinIconsViewHost);
                                     });
  browseAct->setShortcut(Keyboard::Shortcut(Qt::Key_Return, Qt::ShiftModifier));
  sec->addAction(browseAct);

  if (item.customized) {
    auto *resetAct = new StaticAction(
        tr("Reset to Default (%1 • %2)").arg(item.defaultIconName, item.defaultDisplayColor),
        BuiltinIcon::ArrowCounterClockwise, [cb = m_callbacks.onReset, id = item.id](ApplicationContext *) {
          if (cb) cb(id);
        });
    resetAct->setShortcut(Keyboard::Shortcut(Qt::Key_R, Qt::ControlModifier));
    sec->addAction(resetAct);
  }

  auto *dangerSec = panel->createSection();
  auto *resetAllAct = new StaticAction(
      tr("Reset All Browser Icons & Colors..."), BuiltinIcon::Trash,
      [cb = m_callbacks.onResetAll](ApplicationContext *ctx) {
        if (!ctx) return;
        ctx->navigation->confirmAlert(
            tr("Reset all browser icons & colors?"),
            tr("Every customized browser icon and color will revert to its default."),
            [cb]() {
              if (cb) cb();
            });
      });
  dangerSec->addAction(resetAllAct);

  return panel;
}

QUrl BrowserShortcutsViewHost::qmlComponentUrl() const { return qml::componentUrl(u"BrowserShortcutsView"); }

QUrl BrowserShortcutsViewHost::qmlSearchAccessoryUrl() const {
  return qml::componentUrl(u"BrowserScopeFilterAccessory");
}

QVariantMap BrowserShortcutsViewHost::qmlProperties() {
  return {{QStringLiteral("host"), QVariant::fromValue(this)}};
}

void BrowserShortcutsViewHost::initialize() {
  BaseView::initialize();
  initModel();
  buildGroupFilterModel();
}

void BrowserShortcutsViewHost::loadInitialData() { reloadSections(); }

void BrowserShortcutsViewHost::onReactivated() {
  ListViewHost::onReactivated();
  reloadSections();
}

void BrowserShortcutsViewHost::setScopeFilter(const QString &id) {
  const QString next = id.isEmpty() ? QStringLiteral("all") : id;
  if (m_currentScopeId == next) return;
  m_currentScopeId = next;
  emit scopeChanged();
  reloadSections();
}

QVariantList BrowserShortcutsViewHost::shortcutDisplayTokens(int key, int modifiers) const {
  const Keyboard::Shortcut sc(static_cast<Qt::Key>(key), static_cast<Qt::KeyboardModifiers>(modifiers));
  return sc.toDisplayTokens();
}

QString BrowserShortcutsViewHost::validateShortcut(int shortcutId, int key, int modifiers) const {
  if (shortcutId < 0 || shortcutId >= static_cast<int>(BrowserShortcutsRegistry::kCount)) {
    return tr("Unknown shortcut action");
  }
  const Keyboard::Shortcut candidate(static_cast<Qt::Key>(key),
                                     static_cast<Qt::KeyboardModifiers>(modifiers));
  return BrowserShortcutsRegistry::instance()->validateBinding(static_cast<BrowserShortcutId>(shortcutId),
                                                               candidate);
}

void BrowserShortcutsViewHost::setShortcut(int shortcutId, int key, int modifiers) {
  if (shortcutId < 0 || shortcutId >= static_cast<int>(BrowserShortcutsRegistry::kCount)) return;
  const Keyboard::Shortcut sc(static_cast<Qt::Key>(key), static_cast<Qt::KeyboardModifiers>(modifiers));
  const auto id = static_cast<BrowserShortcutId>(shortcutId);
  auto *reg = BrowserShortcutsRegistry::instance();
  if (!reg->setShortcut(id, sc)) {
    if (auto *toast = context()->services->toastService()) {
      toast->failure(reg->validateBinding(id, sc));
    }
    return;
  }
  reloadSections();
  if (auto *toast = context()->services->toastService()) {
    toast->success(tr("Updated \"%1\" to %2")
                       .arg(QLatin1StringView(reg->definition(id).label), sc.toDisplayString()));
  }
}

QString BrowserShortcutsViewHost::emptyTitle() const {
  if (m_currentScopeId == EDITED_SCOPE_ID && searchText().trimmed().isEmpty()) {
    return tr("No edited shortcuts or icons");
  }
  return tr("No matching browser shortcuts");
}

QString BrowserShortcutsViewHost::emptyDescription() const {
  if (m_currentScopeId == EDITED_SCOPE_ID && searchText().trimmed().isEmpty()) {
    return tr("All browser shortcuts and icons match defaults. Pick All Browser Views to edit any action.");
  }
  return tr("Try clearing your search filter or selecting All Browser Views.");
}

void BrowserShortcutsViewHost::buildGroupFilterModel() {
  QVariantList items;
  items.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("all")},
      {QStringLiteral("displayName"), tr("All Browser Views")},
  });
  items.push_back(QVariantMap{
      {QStringLiteral("id"), EDITED_SCOPE_ID.toString()},
      {QStringLiteral("displayName"), tr("Edited Only")},
  });

  for (const auto group : kGroupOrder) {
    items.push_back(QVariantMap{
        {QStringLiteral("id"), BrowserShortcutsRegistry::viewGroupId(group)},
        {QStringLiteral("displayName"), BrowserShortcutsRegistry::viewGroupTitle(group)},
    });
  }

  items.push_back(QVariantMap{
      {QStringLiteral("id"), ICONS_SCOPE_ID.toString()},
      {QStringLiteral("displayName"), tr("Icons & Colors")},
  });

  m_scopeFilterModel.setItems(items);
  emit scopeChanged();
}

void BrowserShortcutsViewHost::reloadSections() {
  auto *reg = BrowserShortcutsRegistry::instance();

  BrowserShortcutsGroupSection::Callbacks cbs{
      .onRecord = [this](BrowserShortcutId id) { emit recordShortcutRequested(static_cast<int>(id)); },
      .onReset =
          [this](BrowserShortcutId id) {
            BrowserShortcutsRegistry::instance()->resetShortcut(id);
            reloadSections();
            if (auto *toast = context()->services->toastService()) { toast->success(tr("Reset to default")); }
          },
      .onClear =
          [this](BrowserShortcutId id) {
            BrowserShortcutsRegistry::instance()->clearShortcut(id);
            reloadSections();
            if (auto *toast = context()->services->toastService()) { toast->success(tr("Shortcut unassigned")); }
          },
      .onResetAll =
          [this]() {
            BrowserShortcutsRegistry::instance()->resetAll();
            reloadSections();
            if (auto *toast = context()->services->toastService()) {
              toast->success(tr("All browser shortcuts reset"));
            }
          },
  };

  const auto defs = reg->definitions();
  const auto *iconReg = BrowserIconsRegistry::instance();
  const auto iconDefs = iconReg->definitions();
  const bool editedOnly = (m_currentScopeId == EDITED_SCOPE_ID);
  const bool showIconsOnly = (m_currentScopeId == ICONS_SCOPE_ID);
  const bool includeIcons = showIconsOnly || editedOnly || (m_currentScopeId == QLatin1String("all"));
  const bool rebuildTopology =
      (editedOnly || (m_sections.empty() && m_iconSections.empty()) || m_attachedScopeId != m_currentScopeId);

  BrowserIconsSection::Callbacks iconCbs{
      .onUpdated = [this](BrowserIconId) { reloadSections(); },
      .onReset =
          [this](BrowserIconId id) {
            BrowserIconsRegistry::instance()->resetSlot(id);
            reloadSections();
            if (auto *toast = context()->services->toastService()) {
              toast->success(tr("Reset icon & color to default"));
            }
          },
      .onResetAll =
          [this]() {
            BrowserIconsRegistry::instance()->resetAll();
            reloadSections();
            if (auto *toast = context()->services->toastService()) {
              toast->success(tr("All browser icons & colors reset"));
            }
          },
  };

  if (rebuildTopology) {
    model()->clearSources();
    m_sections.clear();
    m_iconSections.clear();
    m_attachedScopeId = m_currentScopeId;
  }

  size_t secIdx = 0;
  if (!showIconsOnly) {
    for (const auto group : kGroupOrder) {
      if (!editedOnly && m_currentScopeId != QLatin1String("all") &&
          BrowserShortcutsRegistry::viewGroupId(group) != m_currentScopeId) {
        continue;
      }

      const QString gTitle = BrowserShortcutsRegistry::viewGroupTitle(group);
      std::vector<BrowserShortcutRow> rows;
      for (const auto &def : defs) {
        if (def.group != group) continue;
        if (editedOnly && !reg->isCustomized(def.id)) continue;
        const auto current = reg->shortcutFor(def.id);
        rows.push_back({
            .id = def.id,
            .keyName = QString::fromLatin1(def.key),
            .label = QString::fromLatin1(def.label),
            .groupTitle = gTitle,
            .shortcutText = current ? current->toDisplayString() : tr("Unassigned"),
            .defaultText = def.defaultShortcut.isValid() ? def.defaultShortcut.toDisplayString()
                                                         : tr("Unassigned"),
            .conflictText = reg->currentConflictText(def.id),
            .customized = reg->isCustomized(def.id),
            .icon = def.icon,
            .shortcut = current,
        });
      }

      if (rows.empty()) continue;
      if (rebuildTopology) {
        auto sec = std::make_unique<BrowserShortcutsGroupSection>(gTitle, cbs);
        sec->setItems(std::move(rows), false);
        model()->addSource(sec.get());
        m_sections.emplace_back(std::move(sec));
      } else if (secIdx < m_sections.size()) {
        m_sections[secIdx]->setItems(std::move(rows), true);
      }
      ++secIdx;
    }
  }

  size_t iconSecIdx = 0;
  if (includeIcons) {
    for (const auto group : kIconGroupOrder) {
      const QString gTitle = BrowserIconsRegistry::groupTitle(group);
      std::vector<BrowserIconRow> rows;
      for (const auto &def : iconDefs) {
        if (def.group != group) continue;
        if (editedOnly && !iconReg->isCustomized(def.id)) continue;
        rows.push_back({
            .id = def.id,
            .keyName = QString::fromLatin1(def.key),
            .label = QString::fromLatin1(def.label),
            .groupTitle = gTitle,
            .iconName = iconReg->iconNameFor(def.id),
            .defaultIconName = QString::fromLatin1(def.defaultIconName),
            .colorSpec = iconReg->colorSpecFor(def.id),
            .displayColor = iconReg->displayColorFor(def.id),
            .defaultDisplayColor = formatDefaultColorLabel(def),
            .customized = iconReg->isCustomized(def.id),
            .previewImage = browserIconImage(def.id, true),
        });
      }

      if (rows.empty()) continue;
      if (rebuildTopology) {
        auto sec = std::make_unique<BrowserIconsSection>(gTitle, iconCbs);
        sec->setItems(std::move(rows), false);
        model()->addSource(sec.get());
        m_iconSections.emplace_back(std::move(sec));
      } else if (iconSecIdx < m_iconSections.size()) {
        m_iconSections[iconSecIdx]->setItems(std::move(rows), true);
      }
      ++iconSecIdx;
    }
  }

  if (rebuildTopology) { ListViewHost::textChanged(searchText()); }
}

#pragma once
#include <QtQml/qqmlregistration.h>
#include "builtins/browser/browser-icons-registry.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "ui/quick/completion-model.hpp"
#include "ui/views/fuzzy-section.hpp"
#include "ui/views/list-view-host.hpp"
#include <QCoreApplication>
#include <QString>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

struct BrowserShortcutRow {
  vicinae::browser_ui::BrowserShortcutId id;
  QString keyName;
  QString label;
  QString groupTitle;
  QString shortcutText;
  QString defaultText;
  QString conflictText;
  bool customized = false;
  BuiltinIcon icon = BuiltinIcon::Keyboard;
  std::optional<Keyboard::Shortcut> shortcut;
};

template <> struct fuzzy::FuzzySearchable<BrowserShortcutRow> {
  static fuzzy::Match score(const BrowserShortcutRow &item, const fuzzy::Query &query) {
    return fuzzy::scoreWeighted({{item.label.toStdString(), 1.0},
                                 {item.shortcutText.toStdString(), 0.8},
                                 {item.groupTitle.toStdString(), 0.6},
                                 {item.keyName.toStdString(), 0.4}},
                                query);
  }
};

class BrowserShortcutsGroupSection : public FuzzySection<BrowserShortcutRow> {
  Q_DECLARE_TR_FUNCTIONS(BrowserShortcutsGroupSection)

public:
  struct Callbacks {
    std::function<void(vicinae::browser_ui::BrowserShortcutId)> onRecord;
    std::function<void(vicinae::browser_ui::BrowserShortcutId)> onReset;
    std::function<void(vicinae::browser_ui::BrowserShortcutId)> onClear;
    std::function<void()> onResetAll;
  };

  BrowserShortcutsGroupSection(QString title, Callbacks callbacks)
      : m_title(std::move(title)), m_callbacks(std::move(callbacks)) {}

  QString sectionName() const override { return QStringLiteral("%1 ({count})").arg(m_title); }

protected:
  QString displayId(const BrowserShortcutRow &item) const override { return item.keyName; }
  QString displayTitle(const BrowserShortcutRow &item) const override { return item.label; }
  QString displaySubtitle(const BrowserShortcutRow &item) const override;
  std::optional<ImageURL> displayIcon(const BrowserShortcutRow &item) const override {
    return ImageURL(item.icon).setMask(OmniPainter::RoundedRectangleMask);
  }
  AccessoryList displayAccessories(const BrowserShortcutRow &item) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserShortcutRow &item) const override;

private:
  QString m_title;
  Callbacks m_callbacks;
};

struct BrowserIconRow {
  vicinae::browser_ui::BrowserIconId id;
  QString keyName;
  QString label;
  QString groupTitle;
  QString iconName;
  QString defaultIconName;
  QString colorSpec;
  QString displayColor;
  QString defaultDisplayColor;
  bool customized = false;
  ImageURL previewImage;
};

template <> struct fuzzy::FuzzySearchable<BrowserIconRow> {
  static fuzzy::Match score(const BrowserIconRow &item, const fuzzy::Query &query) {
    return fuzzy::scoreWeighted({{item.label.toStdString(), 1.0},
                                 {item.iconName.toStdString(), 0.8},
                                 {item.displayColor.toStdString(), 0.7},
                                 {item.groupTitle.toStdString(), 0.5},
                                 {item.keyName.toStdString(), 0.4}},
                                query);
  }
};

class BrowserIconsSection : public FuzzySection<BrowserIconRow> {
  Q_DECLARE_TR_FUNCTIONS(BrowserIconsSection)

public:
  struct Callbacks {
    std::function<void(vicinae::browser_ui::BrowserIconId)> onUpdated;
    std::function<void(vicinae::browser_ui::BrowserIconId)> onReset;
    std::function<void()> onResetAll;
  };

  BrowserIconsSection(QString title, Callbacks callbacks)
      : m_title(std::move(title)), m_callbacks(std::move(callbacks)) {}

  QString sectionName() const override { return QStringLiteral("%1 ({count})").arg(m_title); }

protected:
  QString displayId(const BrowserIconRow &item) const override { return item.keyName; }
  QString displayTitle(const BrowserIconRow &item) const override { return item.label; }
  QString displaySubtitle(const BrowserIconRow &item) const override;
  std::optional<ImageURL> displayIcon(const BrowserIconRow &item) const override { return item.previewImage; }
  AccessoryList displayAccessories(const BrowserIconRow &item) const override;
  std::unique_ptr<ActionPanelState> buildActionPanel(const BrowserIconRow &item) const override;

private:
  QString m_title;
  Callbacks m_callbacks;
};

class BrowserShortcutsViewHost : public ListViewHost {
  Q_OBJECT
  QML_NAMED_ELEMENT(BrowserShortcutsViewHost)
  QML_UNCREATABLE("")
  Q_PROPERTY(CompletionModel *scopeFilterModel READ scopeFilterModel CONSTANT)
  Q_PROPERTY(QString currentScopeId READ currentScopeId NOTIFY scopeChanged)
  Q_PROPERTY(bool showScopeAccessory READ showScopeAccessory CONSTANT)
  Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY scopeChanged)
  Q_PROPERTY(QString emptyDescription READ emptyDescription NOTIFY scopeChanged)

signals:
  void scopeChanged();
  void recordShortcutRequested(int shortcutId);

public:
  QString initialNavigationTitle() const override { return tr("Configure Browser Shortcuts"); }
  ImageURL initialNavigationIcon() const override {
    return ImageURL(BuiltinIcon::Keyboard).setBackgroundTint(SemanticColor::Red);
  }
  QString initialSearchPlaceholderText() const override {
    return tr("Search browser shortcuts, icons, or colors...");
  }

  QUrl qmlComponentUrl() const override;
  QUrl qmlSearchAccessoryUrl() const override;
  QVariantMap qmlProperties() override;
  void initialize() override;
  void loadInitialData() override;
  void onReactivated() override;

  CompletionModel *scopeFilterModel() { return &m_scopeFilterModel; }
  QString currentScopeId() const { return m_currentScopeId; }
  bool showScopeAccessory() const { return true; }
  QString emptyTitle() const;
  QString emptyDescription() const;

  Q_INVOKABLE void setScopeFilter(const QString &id);
  Q_INVOKABLE QVariantList shortcutDisplayTokens(int key, int modifiers) const;
  Q_INVOKABLE QString validateShortcut(int shortcutId, int key, int modifiers) const;
  Q_INVOKABLE void setShortcut(int shortcutId, int key, int modifiers);

private:
  void buildGroupFilterModel();
  void reloadSections();

  CompletionModel m_scopeFilterModel{this};
  QString m_currentScopeId = QStringLiteral("all");
  QString m_attachedScopeId;
  std::vector<std::unique_ptr<BrowserShortcutsGroupSection>> m_sections;
  std::vector<std::unique_ptr<BrowserIconsSection>> m_iconSections;
};

#pragma once
#include "builtins/browser/browser-preferences.hpp"
#include "command/typed-command.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "theme/colors.hpp"
#include "ui/image/url.hpp"
#include <QCoreApplication>

class BrowserExtension : public TypedCommandRepository<vicinae::browser::BrowserPreferences> {
  Q_DECLARE_TR_FUNCTIONS(BrowserExtension)

  QString id() const override { return "browser-extension"; }
  QString displayName() const override { return tr("Browser Extension"); }
  QString description() const override {
    return tr("Unified browser tab switcher, web & Lucky search, bookmarks, history, downloads, and media "
              "controls.");
  }
  ImageURL iconUrl() const override {
    return ImageURL(BuiltinIcon::Globe01).setBackgroundTint(SemanticColor::Red);
  }

public:
  BrowserExtension();

  void initialized(const vicinae::browser::BrowserPreferences &preferences) const override;
  void preferencesChanged(const vicinae::browser::BrowserPreferences &preferences) const override;
};

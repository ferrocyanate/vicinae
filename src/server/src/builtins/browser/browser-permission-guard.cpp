#include "builtins/browser/browser-permission-guard.hpp"
#include "actions/app-actions.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include "ui/views/view-utils.hpp"
#include <QCoreApplication>
#include <QUrl>
#include <utility>

namespace vicinae::browser_ui {

using Access = BrowserExtensionService::PermissionAccess;

QString permissionEmptyTitle(Access access, const PermissionStrings &cfg) {
  switch (access) {
  case Access::NeedsPermission:
    return cfg.needsPermissionTitle;
  case Access::NeedsUpdate:
    return cfg.needsUpdateTitle;
  case Access::NoBrowser:
    return cfg.noBrowserTitle;
  case Access::Granted:
    break;
  }
  return {};
}

QString permissionEmptyDescription(Access access, const PermissionStrings &cfg) {
  switch (access) {
  case Access::NeedsPermission:
    return cfg.needsPermissionDesc;
  case Access::NeedsUpdate:
    return cfg.needsUpdateDesc;
  case Access::NoBrowser:
    return cfg.noBrowserDesc;
  case Access::Granted:
    break;
  }
  return {};
}

ImageUrl permissionEmptyIcon(Access access, const PermissionStrings &cfg) {
  switch (access) {
  case Access::NeedsPermission:
    return ImageUrl(ImageURL(BuiltinIcon::Lock).setFill(SemanticColor::Orange));
  case Access::NeedsUpdate:
    return ImageUrl(ImageURL(cfg.featureIcon).setFill(SemanticColor::Orange));
  case Access::NoBrowser:
    return ImageUrl(ImageURL(BuiltinIcon::Link).setFill(SemanticColor::Red));
  case Access::Granted:
    break;
  }
  return {};
}

std::unique_ptr<ActionPanelState> buildPermissionEmptyActions(ApplicationContext *ctx, Access access,
                                                              std::string_view permission,
                                                              std::string_view browserId) {
  if (!ctx || access == Access::Granted) return nullptr;

  auto panel = std::make_unique<ListActionPanelState>();
  auto section = panel->createSection();

  if (access == Access::NeedsPermission) {
    const auto browsers = ctx->services->browserExtension()->browsers();
    bool first = true;
    const std::string permStr{permission};

    for (const auto &browser : browsers) {
      if (!browserId.empty() && browser.id != browserId) continue;
      if (!browser.canRequestPermission(permission) || browser.hasPermission(permission)) continue;

      auto allow = new StaticAction(
          QCoreApplication::translate("BrowserPermission", "Allow in %1")
              .arg(QString::fromStdString(browser.name)),
          BuiltinIcon::Lock, [id = browser.id, permStr](ApplicationContext *appCtx) {
            appCtx->services->browserExtension()
                ->requestPermission(id, permStr)
                .then(appCtx->navigation.get(), [appCtx](const std::expected<void, std::string> &result) {
                  if (!result) {
                    appCtx->services->toastService()->failure(
                        QCoreApplication::translate("BrowserPermission", "Failed to request access: %1")
                            .arg(QString::fromStdString(result.error())));
                    return;
                  }
                  appCtx->navigation->showHud(
                      QCoreApplication::translate("BrowserPermission", "Check your browser to allow access"));
                });
          });

      if (std::exchange(first, false)) allow->setShortcut(Keyboard::Shortcut::enter());
      section->addAction(allow);
    }

    return panel;
  }

  auto docs = new OpenInBrowserAction(QUrl("https://docs.vicinae.com/browser-extension"),
                                      QCoreApplication::translate("BrowserPermission", "Open documentation"));
  docs->setShortcut(Keyboard::Shortcut::enter());
  section->addAction(docs);
  return panel;
}

SemanticColor tabGroupSemanticColor(std::string_view colorName) {
  if (colorName == "blue") return SemanticColor::Blue;
  if (colorName == "red") return SemanticColor::Red;
  if (colorName == "yellow") return SemanticColor::Yellow;
  if (colorName == "green") return SemanticColor::Green;
  if (colorName == "pink") return SemanticColor::Magenta;
  if (colorName == "purple") return SemanticColor::Purple;
  if (colorName == "cyan") return SemanticColor::Cyan;
  if (colorName == "orange") return SemanticColor::Orange;
  return SemanticColor::Foreground;
}

QVariantList tabGroupColorItems() {
  struct Entry {
    const char *id;
    const char *label;
    SemanticColor color;
  };
  static constexpr Entry kEntries[] = {
      {"blue", "Blue", SemanticColor::Blue},       {"cyan", "Cyan", SemanticColor::Cyan},
      {"green", "Green", SemanticColor::Green},    {"yellow", "Yellow", SemanticColor::Yellow},
      {"orange", "Orange", SemanticColor::Orange}, {"red", "Red", SemanticColor::Red},
      {"pink", "Pink", SemanticColor::Magenta},    {"purple", "Purple", SemanticColor::Purple},
      {"grey", "Grey", SemanticColor::Foreground},
  };

  QVariantList list;
  for (const auto &entry : kEntries) {
    list.emplace_back(QVariantMap{
        {QStringLiteral("id"), QString::fromLatin1(entry.id)},
        {QStringLiteral("displayName"), QString::fromLatin1(entry.label)},
        {QStringLiteral("iconSource"), qml::imageSourceFor(ImageURL(BuiltinIcon::Tag).setFill(entry.color))},
    });
  }
  return list;
}

} // namespace vicinae::browser_ui

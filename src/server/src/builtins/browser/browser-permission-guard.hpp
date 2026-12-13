#pragma once
#include <QString>
#include <memory>
#include <string_view>
#include "services/browser-extension-service.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "ui/image/image-url.hpp"

class ActionPanelState;
class ApplicationContext;

namespace vicinae::browser_ui {

struct PermissionStrings {
  std::string_view permission;
  QString needsPermissionTitle;
  QString needsPermissionDesc;
  QString needsUpdateTitle;
  QString needsUpdateDesc;
  QString noBrowserTitle;
  QString noBrowserDesc;
  BuiltinIcon featureIcon = BuiltinIcon::Link;
};

QString permissionEmptyTitle(BrowserExtensionService::PermissionAccess access, const PermissionStrings &cfg);
QString permissionEmptyDescription(BrowserExtensionService::PermissionAccess access,
                                   const PermissionStrings &cfg);
ImageUrl permissionEmptyIcon(BrowserExtensionService::PermissionAccess access, const PermissionStrings &cfg);
std::unique_ptr<ActionPanelState>
buildPermissionEmptyActions(ApplicationContext *ctx, BrowserExtensionService::PermissionAccess access,
                            std::string_view permission, std::string_view browserId = {});

SemanticColor tabGroupSemanticColor(std::string_view colorName);
QVariantList tabGroupColorItems();

} // namespace vicinae::browser_ui

#pragma once
#include "builtins/browser/browser-hub-actions.hpp"
#include "services/browser-extension-service.hpp"
#include <optional>
#include <string>

class ToastService;

namespace vicinae::browser_ui {

/**
 * Resolves Google "I'm Feeling Lucky" redirect responses (/url?q= or Redirect Notice)
 * before opening the destination URL in the connected browser, falling back cleanly
 * to opening luckyUrl on network timeout or block.
 */
void resolveAndOpenGoogleLucky(
    BrowserExtensionService *service, ToastService *toast, std::string browserId,
    std::optional<int> windowId, const std::string &luckyUrl, UrlOpenTarget target,
    std::optional<BrowserExtensionService::BrowserTab> targetTab = std::nullopt);

} // namespace vicinae::browser_ui

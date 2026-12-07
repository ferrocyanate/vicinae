#pragma once
#include "builtins/browser/browser-hub-actions.hpp"
#include "services/browser-extension-service.hpp"
#include <optional>
#include <string>

class ToastService;

namespace vicinae::browser_ui {

/**
 * Pre-warms TLS sockets for Lucky resolution when entering Web Search.
 */
void prewarmGoogleLucky(BrowserExtensionService *service = nullptr);

/**
 * Schedules or cancels a circuit-broken, settled (250ms) speculative prefetch
 * based on whether rawQuery is currently a leading-space Lucky query.
 */
void updateGoogleLuckyQueryPrefetch(BrowserExtensionService *service, const std::string &browserId,
                                    const QString &rawQuery);

void cancelGoogleLuckyPrefetch();

/**
 * Resolves Google "I'm Feeling Lucky" via:
 *   1. Bounded 10-minute LRU cache (0ms),
 *   2. Connected Chromium extension HTTP/3 stack (webRequest.onBeforeRedirect),
 *   3. Poison-proof stateless HTTP/1.1 Qt fallback without cookie carryover.
 */
void resolveAndOpenGoogleLucky(
    BrowserExtensionService *service, ToastService *toast, std::string browserId,
    std::optional<int> windowId, const std::string &luckyUrl, UrlOpenTarget target,
    std::optional<BrowserExtensionService::BrowserTab> targetTab = std::nullopt);

} // namespace vicinae::browser_ui

#pragma once
#include <QCoreApplication>
#include <functional>
#include <memory>
#include <optional>
#include "services/browser-extension-service.hpp"

class ActionPanelState;
class ApplicationContext;

struct BrowserTabActionOptions {
  std::optional<BrowserExtensionService::BrowserMediaItem> media;
  std::optional<BrowserExtensionService::BrowserWindow> window;
  std::function<void()> onToggleCollapseGroups;
  std::function<void()> onAfterTabAction;
  std::function<void(ActionPanelState *)> appendHubNavActions;
};

struct BrowserTabActionGenerator {
  Q_DECLARE_TR_FUNCTIONS(BrowserTabActionGenerator)

public:
  static std::unique_ptr<ActionPanelState> generate(const ApplicationContext *ctx,
                                                    const BrowserExtensionService::BrowserTab &tab,
                                                    const BrowserTabActionOptions &options = {});
};

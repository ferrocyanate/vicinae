#include "builtins/browser/browser-history-model.hpp"
#include "actions/app-actions.hpp"
#include "actions/clipboard-actions.hpp"
#include "actions/shortcut-actions.hpp"
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action-panel-state.hpp"
#include <QDateTime>
#include <chrono>

QString BrowserHistorySection::displayId(const BrowserHistoryItem &item) const {
  return QString::fromStdString(item.uniqueId());
}

QString BrowserHistorySection::displayTitle(const BrowserHistoryItem &item) const {
  if (item.title.empty()) return item.host();
  return QString::fromStdString(item.title);
}

QString BrowserHistorySection::displaySubtitle(const BrowserHistoryItem &item) const { return item.host(); }

std::optional<ImageURL> BrowserHistorySection::displayIcon(const BrowserHistoryItem &item) const {
  return item.icon();
}

AccessoryList BrowserHistorySection::displayAccessories(const BrowserHistoryItem &item) const {
  if (item.typedCount.value_or(0) > 0) { return {{.text = tr("Typed %1×").arg(*item.typedCount)}}; }
  return {};
}

static void addClearRangeAction(ActionPanelSectionState *dangerSection, const QString &label,
                                const std::string &browserId, qint64 windowMs,
                                vicinae::browser_ui::BrowserShortcutId shortcutId) {
  auto *act =
      new StaticAction(label, BuiltinIcon::Clock, [label, browserId, windowMs](ApplicationContext *ctx) {
        const auto browser = ctx->services->browserExtension()->browser(browserId);
        if (!browser) {
          ctx->services->toastService()->failure(
              QCoreApplication::translate("BrowserHistorySection", "Browser is no longer connected"));
          return;
        }
        const auto nowMs = static_cast<double>(QDateTime::currentMSecsSinceEpoch());
        const double startMs = std::max(0.0, nowMs - static_cast<double>(windowMs));
        const auto toast = ctx->services->toastService();
        ctx->services->browserExtension()
            ->clearHistoryRange(browserId, startMs, nowMs)
            .then(toast, [toast, label](const std::expected<void, std::string> &res) {
              if (!res) {
                toast->failure(QCoreApplication::translate("BrowserHistorySection", "Failed: %1")
                                   .arg(QString::fromStdString(res.error())));
              } else {
                toast->success(label);
              }
            });
      });
  vicinae::browser_ui::BrowserShortcutsRegistry::instance()->apply(act, shortcutId);
  dangerSection->addAction(act);
}

std::unique_ptr<ActionPanelState>
BrowserHistorySection::buildActionPanel(const BrowserHistoryItem &item) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto section = panel->createSection();
  const QString rawUrl = QString::fromStdString(item.url);
  const QString cleanUrl = QString::fromStdString(vicinae::browser::stripTrackingParams(item.url));
  const QString title = QString::fromStdString(item.title);

  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  auto open = new StaticAction(tr("Open in New Tab"), BuiltinIcon::Globe01, [item](ApplicationContext *ctx) {
    const auto &prefs = ctx->services->browserExtension()->preferences();
    const auto target = prefs.openInBackground ? vicinae::browser_ui::UrlOpenTarget::Background
                                               : vicinae::browser_ui::UrlOpenTarget::NewTab;
    vicinae::browser_ui::openUrlInConnectedBrowser(ctx, item.browserId, std::nullopt, item.url, target);
  });
  reg->apply(open, SId::HistoryOpenNewTab);

  auto openCurrent = new StaticAction(
      tr("Open in Current Active Tab"), BuiltinIcon::ArrowRight, [item](ApplicationContext *ctx) {
        vicinae::browser_ui::openUrlInConnectedBrowser(ctx, item.browserId, std::nullopt, item.url,
                                                       vicinae::browser_ui::UrlOpenTarget::CurrentTab);
      });
  reg->apply(openCurrent, SId::HistoryOpenCurrentTab);

  auto openBg = new StaticAction(
      tr("Open in Background"), BuiltinIcon::AppWindowSidebarLeft, [item](ApplicationContext *ctx) {
        vicinae::browser_ui::openUrlInConnectedBrowser(ctx, item.browserId, std::nullopt, item.url,
                                                       vicinae::browser_ui::UrlOpenTarget::Background);
      });
  reg->apply(openBg, SId::HistoryOpenBackground);

  auto openPopup = new StaticAction(
      tr("Open in Focus Popup Window"), BuiltinIcon::FloatingWindow, [item](ApplicationContext *ctx) {
        vicinae::browser_ui::openUrlInConnectedBrowser(ctx, item.browserId, std::nullopt, item.url,
                                                       vicinae::browser_ui::UrlOpenTarget::FocusPopup);
      });
  reg->apply(openPopup, SId::HistoryOpenPopup);

  auto copyClean = new CopyToClipboardAction(Clipboard::Text(cleanUrl), tr("Copy Clean URL"));
  reg->apply(copyClean, SId::HistoryCopyUrl);

  auto copyMd =
      new CopyToClipboardAction(Clipboard::Text(QString::fromStdString(
                                    vicinae::browser::formatMarkdownLink(item.title, item.url, true))),
                                tr("Copy Markdown Link"), {}, BuiltinIcon::BlankDocument);
  reg->apply(copyMd, SId::HistoryCopyMarkdown);

  auto copyTitle = new CopyToClipboardAction(Clipboard::Text(title), tr("Copy Title"));
  reg->apply(copyTitle, SId::HistoryCopyTitle);

  auto convertToShortcut =
      new CreateShortcutAction({.link = rawUrl, .name = title}, tr("Convert to Shortcut"),
                               ImageURL(BuiltinIcon::ArrowsContract).setBackgroundTint(SemanticColor::Red));
  reg->apply(convertToShortcut, SId::HistoryConvertShortcut);

  auto toggleDetail = new StaticAction(m_detailVisible ? tr("Hide Details") : tr("Show Details"),
                                       BuiltinIcon::AppWindowSidebarRight, m_onToggleDetail);
  reg->apply(toggleDetail, SId::HistoryToggleDetail);

  auto remove =
      new StaticAction(tr("Delete URL from History"), BuiltinIcon::Trash, [item](ApplicationContext *ctx) {
        ctx->navigation->confirmAlert(
            tr("Delete from history?"),
            tr("Every visit to %1 will be removed from your browser history. This cannot be undone.")
                .arg(QString::fromStdString(item.url)),
            [ctx, item]() {
              const auto toast = ctx->services->toastService();
              ctx->services->browserExtension()->removeHistoryUrl(item).then(
                  toast, [toast](const std::expected<void, std::string> &result) {
                    if (!result) {
                      toast->failure(tr("Failed to delete from history: %1")
                                         .arg(QString::fromStdString(result.error())));
                      return;
                    }
                    toast->success(tr("Deleted from history"));
                  });
            });
      });
  reg->apply(remove, SId::HistoryDeleteUrl);

  auto clearAll = new StaticAction(
      tr("Clear All Browser History"), BuiltinIcon::Trash,
      [browserId = item.browserId](ApplicationContext *ctx) {
        const auto browser = ctx->services->browserExtension()->browser(browserId);
        if (!browser) {
          ctx->services->toastService()->failure(tr("Browser is no longer connected"));
          return;
        }
        const auto name = QString::fromStdString(browser->name);
        ctx->navigation->confirmAlert(
            tr("Clear all %1 history?").arg(name),
            tr("Your entire browsing history in %1 will be deleted. This cannot be undone.").arg(name),
            [ctx, browserId]() {
              const auto toast = ctx->services->toastService();
              ctx->services->browserExtension()->clearHistory(browserId).then(
                  toast, [toast](const std::expected<void, std::string> &result) {
                    if (!result) {
                      toast->failure(
                          tr("Failed to clear history: %1").arg(QString::fromStdString(result.error())));
                      return;
                    }
                    toast->success(tr("History cleared"));
                  });
            });
      });

  reg->apply(clearAll, SId::HistoryClearAll);

  section->addAction(open);
  section->addAction(openCurrent);
  section->addAction(openBg);
  section->addAction(openPopup);
  section->addAction(toggleDetail);
  section->addAction(copyClean);
  if (cleanUrl != rawUrl) {
    auto *copyRaw = new CopyToClipboardAction(Clipboard::Text(rawUrl), tr("Copy Raw URL"));
    reg->apply(copyRaw, SId::HistoryCopyRawUrl);
    section->addAction(copyRaw);
  }
  section->addAction(copyMd);
  section->addAction(copyTitle);
  section->addAction(convertToShortcut);

  auto dangerSection = panel->createSection();
  dangerSection->addAction(remove);
  addClearRangeAction(dangerSection, tr("Clear Last Hour"), item.browserId, 3600LL * 1000LL,
                      SId::HistoryClearLastHour);
  addClearRangeAction(dangerSection, tr("Clear Last 24 Hours"), item.browserId, 24LL * 3600LL * 1000LL,
                      SId::HistoryClearLast24Hours);
  addClearRangeAction(dangerSection, tr("Clear Last 7 Days"), item.browserId, 7LL * 24LL * 3600LL * 1000LL,
                      SId::HistoryClearLast7Days);
  dangerSection->addAction(clearAll);

  return panel;
}

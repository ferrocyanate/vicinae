#include "builtins/browser/browser-downloads-view-host.hpp"
#include "actions/clipboard-actions.hpp"
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-icons-ui.hpp"
#include "builtins/browser/browser-permission-guard.hpp"
#include "builtins/browser/browser-prompt-form-view-host.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "common/context.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/app-service/app-service.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include "ui/views/view-utils.hpp"
#include <cmath>
#include <filesystem>

using namespace vicinae::browser;

namespace {

constexpr QStringView DETAIL_STORAGE_KEY = u"showDetail";

const vicinae::browser_ui::PermissionStrings &permissionCfg() {
  static const vicinae::browser_ui::PermissionStrings cfg{
      .permission = BrowserExtensionService::DOWNLOADS_PERMISSION,
      .needsPermissionTitle =
          QCoreApplication::translate("BrowserDownloadsViewHost", "Downloads access needed"),
      .needsPermissionDesc = QCoreApplication::translate(
          "BrowserDownloadsViewHost",
          "Allow the Vicinae browser extension to manage and reveal your browser downloads."),
      .needsUpdateTitle =
          QCoreApplication::translate("BrowserDownloadsViewHost", "Browser extension update needed"),
      .needsUpdateDesc = QCoreApplication::translate(
          "BrowserDownloadsViewHost", "Update the Vicinae browser extension to view downloads."),
      .noBrowserTitle = QCoreApplication::translate("BrowserDownloadsViewHost", "No browser connected"),
      .noBrowserDesc = QCoreApplication::translate(
          "BrowserDownloadsViewHost",
          "Connect a Chromium browser with the Vicinae extension to view downloads."),
      .featureIcon = BuiltinIcon::Download,
  };
  return cfg;
}

} // namespace

QString BrowserDownloadsSection::displayId(const BrowserDownload &item) const {
  return QString::fromStdString(item.uniqueId());
}

QString BrowserDownloadsSection::displayTitle(const BrowserDownload &item) const { return item.baseName(); }

QString BrowserDownloadsSection::displaySubtitle(const BrowserDownload &item) const { return item.host(); }

std::optional<ImageURL> BrowserDownloadsSection::displayIcon(const BrowserDownload &) const {
  return vicinae::browser_ui::browserIconImage(vicinae::browser_ui::BrowserIconId::DownloadItem, true);
}

AccessoryList BrowserDownloadsSection::displayAccessories(const BrowserDownload &item) const {
  AccessoryList list;
  if (item.state == "in_progress") {
    QString label = item.paused ? tr("Paused") : tr("Downloading");
    if (item.totalBytes > 0) {
      const int pct = static_cast<int>(std::llround((item.bytesReceived / item.totalBytes) * 100.0));
      label += QStringLiteral(" %1%").arg(pct);
    } else {
      label += QStringLiteral(" %1").arg(QString::fromStdString(formatBytes(item.bytesReceived)));
    }
    list.push_back({.text = label,
                    .color = item.paused ? SemanticColor::Orange : SemanticColor::Blue,
                    .fillBackground = true});
  } else if (item.state == "interrupted") {
    list.push_back({.text = tr("Interrupted"), .color = SemanticColor::Red, .fillBackground = true});
  } else {
    const QString size = item.totalBytes >= 0 ? QString::fromStdString(formatBytes(item.totalBytes))
                                              : QString::fromStdString(formatBytes(item.bytesReceived));
    list.push_back({.text = item.exists ? size : tr("Missing • %1").arg(size)});
  }
  return list;
}

std::unique_ptr<ActionPanelState>
BrowserDownloadsSection::buildActionPanel(const BrowserDownload &item) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto sec = panel->createSection();
  const bool inProgress = item.state == "in_progress";
  const bool complete = item.state == "complete";

  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  if (!item.filename.empty()) {
    auto reveal =
        new StaticAction(tr("Show in File Manager"), BuiltinIcon::Folder, [item](ApplicationContext *ctx) {
          const std::filesystem::path p(item.filename);
          if (ctx->services->appDb() && ctx->services->appDb()->showInFileBrowser(p, true)) {
            ctx->navigation->closeWindow({.clearRootSearch = true});
            return;
          }
          const auto toast = ctx->services->toastService();
          ctx->services->browserExtension()->showDownload(item).then(
              toast, vicinae::browser_ui::makeToastCallback(toast, tr("Failed to reveal download")));
        });
    reg->apply(reveal, SId::DownloadsRevealFile);
    sec->addAction(reveal);
  }

  if (inProgress) {
    if (item.paused && item.canResume) {
      auto *resumeAct =
          new StaticAction(tr("Resume Download"), BuiltinIcon::Play, [item](ApplicationContext *ctx) {
            const auto toast = ctx->services->toastService();
            ctx->services->browserExtension()->resumeDownload(item).then(
                toast, vicinae::browser_ui::makeToastCallback(toast, {}, tr("Download resumed")));
          });
      reg->apply(resumeAct, SId::DownloadsResume);
      sec->addAction(resumeAct);
    } else if (!item.paused) {
      auto *pauseAct =
          new StaticAction(tr("Pause Download"), BuiltinIcon::Pause, [item](ApplicationContext *ctx) {
            const auto toast = ctx->services->toastService();
            ctx->services->browserExtension()->pauseDownload(item).then(
                toast, vicinae::browser_ui::makeToastCallback(toast, {}, tr("Download paused")));
          });
      reg->apply(pauseAct, SId::DownloadsPause);
      sec->addAction(pauseAct);
    }
    auto *cancelAct =
        new StaticAction(tr("Cancel Download"), BuiltinIcon::Xmark, [item](ApplicationContext *ctx) {
          const auto toast = ctx->services->toastService();
          ctx->services->browserExtension()->cancelDownload(item).then(
              toast, vicinae::browser_ui::makeToastCallback(toast, {}, tr("Download cancelled")));
        });
    reg->apply(cancelAct, SId::DownloadsCancel);
    sec->addAction(cancelAct);
  }

  if (complete && item.exists && !item.filename.empty()) {
    auto rename =
        new StaticAction(tr("Rename File on Disk..."), BuiltinIcon::Pencil, [item](ApplicationContext *ctx) {
          const std::filesystem::path oldPath(item.filename);
          BrowserPromptConfig cfg{
              .submitLabel = tr("Rename"),
              .primaryLabel = tr("Filename"),
              .primaryInitialValue = QString::fromStdString(oldPath.filename().string()),
              .primaryInfo = tr("Directory: %1").arg(QString::fromStdString(oldPath.parent_path().string())),
          };
          auto *form = new BrowserPromptFormViewHost(
              std::move(cfg),
              [ctx, oldPath](const QString &name, const QString &,
                             const QString &) -> std::optional<QString> {
                const std::string sanitized = sanitizeFilenameComponent(name.toStdString());
                if (sanitized.empty()) return tr("Invalid filename");
                const auto newPath = oldPath.parent_path() / sanitized;
                if (newPath == oldPath) return std::nullopt;
                std::error_code ec;
                if (std::filesystem::exists(newPath, ec)) return tr("A file with that name already exists");
                std::filesystem::rename(oldPath, newPath, ec);
                if (ec) return tr("Rename failed: %1").arg(QString::fromStdString(ec.message()));
                ctx->services->toastService()->success(tr("File renamed"));
                ctx->services->browserExtension()->fetchDownloads();
                return std::nullopt;
              });
          ctx->navigation->pushView(form);
        });
    reg->apply(rename, SId::DownloadsRenameDisk);
    sec->addAction(rename);
  }

  auto toggleDetail = new StaticAction(m_detailVisible ? tr("Hide Details") : tr("Show Details"),
                                       BuiltinIcon::AppWindowSidebarRight, m_onToggleDetail);
  reg->apply(toggleDetail, SId::DownloadsToggleDetail);
  sec->addAction(toggleDetail);

  if (!item.filename.empty()) {
    auto copyPath = new CopyToClipboardAction(Clipboard::Text(QString::fromStdString(item.filename)),
                                              tr("Copy File Path"));
    reg->apply(copyPath, SId::DownloadsCopyPath);
    sec->addAction(copyPath);
  }

  auto *copyDlUrl = new CopyToClipboardAction(
      Clipboard::Text(QString::fromStdString(item.finalUrl.value_or(item.url))), tr("Copy Download URL"));
  reg->apply(copyDlUrl, SId::DownloadsCopyUrl);
  sec->addAction(copyDlUrl);

  auto danger = panel->createSection();
  auto erase = new StaticAction(
      tr("Remove from Download History"), BuiltinIcon::Trash, [item](ApplicationContext *ctx) {
        const auto toast = ctx->services->toastService();
        ctx->services->browserExtension()->eraseDownload(item).then(
            toast, vicinae::browser_ui::makeToastCallback(toast, {}, tr("Removed from downloads")));
      });
  reg->apply(erase, SId::DownloadsErase);
  danger->addAction(erase);

  if (item.exists) {
    auto delFile =
        new StaticAction(tr("Delete File from Disk"), BuiltinIcon::Trash, [item](ApplicationContext *ctx) {
          ctx->navigation->confirmAlert(
              tr("Delete downloaded file?"),
              tr("\"%1\" will be permanently deleted from disk.").arg(item.baseName()), [ctx, item]() {
                const auto toast = ctx->services->toastService();
                ctx->services->browserExtension()->removeDownloadFile(item).then(
                    toast, [toast](const std::expected<void, std::string> &res) {
                      if (!res)
                        toast->failure(QString::fromStdString(res.error()));
                      else
                        toast->success(tr("File deleted"));
                    });
              });
        });
    reg->apply(delFile, SId::DownloadsDeleteDisk);
    danger->addAction(delFile);
  }

  return panel;
}

BrowserDownloadsViewHost::BrowserDownloadsViewHost(std::string browserFilter)
    : m_browserFilter(std::move(browserFilter)) {}

QUrl BrowserDownloadsViewHost::qmlComponentUrl() const { return qml::componentUrl(u"BrowserDownloadsView"); }

QString BrowserDownloadsViewHost::initialNavigationTitle() const {
  return vicinae::browser_ui::scopedViewTitle(
      tr("Downloads"), context() ? context()->services->browserExtension() : nullptr, m_browserFilter);
}

QVariantMap BrowserDownloadsViewHost::qmlProperties() {
  return {{QStringLiteral("host"), QVariant::fromValue(this)}};
}

void BrowserDownloadsViewHost::initialize() {
  BaseView::initialize();
  initModel();

  model()->addSource(&m_section);
  updateHeaderAndTitle();

  m_detailVisible = command()->storage().getItem(DETAIL_STORAGE_KEY.toString()).toBool(false);
  m_section.setDetailVisible(m_detailVisible);
  m_section.setOnToggleDetail([this]() { toggleDetail(); });
  m_section.setOnSelectionChanged([this](const BrowserDownload *item) {
    m_selected = item ? std::optional(*item) : std::nullopt;
    emit detailChanged();
  });

  auto *browser = context()->services->browserExtension();
  connect(browser, &BrowserExtensionService::downloadsChanged, this, &BrowserDownloadsViewHost::reload);
  connect(browser, &BrowserExtensionService::browsersChanged, this,
          &BrowserDownloadsViewHost::handleBrowsersChanged);
}

void BrowserDownloadsViewHost::loadInitialData() { handleBrowsersChanged(); }

bool BrowserDownloadsViewHost::inputFilter(QKeyEvent *event) {
  if (vicinae::browser_ui::handleCycleBrowserKeyPress(
          event, context() ? context()->services->browserExtension() : nullptr,
          [this]() { cycleBrowser(); })) {
    return true;
  }
  return ListViewHost::inputFilter(event);
}

void BrowserDownloadsViewHost::cycleBrowser() {
  vicinae::browser_ui::cycleSubViewBrowser(context(), m_browserFilter, [this]() { handleBrowsersChanged(); });
}

void BrowserDownloadsViewHost::updateHeaderAndTitle() {
  const auto *service = context() ? context()->services->browserExtension() : nullptr;
  setNavigationTitle(vicinae::browser_ui::scopedViewTitle(tr("Downloads"), service, m_browserFilter));
  if (service && !m_browserFilter.empty()) {
    if (const auto *b = service->browser(m_browserFilter)) {
      setSearchPlaceholderText(tr("Search %1 downloads...").arg(QString::fromStdString(b->name)));
      return;
    }
  }
  setSearchPlaceholderText(tr("Search downloads..."));
}

void BrowserDownloadsViewHost::handleBrowsersChanged() {
  const auto *service = context()->services->browserExtension();
  if (!m_browserFilter.empty() && !service->browser(m_browserFilter) && !service->browsers().empty()) {
    m_browserFilter.clear();
  }
  updateHeaderAndTitle();
  if (const auto access =
          service->permissionAccess(BrowserExtensionService::DOWNLOADS_PERMISSION, m_browserFilter);
      access != m_access) {
    m_access = access;
    emit accessChanged();
  }
  if (m_access == Access::Granted) context()->services->browserExtension()->fetchDownloads();
  reload();
}

void BrowserDownloadsViewHost::reload() {
  if (m_access != Access::Granted) {
    m_section.setItems({});
    setActions(emptyActionPanel());
    return;
  }
  m_section.setItems(context()->services->browserExtension()->downloads(m_browserFilter));
}

void BrowserDownloadsViewHost::toggleDetail() {
  m_detailVisible = !m_detailVisible;
  m_section.setDetailVisible(m_detailVisible);
  command()->storage().setItem(DETAIL_STORAGE_KEY.toString(), m_detailVisible);
  model()->refreshActionPanel();
  emit detailChanged();
}

QVariantList BrowserDownloadsViewHost::detailMetadata() const {
  if (!m_selected) return {};

  QVariantList metadata;
  metadata.emplace_back(
      QVariantMap{{QStringLiteral("label"), tr("File")}, {QStringLiteral("value"), m_selected->baseName()}});
  if (!m_selected->filename.empty()) {
    metadata.emplace_back(
        QVariantMap{{QStringLiteral("label"), tr("Path")},
                    {QStringLiteral("value"), QString::fromStdString(m_selected->filename)}});
  }
  const QString size =
      m_selected->totalBytes >= 0
          ? QStringLiteral("%1 / %2").arg(QString::fromStdString(formatBytes(m_selected->bytesReceived)),
                                          QString::fromStdString(formatBytes(m_selected->totalBytes)))
          : QString::fromStdString(formatBytes(m_selected->bytesReceived));
  metadata.emplace_back(QVariantMap{{QStringLiteral("label"), tr("Size")}, {QStringLiteral("value"), size}});
  metadata.emplace_back(QVariantMap{{QStringLiteral("label"), tr("Status")},
                                    {QStringLiteral("value"), QString::fromStdString(m_selected->state)}});
  if (m_selected->mime && !m_selected->mime->empty()) {
    metadata.emplace_back(QVariantMap{{QStringLiteral("label"), tr("MIME")},
                                      {QStringLiteral("value"), QString::fromStdString(*m_selected->mime)}});
  }
  const QString dlUrl = QString::fromStdString(m_selected->finalUrl.value_or(m_selected->url));
  metadata.emplace_back(QVariantMap{{QStringLiteral("type"), QStringLiteral("link")},
                                    {QStringLiteral("label"), tr("URL")},
                                    {QStringLiteral("value"), m_selected->host()},
                                    {QStringLiteral("url"), dlUrl}});
  return metadata;
}

QString BrowserDownloadsViewHost::emptyTitle() const {
  return vicinae::browser_ui::permissionEmptyTitle(m_access, permissionCfg());
}

QString BrowserDownloadsViewHost::emptyDescription() const {
  return vicinae::browser_ui::permissionEmptyDescription(m_access, permissionCfg());
}

ImageUrl BrowserDownloadsViewHost::emptyIcon() const {
  return vicinae::browser_ui::permissionEmptyIcon(m_access, permissionCfg());
}

std::unique_ptr<ActionPanelState> BrowserDownloadsViewHost::emptyActionPanel() {
  auto panel = vicinae::browser_ui::buildPermissionEmptyActions(
      context(), m_access, BrowserExtensionService::DOWNLOADS_PERMISSION, m_browserFilter);
  if (!panel) panel = std::make_unique<ListActionPanelState>();
  vicinae::browser_ui::addCycleBrowserAction(
      panel.get(), context() ? context()->services->browserExtension() : nullptr,
      [this]() { cycleBrowser(); });
  return panel;
}

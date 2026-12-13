#include "builtins/browser/browser-media-view-host.hpp"
#include "builtins/browser/browser-hub-actions.hpp"
#include "builtins/browser/browser-shortcuts-registry.hpp"
#include "navigation-controller.hpp"
#include "service-registry.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/builtin-icon/builtin-icon.hpp"
#include "services/toast/toast-service.hpp"
#include "theme/colors.hpp"
#include "ui/action-panel/action.hpp"
#include <QKeyEvent>
#include <algorithm>
#include <cmath>
#include <format>

using namespace vicinae::browser;

BrowserMediaViewHost::BrowserMediaViewHost(std::string browserFilter)
    : m_browserFilter(std::move(browserFilter)) {}

QString BrowserMediaViewHost::initialNavigationTitle() const {
  return vicinae::browser_ui::scopedViewTitle(
      tr("Media Controls"), context() ? context()->services->browserExtension() : nullptr, m_browserFilter);
}

void BrowserMediaViewHost::onMount() {
  m_emptyTitle = tr("No active browser media");
  m_emptyDescription = tr(
      "Open a tab with HTML5 audio or video playback and grant \"<all_urls>\" in the extension if prompted.");
  m_emptyIcon = ImageUrl(ImageURL(BuiltinIcon::Music).setFill(SemanticColor::Orange));

  updateHeaderAndTitle();

  // Local display tick only while Media Controller is open & visible (zero browser polling!)
  m_progressTickTimer.setInterval(1000);
  connect(&m_progressTickTimer, &QTimer::timeout, this, [this]() {
    if (m_currentMedia && !m_currentMedia->paused) refreshDetail();
  });
  m_progressTickTimer.start();

  auto *browser = context()->services->browserExtension();
  connect(browser, &BrowserExtensionService::mediaChanged, this, &BrowserMediaViewHost::reload);
  connect(browser, &BrowserExtensionService::browsersChanged, this, &BrowserMediaViewHost::reload);

  browser->fetchMediaSessions();
  reload();
}

void BrowserMediaViewHost::cycleBrowser() {
  vicinae::browser_ui::cycleSubViewBrowser(context(), m_browserFilter, [this]() { reload(); });
}

void BrowserMediaViewHost::updateHeaderAndTitle() {
  const auto *service = context() ? context()->services->browserExtension() : nullptr;
  setNavigationTitle(
      vicinae::browser_ui::scopedViewTitle(tr("Media Controls"), service, m_browserFilter));
  if (service && !m_browserFilter.empty()) {
    if (const auto *b = service->browser(m_browserFilter)) {
      setSearchPlaceholderText(
          tr("Filter %1 media tabs (` play/pause, ←/→ seek ±10s, +/- speed)...")
              .arg(QString::fromStdString(b->name)));
      return;
    }
  }
  setSearchPlaceholderText(tr("Filter media tabs (` play/pause, ←/→ seek ±10s, +/- speed)..."));
}

void BrowserMediaViewHost::reload() {
  const auto *service = context()->services->browserExtension();
  if (!m_browserFilter.empty() && !service->browser(m_browserFilter) && !service->browsers().empty()) {
    m_browserFilter.clear();
  }
  updateHeaderAndTitle();
  setLoading(service->isFetchingMediaSessions(m_browserFilter));
  auto items = service->mediaSessions(m_browserFilter);
  if (m_currentMedia) {
    auto it = std::ranges::find_if(items, [&](const BrowserMediaItem &m) {
      return m.browserId == m_currentMedia->browserId && m.tabId == m_currentMedia->tabId;
    });
    m_currentMedia = (it != items.end()) ? std::optional(*it) : std::nullopt;
  }
  const bool empty = items.empty();
  setItems(std::move(items));
  refreshDetail();
  if (empty) setActions(emptyActionPanel());
}

std::unique_ptr<ActionPanelState> BrowserMediaViewHost::emptyActionPanel() {
  auto panel = std::make_unique<ListActionPanelState>();
  const auto *service = context() ? context()->services->browserExtension() : nullptr;
  if (service && service->browsers().size() > 1) {
    auto *sec = panel->createSection();
    sec->addAction(new StaticAction(tr("Cycle Connected Browser"), BuiltinIcon::SwitchWindows,
                                    [this](ApplicationContext *) { cycleBrowser(); }));
  }
  return panel;
}

bool BrowserMediaViewHost::inputFilter(QKeyEvent *event) {
  if (!m_currentMedia || !searchText().isEmpty()) return false;

  const auto key = event->key();
  const auto mods = event->modifiers() & ~Qt::KeypadModifier;

  if (key == Qt::Key_QuoteLeft && mods == Qt::NoModifier) {
    dispatchMediaCommand(*m_currentMedia, "toggle");
    return true;
  }
  if (key == Qt::Key_Left && mods == Qt::NoModifier) {
    dispatchMediaCommand(*m_currentMedia, "seekBy", -10.0);
    return true;
  }
  if (key == Qt::Key_Right && mods == Qt::NoModifier) {
    dispatchMediaCommand(*m_currentMedia, "seekBy", 10.0);
    return true;
  }
  if (key == Qt::Key_Plus || key == Qt::Key_Equal) {
    dispatchMediaCommand(*m_currentMedia, "adjustRate", 0.25);
    return true;
  }
  if (key == Qt::Key_Minus || key == Qt::Key_Underscore) {
    dispatchMediaCommand(*m_currentMedia, "adjustRate", -0.25);
    return true;
  }

  return false;
}

void BrowserMediaViewHost::dispatchMediaCommand(const BrowserMediaItem &item, const std::string &action,
                                                std::optional<double> value) const {
  const auto toast = context()->services->toastService();
  context()
      ->services->browserExtension()
      ->controlMedia(item, action, value)
      .then(toast, [toast](const std::expected<void, std::string> &res) {
        if (!res) toast->failure(QString::fromStdString(res.error()));
      });
}

QString BrowserMediaViewHost::displayId(const BrowserMediaItem &item) const {
  return QString::fromStdString(item.uniqueId());
}

QString BrowserMediaViewHost::displayTitle(const BrowserMediaItem &item) const {
  if (item.mediaTitle && !item.mediaTitle->empty()) return QString::fromStdString(*item.mediaTitle);
  return QString::fromStdString(item.pageTitle);
}

QString BrowserMediaViewHost::displaySubtitle(const BrowserMediaItem &item) const {
  if (item.artist && !item.artist->empty()) {
    return QStringLiteral("%1 • %2").arg(QString::fromStdString(*item.artist), item.host());
  }
  return item.host();
}

std::optional<ImageURL> BrowserMediaViewHost::displayIcon(const BrowserMediaItem &item) const {
  return item.icon();
}

AccessoryList BrowserMediaViewHost::displayAccessories(const BrowserMediaItem &item) const {
  AccessoryList list;
  list.push_back({
      .text = item.paused ? tr("Paused") : tr("Playing"),
      .color = item.paused ? SemanticColor::Orange : SemanticColor::Green,
      .fillBackground = true,
  });
  list.push_back({.text = QString::fromStdString(formatPlaybackRate(item.playbackRate))});
  if (item.muted) list.push_back({.icon = ImageURL::builtin(BuiltinIcon::SpeakerOff)});
  return list;
}

std::optional<ListItemDetail> BrowserMediaViewHost::displayDetail(const BrowserMediaItem &item) const {
  ListItemDetail detail;
  const double pos = item.estimatedPosition();
  const double dur = item.duration;
  const double ratio = (dur > 0.0) ? std::clamp(pos / dur, 0.0, 1.0) : 0.0;
  constexpr int BAR_LEN = 22;
  const int filled = static_cast<int>(std::llround(ratio * BAR_LEN));

  std::string bar;
  bar.reserve(BAR_LEN);
  for (int i = 0; i < BAR_LEN; ++i)
    bar += (i < filled) ? "█" : "░";

  const QString title = displayTitle(item);
  const QString artistLine =
      (item.artist && !item.artist->empty()) ? QString::fromStdString(*item.artist) : item.host();

  detail.markdown =
      QStringLiteral("### %1\n"
                     "**%2**\n\n"
                     "`[%3]` **%4 / %5** (%6%)\n\n"
                     "---\n"
                     "- `` ` `` : Play / Pause\n"
                     "- `←` / `→` : Seek `-10s` / `+10s`\n"
                     "- `+` / `-` : Speed `+0.25x` / `-0.25x`\n"
                     "- `Ctrl+M` : Mute / Unmute\n"
                     "- `Ctrl+Shift+P` : Picture-in-Picture\n"
                     "- `Enter` : Switch to Tab")
          .arg(title, artistLine, QString::fromUtf8(bar), QString::fromStdString(formatDuration(pos)),
               QString::fromStdString(dur > 0 ? formatDuration(dur) : "--:--"))
          .arg(static_cast<int>(std::llround(ratio * 100.0)));

  detail.metadata.emplace_back(
      QVariantMap{{QStringLiteral("label"), tr("State")},
                  {QStringLiteral("value"), item.paused ? tr("Paused") : tr("Playing")}});
  detail.metadata.emplace_back(
      QVariantMap{{QStringLiteral("label"), tr("Speed")},
                  {QStringLiteral("value"), QString::fromStdString(formatPlaybackRate(item.playbackRate))}});
  detail.metadata.emplace_back(
      QVariantMap{{QStringLiteral("label"), tr("Audio")},
                  {QStringLiteral("value"), item.muted ? tr("Muted") : tr("Unmuted")}});
  detail.metadata.emplace_back(QVariantMap{{QStringLiteral("type"), QStringLiteral("link")},
                                           {QStringLiteral("label"), tr("Page")},
                                           {QStringLiteral("value"), item.host()},
                                           {QStringLiteral("url"), QString::fromStdString(item.pageUrl)}});

  return detail;
}

std::unique_ptr<ActionPanelState> BrowserMediaViewHost::buildActionPanel(const BrowserMediaItem &item) const {
  auto panel = std::make_unique<ListActionPanelState>();
  auto sec = panel->createSection();

  const auto *reg = vicinae::browser_ui::BrowserShortcutsRegistry::instance();
  using SId = vicinae::browser_ui::BrowserShortcutId;

  auto jump = new StaticAction(tr("Switch to Media Tab"), BuiltinIcon::Switch,
                               [bId = item.browserId, tId = item.tabId](ApplicationContext *ctx) {
                                 ctx->services->browserExtension()->focusTab(bId, tId);
                                 ctx->navigation->closeWindow({.clearRootSearch = true});
                               });
  reg->apply(jump, SId::MediaOverviewJump);
  sec->addAction(jump);

  auto toggle = new StaticAction(
      item.paused ? tr("Play") : tr("Pause"), item.paused ? BuiltinIcon::Play : BuiltinIcon::Pause,
      [this, item](ApplicationContext *) { dispatchMediaCommand(item, "toggle"); });
  reg->apply(toggle, SId::MediaOverviewTogglePlay);
  sec->addAction(toggle);

  auto seekFwd =
      new StaticAction(tr("Seek Forward +10s"), BuiltinIcon::Forward,
                       [this, item](ApplicationContext *) { dispatchMediaCommand(item, "seekBy", 10.0); });
  reg->apply(seekFwd, SId::MediaOverviewSeekFwd);
  sec->addAction(seekFwd);

  auto seekBack =
      new StaticAction(tr("Seek Backward -10s"), BuiltinIcon::Rewind,
                       [this, item](ApplicationContext *) { dispatchMediaCommand(item, "seekBy", -10.0); });
  reg->apply(seekBack, SId::MediaOverviewSeekBack);
  sec->addAction(seekBack);

  auto speedUp = new StaticAction(tr("Speed +0.25x"), BuiltinIcon::Plus, [this, item](ApplicationContext *) {
    dispatchMediaCommand(item, "adjustRate", 0.25);
  });
  reg->apply(speedUp, SId::MediaOverviewSpeedUp);
  sec->addAction(speedUp);

  auto speedDown =
      new StaticAction(tr("Speed -0.25x"), BuiltinIcon::Minus, [this, item](ApplicationContext *) {
        dispatchMediaCommand(item, "adjustRate", -0.25);
      });
  reg->apply(speedDown, SId::MediaOverviewSpeedDown);
  sec->addAction(speedDown);

  auto mute = new StaticAction(
      item.muted ? tr("Unmute") : tr("Mute"), item.muted ? BuiltinIcon::SpeakerOn : BuiltinIcon::SpeakerOff,
      [this, item](ApplicationContext *) { dispatchMediaCommand(item, "toggleMute"); });
  reg->apply(mute, SId::MediaOverviewMute);
  sec->addAction(mute);

  if (item.hasVideo) {
    auto pip =
        new StaticAction(tr("Toggle Picture-in-Picture"), BuiltinIcon::FloatingWindow,
                         [this, item](ApplicationContext *) { dispatchMediaCommand(item, "togglePiP"); });
    reg->apply(pip, SId::MediaOverviewPip);
    sec->addAction(pip);
  }

  if (context() && context()->services->browserExtension()->browsers().size() > 1) {
    auto *navSec = panel->createSection();
    auto *self = const_cast<BrowserMediaViewHost *>(this);
    navSec->addAction(new StaticAction(tr("Cycle Connected Browser"), BuiltinIcon::SwitchWindows,
                                       [self](ApplicationContext *) { self->cycleBrowser(); }));
  }

  return panel;
}

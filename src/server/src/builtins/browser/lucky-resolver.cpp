#include "builtins/browser/lucky-resolver.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/toast/toast-service.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSslConfiguration>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <list>
#include <memory>
#include <unordered_map>
#include <vector>

namespace vicinae::browser_ui {

namespace {

constexpr size_t LUCKY_CACHE_MAX_ENTRIES = 128;
constexpr qint64 LUCKY_CACHE_TTL_MS = 10LL * 60 * 1000;
constexpr qint64 PREFETCH_COOLDOWN_MS = 5LL * 60 * 1000;
constexpr qint64 PREWARM_INTERVAL_MS = 15LL * 1000;
constexpr int PREFETCH_DEBOUNCE_MS = 250;
constexpr int LUCKY_HTTP_TIMEOUT_MS = 2500;
constexpr int MIN_PREFETCH_QUERY_LEN = 3;

class NoCookieJar : public QNetworkCookieJar {
public:
  using QNetworkCookieJar::QNetworkCookieJar;
  bool setCookiesFromUrl(const QList<QNetworkCookie> &, const QUrl &) override { return false; }
  QList<QNetworkCookie> cookiesForUrl(const QUrl &) const override { return {}; }
};

qint64 nowEpochMs() { return QDateTime::currentMSecsSinceEpoch(); }

bool isTransientNetworkError(QNetworkReply::NetworkError err) {
  switch (err) {
  case QNetworkReply::RemoteHostClosedError:
  case QNetworkReply::ConnectionRefusedError:
  case QNetworkReply::TemporaryNetworkFailureError:
  case QNetworkReply::NetworkSessionFailedError:
  case QNetworkReply::SslHandshakeFailedError:
    return true;
  default:
    return false;
  }
}

std::string resolveEffectiveBrowserId(const BrowserExtensionService *service, const std::string &requested) {
  if (!service) return {};
  if (!requested.empty() && service->browser(requested)) return requested;
  if (const auto pref = service->preferredBrowserId()) return *pref;
  return {};
}

bool browserSupportsWebRequest(const BrowserExtensionService *service, const std::string &browserId) {
  if (!service || browserId.empty()) return false;
  const auto *b = service->browser(browserId);
  return b && b->supportsV3() && b->hasPermission(BrowserExtensionService::WEB_REQUEST_PERMISSION);
}

bool isEligiblePrefetchUrl(const std::string &luckyUrl) {
  if (!vicinae::browser::isGoogleLuckyUrl(luckyUrl)) return false;
  const QUrl qurl = QUrl::fromEncoded(
      QByteArray::fromRawData(luckyUrl.data(), static_cast<qsizetype>(luckyUrl.size())), QUrl::TolerantMode);
  const QString q = QUrlQuery(qurl).queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded).trimmed();
  return q.size() >= MIN_PREFETCH_QUERY_LEN;
}

class LuckyResolverManager : public QObject {
public:
  struct OpenContinuation {
    QPointer<BrowserExtensionService> service;
    QPointer<ToastService> toast;
    std::string browserId;
    std::optional<int> windowId;
    UrlOpenTarget target;
    std::optional<BrowserExtensionService::BrowserTab> targetTab;
  };

  struct InFlightResolution {
    std::vector<OpenContinuation> waiters;
    bool hasWebRequest = false;
    bool priorChallenged = false;
  };

  struct CacheEntry {
    std::string targetUrl;
    qint64 expiresAtMs = 0;
    std::list<std::string>::iterator lruIt;
  };

  explicit LuckyResolverManager(QObject *parent = nullptr) : QObject(parent) {
    // Isolate fallback requests completely so Google anti-bot cookies never carry across queries.
    m_nam.setCookieJar(new NoCookieJar(&m_nam));
    m_prefetchTimer.setSingleShot(true);
    m_prefetchTimer.setInterval(PREFETCH_DEBOUNCE_MS);
    connect(&m_prefetchTimer, &QTimer::timeout, this, &LuckyResolverManager::firePendingPrefetch);
  }

  void prewarm(BrowserExtensionService * /*service*/) {
    const qint64 now = nowEpochMs();
    if (now - m_lastPrewarmMs < PREWARM_INTERVAL_MS) return;
    m_lastPrewarmMs = now;
    QSslConfiguration sslConfig = QSslConfiguration::defaultConfiguration();
    sslConfig.setAllowedNextProtocols({QSslConfiguration::NextProtocolHttp1_1});
    m_nam.connectToHostEncrypted(QStringLiteral("www.google.com"), 443, sslConfig);
  }

  void schedulePrefetch(BrowserExtensionService *service, const std::string &browserId,
                        const std::string &luckyUrl) {
    if (!service || nowEpochMs() < m_prefetchCooldownUntilMs) {
      cancelPrefetch();
      return;
    }
    if (!isEligiblePrefetchUrl(luckyUrl) || lookupCache(luckyUrl) || m_inFlight.contains(luckyUrl)) {
      cancelPrefetch();
      return;
    }

    const std::string effectiveId = resolveEffectiveBrowserId(service, browserId);
    if (!browserSupportsWebRequest(service, effectiveId)) {
      cancelPrefetch();
      return;
    }

    m_pendingService = service;
    m_pendingBrowserId = effectiveId;
    m_pendingUrl = luckyUrl;
    m_prefetchTimer.start();
  }

  void cancelPrefetch() {
    m_prefetchTimer.stop();
    m_pendingService.clear();
    m_pendingBrowserId.clear();
    m_pendingUrl.clear();
  }

  void resolveAndOpen(BrowserExtensionService *service, ToastService *toast, std::string browserId,
                      std::optional<int> windowId, const std::string &luckyUrl, UrlOpenTarget target,
                      std::optional<BrowserExtensionService::BrowserTab> targetTab) {
    if (!service) return;

    if (m_pendingUrl != luckyUrl) { cancelPrefetch(); }

    if (auto cached = lookupCache(luckyUrl)) {
      openUrlOnServices(service, toast, browserId, windowId, *cached, target, targetTab);
      return;
    }

    OpenContinuation cont{
        .service = service,
        .toast = toast,
        .browserId = std::move(browserId),
        .windowId = windowId,
        .target = target,
        .targetTab = std::move(targetTab),
    };

    if (auto it = m_inFlight.find(luckyUrl); it != m_inFlight.end()) {
      it->second->waiters.push_back(std::move(cont));
      return;
    }

    const std::string effectiveId = resolveEffectiveBrowserId(service, cont.browserId);
    const bool useExt = browserSupportsWebRequest(service, effectiveId);

    auto entry = std::make_shared<InFlightResolution>();
    entry->hasWebRequest = useExt;
    entry->waiters.push_back(std::move(cont));
    m_inFlight.emplace(luckyUrl, entry);

    if (useExt) {
      startExtensionResolve(service, effectiveId, luckyUrl, entry);
    } else {
      startCppStatelessResolve(luckyUrl, entry, 0);
    }
  }

private:
  std::optional<std::string> lookupCache(const std::string &luckyUrl) {
    auto it = m_cache.find(luckyUrl);
    if (it == m_cache.end()) return std::nullopt;

    if (nowEpochMs() >= it->second.expiresAtMs) {
      m_lru.erase(it->second.lruIt);
      m_cache.erase(it);
      return std::nullopt;
    }

    m_lru.splice(m_lru.begin(), m_lru, it->second.lruIt);
    return it->second.targetUrl;
  }

  void storeCache(const std::string &luckyUrl, const std::string &targetUrl) {
    if (targetUrl.empty() || vicinae::browser::isGoogleChallengeOrSearchLoopUrl(targetUrl)) return;

    const qint64 expires = nowEpochMs() + LUCKY_CACHE_TTL_MS;
    if (auto it = m_cache.find(luckyUrl); it != m_cache.end()) {
      it->second.targetUrl = targetUrl;
      it->second.expiresAtMs = expires;
      m_lru.splice(m_lru.begin(), m_lru, it->second.lruIt);
      return;
    }

    if (m_cache.size() >= LUCKY_CACHE_MAX_ENTRIES && !m_lru.empty()) {
      const std::string victim = std::move(m_lru.back());
      m_lru.pop_back();
      m_cache.erase(victim);
    }

    m_lru.push_front(luckyUrl);
    m_cache.emplace(luckyUrl, CacheEntry{.targetUrl = targetUrl, .expiresAtMs = expires, .lruIt = m_lru.begin()});
  }

  void firePendingPrefetch() {
    auto *service = m_pendingService.data();
    const std::string browserId = std::move(m_pendingBrowserId);
    const std::string luckyUrl = std::move(m_pendingUrl);
    cancelPrefetch();

    if (!service || luckyUrl.empty() || nowEpochMs() < m_prefetchCooldownUntilMs) return;
    if (lookupCache(luckyUrl) || m_inFlight.contains(luckyUrl)) return;
    if (!browserSupportsWebRequest(service, browserId)) return;

    auto entry = std::make_shared<InFlightResolution>();
    entry->hasWebRequest = true;
    m_inFlight.emplace(luckyUrl, entry);
    startExtensionResolve(service, browserId, luckyUrl, entry);
  }

  void completeWaiters(const std::string &luckyUrl, const std::string &finalUrl) {
    auto it = m_inFlight.find(luckyUrl);
    std::shared_ptr<InFlightResolution> entry;
    if (it != m_inFlight.end()) {
      entry = std::move(it->second);
      m_inFlight.erase(it);
    }
    if (!entry) return;

    for (const auto &w : entry->waiters) {
      if (!w.service) continue;
      openUrlOnServices(w.service.data(), w.toast.data(), w.browserId, w.windowId, finalUrl, w.target,
                        w.targetTab);
    }
  }

  void startExtensionResolve(BrowserExtensionService *service, const std::string &browserId,
                             const std::string &luckyUrl, std::shared_ptr<InFlightResolution> entry) {
    if (!service) {
      m_inFlight.erase(luckyUrl);
      return;
    }

    service->resolveLucky(browserId, luckyUrl)
        .then(this, [this, luckyUrl, entry](const ipc_gen::Result<ipc_gen::BrowserLuckyResult>::Type &res) {
          if (res && res->targetUrl && !res->targetUrl->empty() &&
              !vicinae::browser::isGoogleChallengeOrSearchLoopUrl(*res->targetUrl)) {
            storeCache(luckyUrl, *res->targetUrl);
            completeWaiters(luckyUrl, *res->targetUrl);
            return;
          }

          if (res && res->challenged) {
            m_prefetchCooldownUntilMs = nowEpochMs() + PREFETCH_COOLDOWN_MS;
            entry->priorChallenged = true;
          }

          // Do not burn a Qt OpenSSL request if this was purely a speculative background prefetch.
          if (entry->waiters.empty()) {
            m_inFlight.erase(luckyUrl);
            return;
          }

          startCppStatelessResolve(luckyUrl, entry, 0);
        });
  }

  void startCppStatelessResolve(const std::string &luckyUrl, std::shared_ptr<InFlightResolution> entry,
                                int attempt) {
    QNetworkRequest req(QUrl::fromEncoded(
        QByteArray::fromRawData(luckyUrl.data(), static_cast<qsizetype>(luckyUrl.size())),
        QUrl::TolerantMode));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setTransferTimeout(LUCKY_HTTP_TIMEOUT_MS);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) "
                                 "Chrome/136.0.0.0 Safari/537.36"));

    auto *reply = m_nam.get(req);
    QObject::connect(reply, &QNetworkReply::finished, this,
                     [this, reply, luckyUrl, entry, attempt]() {
                       reply->deleteLater();

                       const auto err = reply->error();
                       if (err != QNetworkReply::NoError) {
                         if (attempt == 0 && isTransientNetworkError(err)) {
                           startCppStatelessResolve(luckyUrl, entry, 1);
                           return;
                         }
                         const std::string fallback =
                             (entry->priorChallenged || !entry->hasWebRequest)
                                 ? vicinae::browser::luckyFallbackSearchUrl(luckyUrl)
                                 : luckyUrl;
                         completeWaiters(luckyUrl, fallback);
                         return;
                       }

                       const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                       const QByteArray rawLoc = reply->rawHeader("Location");
                       const QUrl attrLoc =
                           reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
                       const std::string locStr =
                           !rawLoc.isEmpty() ? rawLoc.toStdString() : attrLoc.toEncoded().toStdString();
                       const QByteArray body = reply->read(131072);
                       const std::string_view bodySv(body.constData(), static_cast<size_t>(body.size()));

                       if (auto targetUrl = vicinae::browser::extractGoogleLuckyTarget(status, locStr, bodySv)) {
                         storeCache(luckyUrl, *targetUrl);
                         completeWaiters(luckyUrl, *targetUrl);
                         return;
                       }

                       const bool cppChallenged =
                           !reply->rawHeader("x-hallmonitor-challenge").isEmpty() ||
                           vicinae::browser::isGoogleChallengeOrSearchLoopUrl(locStr) ||
                           body.contains("/httpservice/retry/enablejs") ||
                           body.contains("/sorry/index");
                       if (cppChallenged) {
                         m_prefetchCooldownUntilMs = nowEpochMs() + PREFETCH_COOLDOWN_MS;
                       }

                       const std::string fallback =
                           (entry->priorChallenged || cppChallenged || !entry->hasWebRequest)
                               ? vicinae::browser::luckyFallbackSearchUrl(luckyUrl)
                               : luckyUrl;
                       completeWaiters(luckyUrl, fallback);
                     });
  }

  QNetworkAccessManager m_nam;
  QTimer m_prefetchTimer;
  QPointer<BrowserExtensionService> m_pendingService;
  std::string m_pendingBrowserId;
  std::string m_pendingUrl;
  std::list<std::string> m_lru;
  std::unordered_map<std::string, CacheEntry> m_cache;
  std::unordered_map<std::string, std::shared_ptr<InFlightResolution>> m_inFlight;
  qint64 m_prefetchCooldownUntilMs = 0;
  qint64 m_lastPrewarmMs = 0;
};

LuckyResolverManager *sharedManager() {
  static QPointer<LuckyResolverManager> mgr;
  if (!mgr) { mgr = new LuckyResolverManager(QCoreApplication::instance()); }
  return mgr;
}

} // namespace

void prewarmGoogleLucky(BrowserExtensionService *service) { sharedManager()->prewarm(service); }

void updateGoogleLuckyQueryPrefetch(BrowserExtensionService *service, const std::string &browserId,
                                    const QString &rawQuery) {
  if (!service || !rawQuery.startsWith(u' ')) {
    sharedManager()->cancelPrefetch();
    return;
  }
  const QString trimmed = rawQuery.trimmed();
  if (trimmed.size() < MIN_PREFETCH_QUERY_LEN) {
    sharedManager()->cancelPrefetch();
    return;
  }
  sharedManager()->schedulePrefetch(service, browserId,
                                    vicinae::browser::buildWebSearchUrl(trimmed.toStdString(), true));
}

void cancelGoogleLuckyPrefetch() { sharedManager()->cancelPrefetch(); }

void resolveAndOpenGoogleLucky(BrowserExtensionService *service, ToastService *toast,
                               std::string browserId, std::optional<int> windowId,
                               const std::string &luckyUrl, UrlOpenTarget target,
                               std::optional<BrowserExtensionService::BrowserTab> targetTab) {
  sharedManager()->resolveAndOpen(service, toast, std::move(browserId), windowId, luckyUrl, target,
                                  std::move(targetTab));
}

} // namespace vicinae::browser_ui
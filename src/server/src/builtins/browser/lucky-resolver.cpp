#include "builtins/browser/lucky-resolver.hpp"
#include "services/browser-extension/url-utils.hpp"
#include "services/toast/toast-service.hpp"
#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QUrl>

namespace vicinae::browser_ui {

namespace {

QNetworkAccessManager *sharedLuckyNam() {
  static QPointer<QNetworkAccessManager> nam;
  if (!nam) { nam = new QNetworkAccessManager(QCoreApplication::instance()); }
  return nam;
}

} // namespace

void resolveAndOpenGoogleLucky(BrowserExtensionService *service, ToastService *toast,
                               std::string browserId, std::optional<int> windowId,
                               const std::string &luckyUrl, UrlOpenTarget target,
                               std::optional<BrowserExtensionService::BrowserTab> targetTab) {
  if (!service) return;

  const QPointer<BrowserExtensionService> safeService(service);
  const QPointer<ToastService> safeToast(toast);

  QNetworkRequest req(QUrl(QString::fromStdString(luckyUrl)));
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
  req.setTransferTimeout(1500);
  req.setHeader(QNetworkRequest::UserAgentHeader,
                QStringLiteral("Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) "
                               "Chrome/131.0.0.0 Safari/537.36"));

  auto *reply = sharedLuckyNam()->get(req);
  QObject::connect(reply, &QNetworkReply::finished, reply,
                   [reply, safeService, safeToast, browserId = std::move(browserId), windowId, luckyUrl,
                    target, targetTab = std::move(targetTab)]() {
                     reply->deleteLater();
                     if (!safeService) return;

                     std::string finalUrl = luckyUrl;
                     if (reply->error() == QNetworkReply::NoError) {
                       const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                       const QByteArray rawLoc = reply->rawHeader("Location");
                       const QUrl attrLoc = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
                       const std::string locStr =
                           !rawLoc.isEmpty() ? rawLoc.toStdString() : attrLoc.toString().toStdString();
                       const QByteArray body = reply->read(131072);
                       if (auto targetUrl = vicinae::browser::extractGoogleLuckyTarget(
                               status, locStr,
                               std::string_view(body.constData(), static_cast<size_t>(body.size())))) {
                         finalUrl = *targetUrl;
                       }
                     }

                     openUrlOnServices(safeService.data(), safeToast.data(), browserId, windowId, finalUrl,
                                       target, targetTab);
                   });
}

} // namespace vicinae::browser_ui

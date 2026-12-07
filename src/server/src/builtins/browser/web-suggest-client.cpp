#include "builtins/browser/web-suggest-client.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslConfiguration>
#include <QUrl>
#include <QUrlQuery>

WebSuggestClient::WebSuggestClient(QObject *parent) : QObject(parent) {
  m_debounce.setSingleShot(true);
  m_debounce.setInterval(DEBOUNCE_MS);
  connect(&m_debounce, &QTimer::timeout, this, &WebSuggestClient::fetchNow);

  QSslConfiguration sslConfig = QSslConfiguration::defaultConfiguration();
  sslConfig.setAllowedNextProtocols({QSslConfiguration::ALPNProtocolHTTP2});
  m_nam.connectToHostEncrypted(QStringLiteral("suggestqueries.google.com"), 443, sslConfig);
}

WebSuggestClient::~WebSuggestClient() { clear(); }

void WebSuggestClient::abortActiveReply() {
  if (auto *reply = m_activeReply.data()) {
    // Clear pointer and disconnect before abort() because QNetworkReply::abort()
    // can emit finished() synchronously during teardown.
    m_activeReply.clear();
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
  }
}

void WebSuggestClient::clear() {
  m_debounce.stop();
  m_pendingQuery.clear();
  abortActiveReply();
}

void WebSuggestClient::requestSuggestions(const QString &query) {
  const QString trimmed = query.trimmed();
  if (trimmed.size() < 2 ||
      (m_filterPrefixes &&
       (trimmed.startsWith(u'/') || trimmed.startsWith(u'!') || trimmed.startsWith(u"chrome://") ||
        trimmed.startsWith(u"brave://") || trimmed.startsWith(u"vivaldi://") ||
        trimmed.startsWith(u"http://") || trimmed.startsWith(u"https://")))) {
    clear();
    emit suggestionsReady(trimmed, {});
    return;
  }

  if (trimmed == m_lastFetchedQuery && m_youtubeMode == m_lastWasYoutube) {
    emit suggestionsReady(trimmed, m_lastSuggestions);
    return;
  }

  m_pendingQuery = trimmed;
  m_debounce.start();
}

void WebSuggestClient::fetchNow() {
  abortActiveReply();

  const QString query = m_pendingQuery;
  const bool youtube = m_youtubeMode;
  if (query.isEmpty()) return;

  QUrl url(QStringLiteral("https://suggestqueries.google.com/complete/search"));
  QUrlQuery qs;
  qs.addQueryItem(QStringLiteral("client"), QStringLiteral("chrome"));
  if (youtube) { qs.addQueryItem(QStringLiteral("ds"), QStringLiteral("yt")); }
  qs.addQueryItem(QStringLiteral("q"), query);
  url.setQuery(qs);

  QNetworkRequest req(url);
  req.setTransferTimeout(2500);

  auto *reply = m_nam.get(req);
  m_activeReply = reply;

  connect(reply, &QNetworkReply::finished, this, [this, reply, query, youtube]() {
    if (m_activeReply == reply) m_activeReply.clear();
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError || query != m_pendingQuery || youtube != m_youtubeMode) {
      return;
    }

    const auto doc = QJsonDocument::fromJson(reply->readAll());
    if (!doc.isArray()) return;
    const auto outer = doc.array();
    if (outer.size() < 2 || !outer.at(1).isArray()) return;

    const QJsonArray items = outer.at(1).toArray();
    QJsonArray types;
    if (outer.size() >= 5 && outer.at(4).isObject()) {
      types = outer.at(4).toObject().value(QStringLiteral("google:suggesttype")).toArray();
    }

    std::vector<WebSuggestion> suggestions;
    suggestions.reserve(MAX_SUGGESTIONS);
    for (int i = 0; i < items.size(); ++i) {
      const QString s = items.at(i).toString().trimmed();
      if (s.isEmpty() || s.compare(query, Qt::CaseInsensitive) == 0) continue;
      const bool isNav = i < types.size() && types.at(i).toString() == QLatin1String("NAVIGATION");
      suggestions.push_back({.text = s, .isNavigation = isNav});
      if (suggestions.size() >= MAX_SUGGESTIONS) break;
    }

    m_lastFetchedQuery = query;
    m_lastWasYoutube = youtube;
    m_lastSuggestions = suggestions;
    emit suggestionsReady(query, suggestions);
  });
}

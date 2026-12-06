#pragma once
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <vector>

class QNetworkReply;

struct WebSuggestion {
  QString text;
  bool isNavigation = false;
};

class WebSuggestClient : public QObject {
  Q_OBJECT

signals:
  void suggestionsReady(const QString &query, const std::vector<WebSuggestion> &suggestions);

public:
  explicit WebSuggestClient(QObject *parent = nullptr);
  ~WebSuggestClient() override;

  void setYoutubeMode(bool enabled) { m_youtubeMode = enabled; }
  void setFilterPrefixes(bool filter) { m_filterPrefixes = filter; }

  void requestSuggestions(const QString &query);
  void clear();

private:
  void abortActiveReply();
  void fetchNow();

  static constexpr int DEBOUNCE_MS = 35;
  static constexpr int MAX_SUGGESTIONS = 8;

  QNetworkAccessManager m_nam;
  QTimer m_debounce;
  QPointer<QNetworkReply> m_activeReply;
  QString m_pendingQuery;
  QString m_lastFetchedQuery;
  std::vector<WebSuggestion> m_lastSuggestions;
  bool m_youtubeMode = false;
  bool m_filterPrefixes = true;
  bool m_lastWasYoutube = false;
};

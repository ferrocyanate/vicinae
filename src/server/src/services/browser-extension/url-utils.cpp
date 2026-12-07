#include "url-utils.hpp"
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <unordered_set>

namespace vicinae::browser {

namespace {

bool startsWithCI(std::string_view s, std::string_view prefix) {
  if (s.size() < prefix.size()) return false;
  return std::ranges::equal(s.substr(0, prefix.size()), prefix, [](char a, char b) {
    return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
  });
}

bool containsProtocolSep(std::string_view s) { return s.find("://") != std::string_view::npos; }

bool isTrackingQueryParam(const QString &key) {
  const QString lower = key.toLower();
  if (lower.startsWith(QStringLiteral("utm_")) || lower.startsWith(QStringLiteral("mtm_")) ||
      lower.startsWith(QStringLiteral("pk_")) || lower.startsWith(QStringLiteral("__cft__")) ||
      lower.startsWith(QStringLiteral("__tn__"))) {
    return true;
  }

  static const std::unordered_set<std::string> exactParams = {
      "fbclid",   "gclid",  "dclid",        "gbraid",        "wbraid",     "mc_cid",
      "mc_eid",   "igshid", "msclkid",      "ref_src",       "ref_url",    "si",
      "spm",      "_hsenc", "_hsmi",        "mkt_tok",       "vero_conv",  "vero_id",
      "yclid",    "twclid", "ttclid",       "li_fat_id",     "rb_clickid", "s_kwcid",
      "wickedid", "__s",    "share_app_id", "share_link_id", "oly_enc_id", "oly_anon_id",
  };

  return exactParams.contains(lower.toStdString());
}

std::string trimCopy(std::string_view s) {
  const auto first = s.find_first_not_of(" \t\r\n");
  if (first == std::string_view::npos) return {};
  const auto last = s.find_last_not_of(" \t\r\n");
  return std::string{s.substr(first, last - first + 1)};
}

std::string escapeMarkdownBrackets(std::string_view title) {
  std::string out;
  out.reserve(title.size());
  for (char c : title) {
    if (c == '[' || c == ']') out.push_back('\\');
    out.push_back(c);
  }
  return out;
}

} // namespace

bool isHttpUrl(std::string_view url) { return startsWithCI(url, "http://") || startsWithCI(url, "https://"); }

bool isInternalUrl(std::string_view url) {
  return startsWithCI(url, "chrome://") || startsWithCI(url, "chrome-extension://") ||
         startsWithCI(url, "brave://") || startsWithCI(url, "vivaldi://") || startsWithCI(url, "edge://") ||
         startsWithCI(url, "about:") || startsWithCI(url, "devtools://");
}

std::string stripTrackingParams(std::string_view raw) {
  if (!isHttpUrl(raw)) return std::string{raw};

  QUrl url = QUrl::fromEncoded(QByteArray::fromRawData(raw.data(), static_cast<qsizetype>(raw.size())),
                               QUrl::TolerantMode);
  if (!url.isValid() || !url.hasQuery()) return std::string{raw};

  QUrlQuery query(url);
  const auto items = query.queryItems(QUrl::FullyEncoded);
  QUrlQuery filtered;
  bool removedAny = false;

  for (const auto &[k, v] : items) {
    const QString decodedKey = QUrl::fromPercentEncoding(k.toUtf8());
    if (isTrackingQueryParam(decodedKey)) {
      removedAny = true;
      continue;
    }
    filtered.addQueryItem(k, v);
  }

  if (!removedAny) return std::string{raw};

  if (filtered.isEmpty()) {
    url.setQuery(QString());
  } else {
    url.setQuery(filtered);
  }
  return url.toEncoded().toStdString();
}

std::string canonicalizeUrl(std::string_view raw, bool stripFragment) {
  const std::string cleaned = stripTrackingParams(raw);
  QUrl url = QUrl::fromEncoded(
      QByteArray::fromRawData(cleaned.data(), static_cast<qsizetype>(cleaned.size())), QUrl::TolerantMode);
  if (!url.isValid()) return trimCopy(cleaned);

  url.setScheme(url.scheme().toLower());
  if (!url.host().isEmpty()) { url.setHost(url.host().toLower()); }
  if ((url.scheme() == QStringLiteral("http") && url.port() == 80) ||
      (url.scheme() == QStringLiteral("https") && url.port() == 443)) {
    url.setPort(-1);
  }

  QString path = url.path();
  while (path.size() > 1 && path.endsWith(u'/')) {
    path.chop(1);
  }
  if (path.isEmpty() && !url.host().isEmpty()) { path = QStringLiteral("/"); }
  if (!path.isEmpty()) { url.setPath(path); }

  if (stripFragment) { url.setFragment(QString()); }

  return url.toEncoded().toStdString();
}

std::string extractHost(std::string_view raw) {
  QUrl url = QUrl::fromEncoded(QByteArray::fromRawData(raw.data(), static_cast<qsizetype>(raw.size())),
                               QUrl::TolerantMode);
  if (!url.isValid()) return {};
  QString host = url.host().toLower();
  if (host.startsWith(QStringLiteral("www."))) { host = host.mid(4); }
  if (!host.isEmpty()) return host.toStdString();
  return url.scheme().toLower().toStdString();
}

std::optional<std::string> normalizeNavigableUrl(std::string_view input) {
  const std::string trimmed = trimCopy(input);
  if (trimmed.empty()) return std::nullopt;
  if (trimmed.find_first_of(" \t\r\n") != std::string::npos) return std::nullopt;

  if (containsProtocolSep(trimmed) || isInternalUrl(trimmed) || startsWithCI(trimmed, "about:") ||
      startsWithCI(trimmed, "file:")) {
    return trimmed;
  }

  const auto slashPos = trimmed.find('/');
  const std::string_view authority = slashPos == std::string::npos
                                         ? std::string_view{trimmed}
                                         : std::string_view{trimmed}.substr(0, slashPos);

  const bool isLocalhost = authority == "localhost" || authority.starts_with("localhost:");
  const bool hasDot = authority.find('.') != std::string_view::npos && !authority.starts_with('.') &&
                      !authority.ends_with('.');

  if (isLocalhost) { return std::string{"http://"} + trimmed; }
  if (hasDot) { return std::string{"https://"} + trimmed; }

  return std::nullopt;
}

std::string browserInternalScheme(std::string_view browserName, std::string_view engine) {
  auto containsCI = [](std::string_view hay, std::string_view needle) {
    if (hay.size() < needle.size()) return false;
    auto it = std::ranges::search(hay, needle, [](char a, char b) {
      return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    });
    return !it.empty();
  };

  if (containsCI(browserName, "brave")) return "brave";
  if (containsCI(browserName, "vivaldi")) return "vivaldi";
  if (containsCI(browserName, "opera")) return "opera";
  Q_UNUSED(engine);
  return "chrome";
}

std::vector<InternalBrowserPage> internalBrowserPages(std::string_view scheme) {
  const std::string s = scheme.empty() ? std::string{"chrome"} : std::string{scheme};
  static constexpr std::pair<const char *, const char *> kPages[] = {
      {"Settings", "settings"},
      {"Extensions", "extensions"},
      {"History", "history"},
      {"Downloads", "downloads"},
      {"Bookmarks", "bookmarks"},
      {"Flags / Experiments", "flags"},
      {"Password Manager", "password-manager"},
      {"New Tab", "newtab"},
      {"Version", "version"},
      {"Inspect Devices", "inspect"},
      {"Apps", "apps"},
      {"Components", "components"},
      {"Site Engagement", "site-engagement"},
      {"Media Internals", "media-internals"},
  };
  std::vector<InternalBrowserPage> out;
  out.reserve(std::size(kPages));
  for (const auto &[title, slug] : kPages) {
    out.push_back({.title = title, .url = std::format("{}://{}", s, slug)});
  }
  return out;
}

std::string buildWebSearchUrl(std::string_view query, bool lucky) {
  const QByteArray encoded =
      QUrl::toPercentEncoding(QString::fromUtf8(query.data(), static_cast<qsizetype>(query.size())));
  const std::string encodedStr(encoded.constData(), static_cast<size_t>(encoded.size()));
  if (lucky) { return std::format("https://www.google.com/search?q={}&btnI=1", encodedStr); }
  return std::format("https://www.google.com/search?q={}", encodedStr);
}

namespace {

QString decodeBasicHtmlEntities(QString text) {
  text.replace(QStringLiteral("&amp;"), QStringLiteral("&"), Qt::CaseInsensitive);
  text.replace(QStringLiteral("&#38;"), QStringLiteral("&"));
  text.replace(QStringLiteral("&#x26;"), QStringLiteral("&"), Qt::CaseInsensitive);
  text.replace(QStringLiteral("&quot;"), QStringLiteral("\""), Qt::CaseInsensitive);
  text.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
  return text.trimmed();
}

bool isGoogleMainSearchHost(const QString &hostLower) {
  if (hostLower == QLatin1String("google.com") || hostLower == QLatin1String("www.google.com")) return true;
  static const QRegularExpression re(QStringLiteral("^(?:www\\.)?google\\.[a-z]{2,}(?:\\.[a-z]{2})?$"));
  return re.match(hostLower).hasMatch();
}

bool isGoogleDomain(const QString &hostLower) {
  if (isGoogleMainSearchHost(hostLower)) return true;
  if (hostLower.endsWith(QLatin1String(".google.com"))) return true;
  static const QRegularExpression subRe(
      QStringLiteral("^[a-z0-9-]+\\.google\\.[a-z]{2,}(?:\\.[a-z]{2})?$"));
  return subRe.match(hostLower).hasMatch();
}

bool isGoogleNonDestinationUrl(const QUrl &url, const QString &hostLower) {
  if (!isGoogleDomain(hostLower)) return false;
  const QString path = url.path().toLower();
  if (path.startsWith(QLatin1String("/sorry")) || path.startsWith(QLatin1String("/httpservice")) ||
      path.startsWith(QLatin1String("/preferences")) || path == QLatin1String("/webhp")) {
    return true;
  }
  if (isGoogleMainSearchHost(hostLower) && path.startsWith(QLatin1String("/search")) &&
      QUrlQuery(url).hasQueryItem(QStringLiteral("q"))) {
    return true;
  }
  return false;
}

std::optional<std::string> unwrapLuckyCandidate(const QString &raw, int depth = 0, bool fromHtml = false) {
  if (depth >= 4) return std::nullopt;
  const QString cleaned = fromHtml ? decodeBasicHtmlEntities(raw) : raw.trimmed();
  if (cleaned.isEmpty() || cleaned.startsWith(u'#') || cleaned.startsWith(u"javascript:", Qt::CaseInsensitive) ||
      cleaned.startsWith(u"data:", Qt::CaseInsensitive)) {
    return std::nullopt;
  }

  static const QUrl kGoogleBase(QStringLiteral("https://www.google.com/"));
  QUrl url = QUrl::fromEncoded(cleaned.toUtf8(), QUrl::TolerantMode);
  if (url.isRelative()) { url = kGoogleBase.resolved(url); }
  if (!url.isValid()) return std::nullopt;

  const QString scheme = url.scheme().toLower();
  if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) return std::nullopt;

  const QString host = url.host().toLower();
  if (host.isEmpty()) return std::nullopt;

  if (isGoogleDomain(host)) {
    if (url.path().compare(QLatin1String("/url"), Qt::CaseInsensitive) == 0) {
      const QUrlQuery q(url);
      QString target = q.queryItemValue(QStringLiteral("q"), QUrl::FullyEncoded);
      if (target.isEmpty()) target = q.queryItemValue(QStringLiteral("url"), QUrl::FullyEncoded);
      if (!target.isEmpty()) {
        const QString decodedTarget = QString::fromUtf8(QByteArray::fromPercentEncoding(target.toUtf8()));
        return unwrapLuckyCandidate(decodedTarget, depth + 1, false);
      }
      return std::nullopt;
    }
    if (isGoogleNonDestinationUrl(url, host)) return std::nullopt;
  }

  return url.toEncoded().toStdString();
}

} // namespace

bool isGoogleLuckyUrl(std::string_view url) {
  const QUrl qurl = QUrl::fromEncoded(QByteArray::fromRawData(url.data(), static_cast<qsizetype>(url.size())),
                                      QUrl::TolerantMode);
  if (!qurl.isValid()) return false;
  if (!isGoogleDomain(qurl.host().toLower())) return false;
  const QUrlQuery q(qurl);
  return q.hasQueryItem(QStringLiteral("btnI"));
}

bool isGoogleChallengeOrSearchLoopUrl(std::string_view url) {
  const QUrl qurl = QUrl::fromEncoded(QByteArray::fromRawData(url.data(), static_cast<qsizetype>(url.size())),
                                      QUrl::TolerantMode);
  if (!qurl.isValid()) return false;
  return isGoogleNonDestinationUrl(qurl, qurl.host().toLower());
}

std::string luckyFallbackSearchUrl(std::string_view luckyUrl) {
  const QUrl qurl = QUrl::fromEncoded(
      QByteArray::fromRawData(luckyUrl.data(), static_cast<qsizetype>(luckyUrl.size())), QUrl::TolerantMode);
  if (!qurl.isValid()) return std::string{luckyUrl};
  const QUrlQuery q(qurl);
  const QString encodedQuery = q.queryItemValue(QStringLiteral("q"), QUrl::FullyEncoded);
  if (encodedQuery.isEmpty()) return std::string{luckyUrl};
  return std::format("https://www.google.com/search?q={}", encodedQuery.toStdString());
}

std::optional<std::string> extractGoogleLuckyTarget(int httpStatus, std::string_view locationHeader,
                                                    std::string_view htmlBody) {
  if (!locationHeader.empty()) {
    const QString loc = QString::fromUtf8(locationHeader.data(), static_cast<qsizetype>(locationHeader.size()));
    const QUrl locUrl = QUrl::fromEncoded(loc.toUtf8(), QUrl::TolerantMode);
    if (locUrl.isValid() && isGoogleNonDestinationUrl(locUrl, locUrl.host().toLower())) {
      return std::nullopt;
    }
    if (auto unwrapped = unwrapLuckyCandidate(loc, 0, false)) { return unwrapped; }
    if (httpStatus >= 300 && httpStatus < 400) { return std::nullopt; }
  }

  if (htmlBody.empty()) return std::nullopt;
  const QString body = QString::fromUtf8(htmlBody.data(), static_cast<qsizetype>(htmlBody.size()));

  if (body.contains(QLatin1String("/httpservice/retry/enablejs"), Qt::CaseInsensitive) ||
      body.contains(QLatin1String("/sorry/index"), Qt::CaseInsensitive)) {
    return std::nullopt;
  }

  static const QRegularExpression metaTagRe(QStringLiteral("<meta\\b[^>]*>"),
                                            QRegularExpression::CaseInsensitiveOption);
  static const QRegularExpression httpEquivRefreshRe(
      QStringLiteral("http-equiv\\s*=\\s*(?:[\"']\\s*refresh\\s*[\"']|refresh\\b)"),
      QRegularExpression::CaseInsensitiveOption);
  static const QRegularExpression contentUrlRe(
      QStringLiteral("content\\s*=\\s*(?:[\"'][^\"']*?url\\s*=\\s*([^\"';>\\s]+)[\"']|[^\\s>]*?url=([^\"';>\\s]+))"),
      QRegularExpression::CaseInsensitiveOption);

  auto metaIt = metaTagRe.globalMatch(body);
  while (metaIt.hasNext()) {
    const QString tag = metaIt.next().captured(0);
    if (!httpEquivRefreshRe.match(tag).hasMatch()) continue;
    if (const auto cm = contentUrlRe.match(tag); cm.hasMatch()) {
      const QString rawTarget = !cm.captured(1).isEmpty() ? cm.captured(1) : cm.captured(2);
      if (auto unwrapped = unwrapLuckyCandidate(rawTarget, 0, true)) { return unwrapped; }
    }
  }

  const bool looksLikeRedirectNotice = body.contains(QLatin1String("Redirect Notice"), Qt::CaseInsensitive) ||
                                       body.contains(QLatin1String("Redirecting you"), Qt::CaseInsensitive);

  static const QRegularExpression hrefRe(QStringLiteral("<a[^>]+href\\s*=\\s*[\"']([^\"']+)[\"']"),
                                         QRegularExpression::CaseInsensitiveOption);
  auto it = hrefRe.globalMatch(body);
  while (it.hasNext()) {
    const QString href = decodeBasicHtmlEntities(it.next().captured(1));
    const QUrl hrefUrl = QUrl::fromEncoded(href.toUtf8(), QUrl::TolerantMode);
    const bool isRedirectLink =
        hrefUrl.isValid() && hrefUrl.path().compare(QLatin1String("/url"), Qt::CaseInsensitive) == 0 &&
        (hrefUrl.isRelative() || isGoogleDomain(hrefUrl.host().toLower()));
    if (!looksLikeRedirectNotice && !isRedirectLink) continue;
    if (auto unwrapped = unwrapLuckyCandidate(href, 0, false)) { return unwrapped; }
  }

  return std::nullopt;
}

std::string formatMarkdownLink(std::string_view title, std::string_view url, bool sanitizeUrl) {
  const std::string finalUrl = sanitizeUrl ? stripTrackingParams(url) : std::string{url};
  const std::string label = title.empty() ? finalUrl : escapeMarkdownBrackets(title);
  return std::format("[{}]({})", label, finalUrl);
}

std::string formatOrgLink(std::string_view title, std::string_view url, bool sanitizeUrl) {
  const std::string finalUrl = sanitizeUrl ? stripTrackingParams(url) : std::string{url};
  if (title.empty()) return std::format("[[{}]]", finalUrl);
  return std::format("[[{}][{}]]", finalUrl, title);
}

std::string formatBytes(double bytes) {
  if (bytes < 0) return "Unknown";
  static constexpr const char *units[] = {"B", "KB", "MB", "GB", "TB"};
  int idx = 0;
  double val = bytes;
  while (val >= 1024.0 && idx < 4) {
    val /= 1024.0;
    ++idx;
  }
  if (idx == 0) return std::format("{} B", static_cast<long long>(std::llround(val)));
  return std::format("{:.1f} {}", val, units[idx]);
}

std::string formatDuration(double seconds) {
  if (!std::isfinite(seconds) || seconds < 0) return "0:00";
  const long long total = static_cast<long long>(seconds);
  const long long hrs = total / 3600;
  const long long mins = (total % 3600) / 60;
  const long long secs = total % 60;
  if (hrs > 0) return std::format("{}:{:02d}:{:02d}", hrs, mins, secs);
  return std::format("{}:{:02d}", mins, secs);
}

std::string formatPlaybackRate(double rate) {
  const double rounded = std::round(rate * 100.0) / 100.0;
  if (std::abs(rounded - std::round(rounded)) < 1e-6) { return std::format("{:.1f}x", rounded); }
  if (std::abs(rounded * 10.0 - std::round(rounded * 10.0)) < 1e-6) {
    return std::format("{:.1f}x", rounded);
  }
  return std::format("{:.2f}x", rounded);
}

std::string sanitizeFilenameComponent(std::string_view name) {
  const std::string trimmed = trimCopy(name);
  std::string out;
  out.reserve(trimmed.size());
  for (char c : trimmed) {
    if (c == '/' || c == '\\' || c == '\0') continue;
    out.push_back(c);
  }
  if (out == "." || out == "..") return {};
  return out;
}

} // namespace vicinae::browser

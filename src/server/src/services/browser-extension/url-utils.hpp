#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vicinae::browser {

struct InternalBrowserPage {
  std::string title;
  std::string url;
};

std::string stripTrackingParams(std::string_view url);
std::string canonicalizeUrl(std::string_view url, bool stripFragment = false);
std::string extractHost(std::string_view url);
bool isInternalUrl(std::string_view url);
bool isHttpUrl(std::string_view url);
std::optional<std::string> normalizeNavigableUrl(std::string_view input);

std::string browserInternalScheme(std::string_view browserName, std::string_view engine = {});
std::vector<InternalBrowserPage> internalBrowserPages(std::string_view scheme);
std::string buildWebSearchUrl(std::string_view query, bool lucky = false);
bool isGoogleLuckyUrl(std::string_view url);
bool isGoogleChallengeOrSearchLoopUrl(std::string_view url);
std::string luckyFallbackSearchUrl(std::string_view luckyUrl);
std::optional<std::string> extractGoogleLuckyTarget(int httpStatus, std::string_view locationHeader,
                                                    std::string_view htmlBody);

std::string formatMarkdownLink(std::string_view title, std::string_view url, bool sanitizeUrl = true);
std::string formatOrgLink(std::string_view title, std::string_view url, bool sanitizeUrl = true);

std::string formatBytes(double bytes);
std::string formatDuration(double seconds);
std::string formatPlaybackRate(double rate);
std::string sanitizeFilenameComponent(std::string_view name);

} // namespace vicinae::browser

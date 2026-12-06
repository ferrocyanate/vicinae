#include "local-state-store.hpp"
#include "url-utils.hpp"
#include <algorithm>
#include <cmath>
#include <glaze/glaze.hpp>
#include <system_error>
#include <vector>

namespace vicinae::browser {

namespace {
constexpr glz::opts STORE_READ_OPTS{.error_on_unknown_keys = false};
}

BrowserLocalStateStore::BrowserLocalStateStore(std::filesystem::path filePath)
    : m_filePath(std::move(filePath)) {
  load();
}

BrowserLocalStateStore::~BrowserLocalStateStore() {
  if (m_dirty) flush();
}

void BrowserLocalStateStore::load() {
  if (m_filePath.empty()) return;
  std::error_code ec;
  if (!std::filesystem::exists(m_filePath, ec)) return;

  LocalStateData loaded;
  std::string buffer;
  if (glz::read_file_json<STORE_READ_OPTS>(loaded, m_filePath.string(), buffer) == glz::error_code::none) {
    m_data = std::move(loaded);
  }
}

bool BrowserLocalStateStore::flush() {
  if (m_filePath.empty()) return false;
  std::error_code ec;
  if (m_filePath.has_parent_path()) {
    std::filesystem::create_directories(m_filePath.parent_path(), ec);
    if (ec) return false;
  }

  std::string json;
  if (glz::write_json(m_data, json)) return false;

  const auto tmpPath = m_filePath.string() + ".tmp";
  if (glz::write_file_json(m_data, tmpPath, json)) return false;

  std::filesystem::rename(tmpPath, m_filePath, ec);
  if (ec) return false;

  m_dirty = false;
  return true;
}

double BrowserLocalStateStore::computeScore(const FrecencyEntry &entry, int64_t nowMs) {
  if (entry.visits == 0) return 0.0;
  const int64_t ageMs = std::max<int64_t>(0, nowMs - entry.lastVisitMs);
  constexpr int64_t HOUR_MS = 3600LL * 1000LL;
  constexpr int64_t DAY_MS = 24LL * HOUR_MS;

  double recencyWeight = 8.0;
  if (ageMs < 4 * HOUR_MS) {
    recencyWeight = 100.0;
  } else if (ageMs < DAY_MS) {
    recencyWeight = 70.0;
  } else if (ageMs < 7 * DAY_MS) {
    recencyWeight = 45.0;
  } else if (ageMs < 30 * DAY_MS) {
    recencyWeight = 20.0;
  }

  return std::log1p(static_cast<double>(std::min(entry.visits, 200u))) * recencyWeight * 5.0;
}

void BrowserLocalStateStore::pruneFrecencyIfNeeded(int64_t nowMs) {
  if (m_data.frecency.size() <= MAX_FRECENCY_ENTRIES) return;

  std::vector<std::pair<double, std::string>> ranked;
  ranked.reserve(m_data.frecency.size());
  for (const auto &[url, entry] : m_data.frecency) {
    ranked.emplace_back(computeScore(entry, nowMs), url);
  }
  std::ranges::sort(ranked, [](const auto &a, const auto &b) { return a.first > b.first; });
  for (size_t i = MAX_FRECENCY_ENTRIES; i < ranked.size(); ++i) {
    m_data.frecency.erase(ranked[i].second);
  }
}

void BrowserLocalStateStore::recordVisit(std::string_view url, int64_t nowMs) {
  const std::string key = canonicalizeUrl(url);
  if (key.empty()) return;

  auto &entry = m_data.frecency[key];
  entry.visits = entry.visits + 1;
  entry.lastVisitMs = std::max(entry.lastVisitMs, nowMs);
  pruneFrecencyIfNeeded(nowMs);
  m_dirty = true;
}

double BrowserLocalStateStore::frecencyScore(std::string_view url, int64_t nowMs) const {
  const std::string key = canonicalizeUrl(url);
  const auto it = m_data.frecency.find(key);
  if (it == m_data.frecency.end()) return 0.0;
  return computeScore(it->second, nowMs);
}

void BrowserLocalStateStore::setTabAlias(std::string_view tabRuntimeKey, std::string_view url,
                                         std::string alias) {
  const auto trimFirst = alias.find_first_not_of(" \t\r\n");
  if (trimFirst == std::string::npos) {
    alias.clear();
  } else {
    const auto trimLast = alias.find_last_not_of(" \t\r\n");
    alias = alias.substr(trimFirst, trimLast - trimFirst + 1);
  }

  const std::string canon = canonicalizeUrl(url);
  if (alias.empty()) {
    m_runtimeAliases.erase(std::string{tabRuntimeKey});
    if (!canon.empty()) m_data.urlAliases.erase(canon);
  } else {
    m_runtimeAliases[std::string{tabRuntimeKey}] = alias;
    if (!canon.empty()) m_data.urlAliases[canon] = alias;
  }
  m_dirty = true;
  flush();
}

std::optional<std::string> BrowserLocalStateStore::tabAlias(std::string_view tabRuntimeKey,
                                                            std::string_view url) const {
  if (const auto it = m_runtimeAliases.find(std::string{tabRuntimeKey}); it != m_runtimeAliases.end()) {
    return it->second;
  }
  const std::string canon = canonicalizeUrl(url);
  if (const auto it = m_data.urlAliases.find(canon); it != m_data.urlAliases.end()) { return it->second; }
  return std::nullopt;
}

void BrowserLocalStateStore::removeRuntimeTabAlias(std::string_view tabRuntimeKey) {
  m_runtimeAliases.erase(std::string{tabRuntimeKey});
}

} // namespace vicinae::browser

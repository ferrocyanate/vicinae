#pragma once
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace vicinae::browser {

struct FrecencyEntry {
  uint32_t visits = 0;
  int64_t lastVisitMs = 0;
};

struct LocalStateData {
  std::unordered_map<std::string, FrecencyEntry> frecency;
  std::unordered_map<std::string, std::string> urlAliases;
};

class BrowserLocalStateStore {
public:
  static constexpr size_t MAX_FRECENCY_ENTRIES = 2000;

  explicit BrowserLocalStateStore(std::filesystem::path filePath);
  ~BrowserLocalStateStore();

  BrowserLocalStateStore(const BrowserLocalStateStore &) = delete;
  BrowserLocalStateStore &operator=(const BrowserLocalStateStore &) = delete;

  static int64_t currentEpochMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
  }

  void recordVisit(std::string_view url, int64_t nowMs = currentEpochMs());
  double frecencyScore(std::string_view url, int64_t nowMs = currentEpochMs()) const;

  void setTabAlias(std::string_view tabRuntimeKey, std::string_view url, std::string alias);
  std::optional<std::string> tabAlias(std::string_view tabRuntimeKey, std::string_view url) const;
  void removeRuntimeTabAlias(std::string_view tabRuntimeKey);

  bool flush();

private:
  void load();
  void pruneFrecencyIfNeeded(int64_t nowMs);
  static double computeScore(const FrecencyEntry &entry, int64_t nowMs);

  std::filesystem::path m_filePath;
  LocalStateData m_data;
  std::unordered_map<std::string, std::string> m_runtimeAliases;
  bool m_dirty = false;
};

} // namespace vicinae::browser

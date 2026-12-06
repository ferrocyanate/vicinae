#include "builtins/browser/browser-icons-ui.hpp"
#include <QUrl>
#include <algorithm>
#include <array>

namespace vicinae::browser_ui {

namespace {

struct IconImageCache {
  uint64_t generation = 0;
  std::array<ImageURL, BrowserIconsRegistry::kCount> plain{};
  std::array<ImageURL, BrowserIconsRegistry::kCount> rounded{};
};

void ensureCacheFresh(IconImageCache &cache) {
  const auto *reg = BrowserIconsRegistry::instance();
  const uint64_t gen = reg->generation();
  if (cache.generation == gen) return;

  for (size_t i = 0; i < BrowserIconsRegistry::kCount; ++i) {
    const auto id = static_cast<BrowserIconId>(i);
    ImageURL base = ImageURL::builtinByName(reg->iconNameFor(id));
    if (const auto c = reg->colorFor(id)) { base.setFill(*c); }
    cache.plain[i] = base;
    base.setMask(OmniPainter::RoundedRectangleMask);
    cache.rounded[i] = base;
  }
  cache.generation = gen;
}

IconImageCache &cacheInstance() {
  static IconImageCache s_cache;
  return s_cache;
}

} // namespace

const ImageURL &browserIconImage(BrowserIconId id, bool rounded) {
  auto &cache = cacheInstance();
  ensureCacheFresh(cache);
  const size_t idx = static_cast<size_t>(id);
  return rounded ? cache.rounded[idx] : cache.plain[idx];
}

ImageURL browserIconWithColor(BrowserIconId id, const std::optional<ColorLike> &fallbackColor, bool rounded) {
  const auto *reg = BrowserIconsRegistry::instance();
  if (reg->colorFor(id).has_value() || !fallbackColor.has_value()) { return browserIconImage(id, rounded); }
  ImageURL url = ImageURL::builtinByName(reg->iconNameFor(id)).setFill(*fallbackColor);
  if (rounded) url.setMask(OmniPainter::RoundedRectangleMask);
  return url;
}

ImageURL browserUrlIcon(const std::string &url, BrowserIconId fallbackId, bool rounded) {
  if (const QUrl qurl(QString::fromStdString(url));
      qurl.isValid() && std::ranges::contains(std::initializer_list{"https", "http"}, qurl.scheme())) {
    ImageURL out = ImageURL::favicon(qurl.host()).withFallback(browserIconImage(fallbackId, rounded));
    if (rounded) out.setMask(OmniPainter::RoundedRectangleMask);
    return out;
  }
  return browserIconImage(fallbackId, rounded);
}

} // namespace vicinae::browser_ui

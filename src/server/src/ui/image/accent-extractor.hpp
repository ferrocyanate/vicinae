#pragma once
#include <QColor>
#include <QImage>
#include <algorithm>
#include <array>
#include <cmath>

namespace ImageAccent {

/**
 * Extracts a vivid dominant accent color from an icon image for transient
 * chromatic splashes and border highlights. Skips near-grayscale pixels so
 * white/dark backgrounds do not wash out vibrant logos, and normalizes
 * saturation/lightness so highlights remain legible on both dark and light glass.
 */
inline QColor extractDominantAccent(const QImage &source, bool darkTheme = true) {
  if (source.isNull() || source.width() <= 0 || source.height() <= 0) return {};

  QImage sampled =
      (source.width() > 24 || source.height() > 24)
          ? source.scaled(16, 16, Qt::IgnoreAspectRatio, Qt::FastTransformation)
          : source;
  if (sampled.format() != QImage::Format_ARGB32 && sampled.format() != QImage::Format_ARGB32_Premultiplied) {
    sampled = sampled.convertToFormat(QImage::Format_ARGB32);
  }
  if (sampled.format() == QImage::Format_ARGB32_Premultiplied) {
    sampled = sampled.convertToFormat(QImage::Format_ARGB32);
  }

  struct HueBucket {
    double weight = 0.0;
    double rSum = 0.0;
    double gSum = 0.0;
    double bSum = 0.0;
  };
  static constexpr int NUM_BUCKETS = 18; // 20-degree hue bins
  std::array<HueBucket, NUM_BUCKETS> buckets{};

  for (int y = 0; y < sampled.height(); ++y) {
    const auto *row = reinterpret_cast<const QRgb *>(sampled.constScanLine(y));
    for (int x = 0; x < sampled.width(); ++x) {
      const QRgb px = row[x];
      const int a = qAlpha(px);
      if (a < 48) continue;

      const QColor c(qRed(px), qGreen(px), qBlue(px));
      int h = 0;
      int s = 0;
      int v = 0;
      c.getHsv(&h, &s, &v);
      if (h < 0 || s < 38 || v < 38) continue;

      const double satNorm = s / 255.0;
      const double valNorm = v / 255.0;
      // Favor rich mid-to-bright chroma while down-weighting ultra-dark/pale edge pixels.
      const double lightnessBoost = 1.0 - std::abs(valNorm - 0.68) * 0.65;
      const double weight = (a / 255.0) * (0.25 + std::pow(satNorm, 1.45)) * std::max(0.25, lightnessBoost);

      const int bucketIdx = std::clamp((h * NUM_BUCKETS) / 360, 0, NUM_BUCKETS - 1);
      auto &bucket = buckets[bucketIdx];
      bucket.weight += weight;
      bucket.rSum += c.red() * weight;
      bucket.gSum += c.green() * weight;
      bucket.bSum += c.blue() * weight;
    }
  }

  const HueBucket *best = nullptr;
  for (const auto &bucket : buckets) {
    if (bucket.weight > 0.0 && (!best || bucket.weight > best->weight)) { best = &bucket; }
  }
  if (!best) return {};

  QColor result(static_cast<int>(std::lround(best->rSum / best->weight)),
                static_cast<int>(std::lround(best->gSum / best->weight)),
                static_cast<int>(std::lround(best->bSum / best->weight)));

  int h = 0;
  int s = 0;
  int l = 0;
  result.getHsl(&h, &s, &l);
  if (h < 0) return {};

  const int clampedSat = std::clamp(s, 150, 245);
  const int clampedLight = darkTheme ? std::clamp(l, 120, 175) : std::clamp(l, 95, 150);
  return QColor::fromHsl(h, clampedSat, clampedLight);
}

} // namespace ImageAccent

#pragma once
#include <QByteArray>
#include <QByteArrayView>
#include <QCryptographicHash>
#include <QImage>
#include <string_view>

namespace vicinae::favicon {

// Google /s2/favicons returns a 16x16 default Earth globe PNG (726 bytes) when a site has no icon.
inline constexpr qsizetype kGooglePlaceholderPngBytes = 726;
inline constexpr int kGooglePlaceholderSize = 16;

inline constexpr std::string_view kGooglePlaceholderPngSha256Hex =
    "59bfe9bc385ad69f50793ce4a53397316d7a875a7148a63c16df9b674c6cda64";

inline constexpr std::string_view kGooglePlaceholderRgbaPremulSha256Hex =
    "a27fac9e0cf2c50305693843b7fa1cff3d19431f53236612a676ae5f1e4ad025";

inline bool isGooglePlaceholderPng(QByteArrayView data) {
  if (data.size() != kGooglePlaceholderPngBytes) return false;
  const QByteArray hex = QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
  return std::string_view(hex.constData(), static_cast<size_t>(hex.size())) == kGooglePlaceholderPngSha256Hex;
}

inline bool isGooglePlaceholderImage(const QImage &src) {
  if (src.isNull() || src.width() != kGooglePlaceholderSize || src.height() != kGooglePlaceholderSize) {
    return false;
  }
  const QImage rgba = src.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
  QCryptographicHash hash(QCryptographicHash::Sha256);
  const qsizetype rowBytes = static_cast<qsizetype>(rgba.width()) * 4;
  for (int y = 0; y < rgba.height(); ++y) {
    hash.addData(QByteArrayView(rgba.constScanLine(y), rowBytes));
  }
  const QByteArray hex = hash.result().toHex();
  return std::string_view(hex.constData(), static_cast<size_t>(hex.size())) ==
         kGooglePlaceholderRgbaPremulSha256Hex;
}

} // namespace vicinae::favicon

#pragma once
#include "builtins/browser/browser-icons-registry.hpp"
#include "ui/image/url.hpp"
#include <string>

namespace vicinae::browser_ui {

const ImageURL &browserIconImage(BrowserIconId id, bool rounded = true);
ImageURL browserIconWithColor(BrowserIconId id, const std::optional<ColorLike> &fallbackColor,
                              bool rounded = true);
ImageURL browserUrlIcon(const std::string &url, BrowserIconId fallbackId, bool rounded = true);

} // namespace vicinae::browser_ui

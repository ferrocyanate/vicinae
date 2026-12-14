#pragma once
#include <QGuiApplication>
#include "environment.hpp"
#include <qwindow.h>
#include <wayland-client-protocol.h>
#include <qpa/qplatformnativeinterface.h>

namespace QtWaylandUtils {
struct ScopedRegion {
  explicit ScopedRegion(wl_region *region) : m_region(region) {}
  ~ScopedRegion() {
    if (m_region) wl_region_destroy(m_region);
  }

  operator wl_region *() const { return m_region; }

  wl_region *m_region;
};

inline wl_surface *getWindowSurface(QWindow *win) {
  if (!Environment::isWaylandSession()) return nullptr;
  auto iface = qApp->platformNativeInterface();
  return static_cast<wl_surface *>(iface->nativeResourceForWindow("surface", win));
}

inline ScopedRegion createRoundedRegion(QRect region, int radius) {
  auto wayland = qApp->nativeInterface<QNativeInterface::QWaylandApplication>();
  const auto wlregion = wl_compositor_create_region(wayland->compositor());
  const int w = region.width();
  const int h = region.height();
  const int r = std::max(0, std::min({radius, w / 2, h / 2}));

  wl_region_add(wlregion, region.x(), region.y(), w, h);

  const int x0 = region.x();
  const int y0 = region.y();

  const auto computeCut = [r](int row) {
    return r - static_cast<int>(std::sqrt(static_cast<double>((r * r) - ((r - row) * (r - row)))));
  };

  int i = 0;
  while (i < r) {
    const int cut = computeCut(i);
    int runEnd = i + 1;
    while (runEnd < r && computeCut(runEnd) == cut) {
      ++runEnd;
    }

    if (cut > 0) {
      const int runH = runEnd - i;
      wl_region_subtract(wlregion, x0, y0 + i, cut, runH);
      wl_region_subtract(wlregion, x0 + w - cut, y0 + i, cut, runH);
      wl_region_subtract(wlregion, x0, y0 + h - runEnd, cut, runH);
      wl_region_subtract(wlregion, x0 + w - cut, y0 + h - runEnd, cut, runH);
    }

    i = runEnd;
  }

  return ScopedRegion(wlregion);
}

}; // namespace QtWaylandUtils

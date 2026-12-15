// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/image/tilegrid.h"

#include <QSet>
#include <algorithm>
#include <cmath>

namespace owl::external::qt::image {

namespace {

// a / 2^shift, rounded up.
int halved(int a, int shift) { return (a + (1 << shift) - 1) >> shift; }

// The square of the distance between two points.
double distance2(QPointF a, QPointF b) {
  const QPointF d = a - b;
  return d.x() * d.x() + d.y() * d.y();
}

}  // namespace

TileGrid::TileGrid(QSize image_size, QSize view_pixels)
    : image_size_(image_size) {
  // A level fits once both sides are within the view's; never more levels
  // than the bits of a side (a 1-pixel level always fits).
  while (level_count_ < 31) {
    const QSize size = levelSize(level_count_ - 1);
    if (size.width() <= view_pixels.width() &&
        size.height() <= view_pixels.height()) {
      break;
    }
    ++level_count_;
  }
}

QSize TileGrid::levelSize(int level) const {
  return {halved(image_size_.width(), level),
          halved(image_size_.height(), level)};
}

int TileGrid::levelFor(double zoom) const {
  if (!(zoom > 0) || zoom >= 1) return 0;
  // 2^level <= 1 / zoom: each pixel shown still has one of the level's.
  const int level = static_cast<int>(std::floor(std::log2(1.0 / zoom)));
  return std::clamp(level, 0, coarsest());
}

QRect TileGrid::tileRect(const TileKey& key) const {
  const QSize size = levelSize(key.level);
  const int x = key.column * kTileSize;
  const int y = key.row * kTileSize;
  return {x, y, std::min(kTileSize, size.width() - x),
          std::min(kTileSize, size.height() - y)};
}

QRectF TileGrid::tileArea(const TileKey& key) const {
  const QRect rect = tileRect(key);
  const double scale = static_cast<double>(1 << key.level);
  const QRectF area(rect.x() * scale, rect.y() * scale, rect.width() * scale,
                    rect.height() * scale);
  // The last level pixel may stand for less than scale pixels of the picture.
  return area.intersected(
      QRectF(0, 0, image_size_.width(), image_size_.height()));
}

QList<TileKey> TileGrid::tilesIn(int level, const QRectF& area) const {
  const QRectF inside =
      area.intersected(QRectF(0, 0, image_size_.width(), image_size_.height()));
  if (inside.isEmpty()) return {};
  const double scale = static_cast<double>(1 << level);
  const double span = kTileSize * scale;  // A tile, in pixels of level 0.
  const QSize size = levelSize(level);
  const int columns = (size.width() + kTileSize - 1) / kTileSize;
  const int rows = (size.height() + kTileSize - 1) / kTileSize;
  // The tiles touched by the area: its right and bottom edges are open.
  const int left =
      std::clamp(static_cast<int>(inside.left() / span), 0, columns - 1);
  const int top =
      std::clamp(static_cast<int>(inside.top() / span), 0, rows - 1);
  const int right =
      std::clamp(static_cast<int>(std::ceil(inside.right() / span)) - 1, left,
                 columns - 1);
  const int bottom = std::clamp(
      static_cast<int>(std::ceil(inside.bottom() / span)) - 1, top, rows - 1);
  QList<TileKey> keys;
  keys.reserve((right - left + 1) * (bottom - top + 1));
  for (int row = top; row <= bottom; ++row) {
    for (int column = left; column <= right; ++column) {
      keys.append({level, column, row});
    }
  }
  const QPointF centre = inside.center();
  std::ranges::stable_sort(keys, [&](const TileKey& a, const TileKey& b) {
    return distance2(tileArea(a).center(), centre) <
           distance2(tileArea(b).center(), centre);
  });
  return keys;
}

QList<TileKey> TileGrid::wanted(const QRectF& visible, double zoom,
                                QPointF direction, double ahead,
                                double behind) const {
  return wantedAt(levelFor(zoom), visible, direction, ahead, behind);
}

QList<TileKey> TileGrid::wantedAt(int level, const QRectF& visible,
                                  QPointF direction, double ahead,
                                  double behind) const {
  level = std::clamp(level, 0, coarsest());
  QList<TileKey> keys = tilesIn(level, visible);
  QSet<TileKey> seen(keys.begin(), keys.end());
  // Whatever an area adds, past what is already wanted.
  const auto add = [&](const QRectF& area) {
    for (const TileKey& key : tilesIn(level, area)) {
      if (!seen.contains(key)) {
        seen.insert(key);
        keys.append(key);
      }
    }
  };
  // Ahead, then behind, one axis at a time: the screens past the visible
  // edge towards the motion and away from it.
  const double dx = direction.x();
  const double dy = direction.y();
  if (dy != 0) {
    const double h = visible.height();
    const double down = dy > 0 ? ahead : behind;
    const double up = dy > 0 ? behind : ahead;
    QRectF after(visible.left(), visible.bottom(), visible.width(), down * h);
    QRectF before(visible.left(), visible.top() - up * h, visible.width(),
                  up * h);
    add(dy > 0 ? after : before);
    add(dy > 0 ? before : after);
  }
  if (dx != 0) {
    const double w = visible.width();
    const double right = dx > 0 ? ahead : behind;
    const double left = dx > 0 ? behind : ahead;
    QRectF after(visible.right(), visible.top(), right * w, visible.height());
    QRectF before(visible.left() - left * w, visible.top(), left * w,
                  visible.height());
    add(dx > 0 ? after : before);
    add(dx > 0 ? before : after);
  }
  return keys;
}

}  // namespace owl::external::qt::image

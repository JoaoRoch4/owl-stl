// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::image::TileGrid: the levels and tiles of a picture drawn
// in blocks of GPU texture, the first piece of owl::qt-image (the user,
// 2026-12-15: "Vai pelo mosaico de texturas com o ASTC depois", "coloca ele
// na STL e só chama pelo código do app").
#ifndef OWL_EXTERNAL_QT_IMAGE_TILEGRID_H
#define OWL_EXTERNAL_QT_IMAGE_TILEGRID_H

#include <QHashFunctions>
#include <QList>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <compare>

namespace owl::external::qt::image {

/** One tile: its level (0 = the picture's own pixels) and place in it. */
struct TileKey {
  int level = 0;
  int column = 0;
  int row = 0;

  friend auto operator<=>(const TileKey&, const TileKey&) = default;
};

/** For QHash and QSet. */
inline size_t qHash(const TileKey& key, size_t seed = 0) noexcept {
  return qHashMulti(seed, key.level, key.column, key.row);
}

/**
 * The levels and tiles of a picture, as plain arithmetic. Level 0 is the
 * picture's own pixels; each level is half the one before, and the last is
 * the first that fits the view whole. Each level is cut into tiles of
 * kTileSize pixels (the last row and column smaller).
 */
class TileGrid {
 public:
  /** A tile's side in pixels of its level. */
  static constexpr int kTileSize = 512;

  /**
   * image_size: the picture's pixels (as shown, EXIF rotation applied).
   * view_pixels: the screen's area in device pixels, which sets the coarsest
   * level.
   */
  TileGrid(QSize image_size, QSize view_pixels);

  /** How many levels: 1 for a picture that already fits the view. */
  int levelCount() const { return level_count_; }

  /** The last, coarsest level: the whole picture in the view. */
  int coarsest() const { return level_count_ - 1; }

  /** A level's size in pixels: the picture's, halved level times, rounded up.
   */
  QSize levelSize(int level) const;

  /**
   * The level to draw at zoom (pixels shown per pixel of the picture): the
   * coarsest that still has a pixel for each pixel shown, between 0 and
   * coarsest().
   */
  int levelFor(double zoom) const;

  /** A tile's rectangle in pixels of its own level. */
  QRect tileRect(const TileKey& key) const;

  /** A tile's rectangle in pixels of level 0 (the picture's). */
  QRectF tileArea(const TileKey& key) const;

  /**
   * The tiles of level that cover area (in pixels of level 0), the nearest
   * to its centre first.
   */
  QList<TileKey> tilesIn(int level, const QRectF& area) const;

  /**
   * What to have for a view: the tiles of visible (in pixels of level 0) at
   * the level for zoom, then, while scrolling, those of the next ahead
   * screens towards direction and of the behind screens away from it. A still
   * view (direction (0, 0)) wants only its own tiles. No tile twice.
   */
  QList<TileKey> wanted(const QRectF& visible, double zoom, QPointF direction,
                        double ahead = 2, double behind = 1) const;

  /** As wanted(), at a level chosen by the caller (a decoder's cap). */
  QList<TileKey> wantedAt(int level, const QRectF& visible, QPointF direction,
                          double ahead = 2, double behind = 1) const;

 private:
  QSize image_size_;
  int level_count_ = 1;
};

}  // namespace owl::external::qt::image

#endif  // OWL_EXTERNAL_QT_IMAGE_TILEGRID_H

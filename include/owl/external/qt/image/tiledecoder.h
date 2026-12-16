// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::image::TileDecoder: reads a picture's tiles on a thread
// of its own, for the image viewer of owl::qt-image (the user, 2026-12-15:
// "Vai pelo visualizador próprio de ponta a ponta usando a gpu").
#ifndef OWL_EXTERNAL_QT_IMAGE_TILEDECODER_H
#define OWL_EXTERNAL_QT_IMAGE_TILEDECODER_H

#include <QImage>
#include <QList>
#include <QMetaType>
#include <QObject>
#include <QSize>
#include <QString>
#include <memory>

#include "owl/async/worker.h"
#include "owl/external/qt/image/tilegrid.h"

namespace owl::external::qt::image {

/**
 * One decoded tile. The pixels are a QImage for now; a GPU-compressed tile
 * (ASTC 4×4, the plan for after the viewer) replaces image here, and
 * TiledImage uploads whichever it gets.
 */
struct TileImage {
  TileKey key;        /**< The tile, at the level it was decoded. */
  QImage image;       /**< Its pixels, the tile's own size. */
  int generation = 0; /**< The open() it belongs to. */
};

/**
 * Reads tiles of one picture off the GUI thread. Formats whose reader can
 * read a region (JPEG) give each tile on its own; the others are read one
 * whole level at a time, kept (one level only) and cut, and never at a level
 * finer than fits maxLevelBytes. The picture is turned as its EXIF
 * orientation says: every size and tile is the turned one.
 *
 * One tile is read at a time; request() replaces the tiles still waiting.
 * Each open() starts a generation, and nothing of an older one is emitted.
 */
class TileDecoder : public QObject {
  Q_OBJECT

 public:
  /** The default cap on one whole level read at once: 128 MB. */
  static constexpr qint64 kMaxLevelBytes = qint64{128} * 1024 * 1024;

  explicit TileDecoder(QObject* parent = nullptr);
  ~TileDecoder() override;

  /** Starts reading path: opened() or failed() follows. */
  void open(const QString& path);

  /** The tiles wanted now, first first; drops those not yet started. */
  void request(const QList<TileKey>& keys);

  /** Forgets the picture; nothing more is emitted for it. */
  void close();

  /** The cap on a whole level read at once, for formats with no region. */
  void setMaxLevelBytes(qint64 bytes);

  /**
   * The finest level tiles are read at: 0 when the format reads regions,
   * else the first level whose RGBA pixels fit maxLevelBytes. A finer key
   * is served by the tile of this level that covers it.
   */
  [[nodiscard]] int finestLevel() const;

  /** The current open()'s generation. */
  [[nodiscard]] int generation() const { return generation_; }

 signals:
  /** The picture opened: its size, already turned. */
  void opened(QSize size, int generation);
  /** The picture, or one of its tiles, could not be read. */
  void failed(QString reason, int generation);
  /** One tile is ready. */
  void decoded(owl::external::qt::image::TileImage tile);

 private:
  struct Source;
  struct Outcome;

  void pump();
  void finish(Outcome outcome);
  [[nodiscard]] TileKey servable(const TileKey& key) const;

  int generation_ = 0;
  bool opened_ = false;  // The current generation's open() has answered.
  bool busy_ = false;    // A tile is being read.
  bool region_ = false;  // The format reads regions.
  QSize size_;
  qint64 max_level_bytes_ = kMaxLevelBytes;
  QList<TileKey> pending_;
  std::shared_ptr<Source> source_;  // Touched by the worker's tasks only.
  // Last: destroyed first, so its thread is joined before the rest goes.
  owl::async::Worker worker_;
};

}  // namespace owl::external::qt::image

Q_DECLARE_METATYPE(owl::external::qt::image::TileImage)

#endif  // OWL_EXTERNAL_QT_IMAGE_TILEDECODER_H

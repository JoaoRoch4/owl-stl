// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/image/tiledecoder.h"

#include <QImageIOHandler>
#include <QImageReader>
#include <QPoint>
#include <QRect>
#include <QTransform>
#include <algorithm>
#include <cstdlib>
#include <utility>

#include "owl/external/qt/async/async.h"

namespace owl::external::qt::image {

namespace {

using Turn = QImageIOHandler::Transformations;

// Whether the turn swaps width and height.
bool sideways(Turn turn) {
  return turn.testFlag(QImageIOHandler::TransformationRotate90);
}

QSize turnSize(QSize size, Turn turn) {
  return sideways(turn) ? size.transposed() : size;
}

// Turns pixels read as stored into the way they are shown. Qt's order (its
// qt_imageTransform): mirror and flip first, then a quarter turn clockwise.
QImage turned(QImage image, Turn turn) {
  Qt::Orientations flips;
  if (turn.testFlag(QImageIOHandler::TransformationMirror)) {
    flips |= Qt::Horizontal;
  }
  if (turn.testFlag(QImageIOHandler::TransformationFlip)) {
    flips |= Qt::Vertical;
  }
  if (flips) image = image.flipped(flips);
  if (sideways(turn)) image = image.transformed(QTransform().rotate(90));
  return image;
}

// The rectangle of the stored picture (raw, as stored) that a rectangle of
// the shown one comes from: the turn undone, corner by corner.
QRect unturned(QRect shown, Turn turn, QSize raw) {
  const auto back = [&](int u, int v) {
    // Undo the quarter turn: shown (u, v) = (H - y, x).
    int x = sideways(turn) ? v : u;
    int y = sideways(turn) ? raw.height() - u : v;
    if (turn.testFlag(QImageIOHandler::TransformationMirror)) {
      x = raw.width() - x;
    }
    if (turn.testFlag(QImageIOHandler::TransformationFlip)) {
      y = raw.height() - y;
    }
    return QPoint(x, y);
  };
  // Edges, not pixels: the far corner is one past the last pixel.
  const QPoint a = back(shown.left(), shown.top());
  const QPoint b =
      back(shown.left() + shown.width(), shown.top() + shown.height());
  return {QPoint(std::min(a.x(), b.x()), std::min(a.y(), b.y())),
          QSize(std::abs(a.x() - b.x()), std::abs(a.y() - b.y()))};
}

// A reader that leaves the turning to us: clip rectangles are in the stored
// picture's coordinates.
void plain(QImageReader& reader) { reader.setAutoTransform(false); }

}  // namespace

/** The picture as the worker sees it; only the worker's tasks touch it. */
struct TileDecoder::Source {
  QString path;
  Turn turn = QImageIOHandler::TransformationNone;
  QSize raw;    // As stored.
  QSize shown;  // As shown: raw, turned.
  bool region = false;
  int level = -1;  // The whole level kept, for formats with no region.
  QImage kept;
};

/** What a task hands back to the GUI thread. */
struct TileDecoder::Outcome {
  enum class Kind { kOpened, kFailed, kTile };
  Kind kind = Kind::kFailed;
  bool from_tile = false;
  int generation = 0;
  QSize size;
  bool region = false;
  QString reason;
  TileImage tile;

  // Opens src: its size, turn and whether it reads regions.
  static Outcome readOpen(Source& src, int generation) {
    Outcome out;
    out.generation = generation;
    QImageReader reader(src.path);
    plain(reader);
    if (!reader.canRead()) {
      out.reason = reader.errorString();
      return out;
    }
    src.raw = reader.size();
    src.turn = reader.transformation();
    src.region = reader.supportsOption(QImageIOHandler::ClipRect);
    if (!src.raw.isValid()) {
      // A format that only knows its size once read: read it once.
      const QImage whole = reader.read();
      if (whole.isNull()) {
        out.reason = reader.errorString();
        return out;
      }
      src.raw = whole.size();
      src.region = false;
    }
    src.shown = turnSize(src.raw, src.turn);
    out.kind = Kind::kOpened;
    out.size = src.shown;
    out.region = src.region;
    return out;
  }

  // Reads one tile of src.
  static Outcome readTile(Source& src, TileKey key, int generation) {
    Outcome out;
    out.generation = generation;
    out.from_tile = true;
    const TileGrid grid(src.shown, QSize(1, 1));
    const QRect rect = grid.tileRect(key);
    QImage image;
    if (src.region) {
      QImageReader reader(src.path);
      plain(reader);
      reader.setClipRect(
          unturned(grid.tileArea(key).toRect(), src.turn, src.raw));
      if (key.level > 0) reader.setScaledSize(turnSize(rect.size(), src.turn));
      image = turned(reader.read(), src.turn);
      if (image.isNull()) out.reason = reader.errorString();
    } else {
      if (src.level != key.level) {
        src.kept = QImage();  // Never two levels at once.
        src.level = -1;
        QImageReader reader(src.path);
        plain(reader);
        if (key.level > 0) {
          reader.setScaledSize(turnSize(grid.levelSize(key.level), src.turn));
        }
        src.kept = turned(reader.read(), src.turn);
        if (src.kept.isNull()) {
          out.reason = reader.errorString();
        } else {
          src.level = key.level;
        }
      }
      if (!src.kept.isNull()) image = src.kept.copy(rect);
    }
    if (image.isNull()) {
      if (out.reason.isEmpty()) out.reason = QStringLiteral("unreadable tile");
      return out;
    }
    // A scaled read may land a pixel off the tile's size.
    if (image.size() != rect.size()) {
      image = image.scaled(rect.size(), Qt::IgnoreAspectRatio,
                           Qt::SmoothTransformation);
    }
    out.kind = Kind::kTile;
    out.tile = {key, std::move(image), generation};
    return out;
  }
};

TileDecoder::TileDecoder(QObject* parent) : QObject(parent) {
  qRegisterMetaType<TileImage>();
}

TileDecoder::~TileDecoder() = default;

void TileDecoder::open(const QString& path) {
  close();
  source_ = std::make_shared<Source>();
  source_->path = path;
  const int generation = generation_;
  owl::external::qt::async::run(
      worker_, this,
      [src = source_, generation] {
        return Outcome::readOpen(*src, generation);
      },
      [this](Outcome outcome) { finish(std::move(outcome)); });
}

void TileDecoder::request(const QList<TileKey>& keys) {
  pending_ = keys;
  pump();
}

void TileDecoder::close() {
  ++generation_;
  opened_ = false;
  region_ = false;
  size_ = QSize();
  pending_.clear();
  source_.reset();
}

void TileDecoder::setMaxLevelBytes(qint64 bytes) {
  max_level_bytes_ = std::max<qint64>(bytes, 1);
}

int TileDecoder::finestLevel() const {
  if (region_ || !size_.isValid()) return 0;
  const TileGrid grid(size_, QSize(1, 1));
  for (int level = 0; level < grid.coarsest(); ++level) {
    const QSize size = grid.levelSize(level);
    if (qint64{size.width()} * size.height() * 4 <= max_level_bytes_) {
      return level;
    }
  }
  return grid.coarsest();
}

TileKey TileDecoder::servable(const TileKey& key) const {
  const int finest = finestLevel();
  if (key.level >= finest) return key;
  const int shift = finest - key.level;
  return {finest, key.column >> shift, key.row >> shift};
}

void TileDecoder::pump() {
  if (!opened_ || busy_ || pending_.isEmpty() || !source_) return;
  const TileKey key = servable(pending_.takeFirst());
  busy_ = true;
  const int generation = generation_;
  owl::external::qt::async::run(
      worker_, this,
      [src = source_, key, generation] {
        return Outcome::readTile(*src, key, generation);
      },
      [this](Outcome outcome) { finish(std::move(outcome)); });
}

void TileDecoder::finish(Outcome outcome) {
  // A tile frees the reader whichever open() it was for.
  if (outcome.from_tile) busy_ = false;
  if (outcome.generation == generation_) {
    switch (outcome.kind) {
      case Outcome::Kind::kOpened:
        opened_ = true;
        size_ = outcome.size;
        region_ = outcome.region;
        emit opened(size_, generation_);
        break;
      case Outcome::Kind::kFailed:
        emit failed(outcome.reason, generation_);
        break;
      case Outcome::Kind::kTile:
        emit decoded(std::move(outcome.tile));
        break;
    }
  }
  pump();
}

}  // namespace owl::external::qt::image

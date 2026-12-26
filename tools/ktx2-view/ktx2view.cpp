// SPDX-License-Identifier: BSD-3-Clause
#include "ktx2view.h"

#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QQuickWindow>
#include <QSGImageNode>
#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "owl/external/qt/async/async.h"
#include "owl/image/exr.h"
#include "owl/image/image.h"
#include "owl/texture/texture.h"

namespace {

using owl::texture::Gpu;
using owl::texture::KtxImg;
using owl::texture::KtxTex;

constexpr qreal kLargest = 64;

QString nameOf(Gpu format) {
  switch (format) {
    case Gpu::kAstc4x4:
      return QStringLiteral("ASTC 4×4");
    case Gpu::kAstc6x6:
      return QStringLiteral("ASTC 6×6");
    case Gpu::kAstc8x8:
      return QStringLiteral("ASTC 8×8");
    case Gpu::kRgba16f:
      return QStringLiteral("RGBA16F");
    case Gpu::kRgba8:
      break;
  }
  return QStringLiteral("RGBA8");
}

/** RGBA8 pixels, copied: an ASTC file's are only decoded in passing. */
QImage imageOf(std::span<const std::byte> pixels, QSize size) {
  QImage image(size, QImage::Format_RGBA8888_Premultiplied);
  const auto to = std::as_writable_bytes(
      std::span(image.bits(), static_cast<std::size_t>(image.sizeInBytes())));
  std::ranges::copy(pixels.first(to.size()), to.begin());
  return image;
}

/** What the GPU would have of file. */
owl::texture::KtxTexResult sentOf(const KtxImg& file) {
  auto floats = file.transcode(Gpu::kRgba16f, 0);
  return floats ? std::move(floats) : file.transcode(Gpu::kAstc4x4, 0);
}

/** Every level of file as pixels, to be seen. Light brighter than white is
 * white here. */
owl::texture::Result<QList<QImage>> imagesOf(const KtxImg& file,
                                             const KtxTex& sent) {
  const auto sizeOf = [](const owl::texture::Level& level) {
    return QSize(static_cast<int>(level.width), static_cast<int>(level.height));
  };
  QList<QImage> made;
  if (sent.format() == Gpu::kRgba16f) {
    const owl::image::ExrProcessing processing(owl::image::ExrValues::kLight);
    for (std::size_t i = 0; i < sent.levels().size(); ++i) {
      const auto exr = owl::texture::exrOf(sent, i);
      if (!exr) return std::unexpected(exr.error());
      const owl::image::Pixels pixels = processing.pixels(*exr);
      const auto size =
          pixels.stride * static_cast<std::size_t>(pixels.size.height);
      made.append(
          imageOf(std::span(pixels.row(0), size), sizeOf(sent.levels()[i])));
    }
    return made;
  }
  const auto pixels = file.transcode(Gpu::kRgba8, 0);
  if (!pixels) return std::unexpected(pixels.error());
  for (const owl::texture::Level& level : pixels->levels()) {
    made.append(imageOf(level.bytes, sizeOf(level)));
  }
  return made;
}

/** One channel of from, as greys: a skin's numbers, each on its own. */
QImage channelOf(const QImage& from, int which) {
  // Straight, or the alpha would darken the others.
  const QImage straight = from.convertToFormat(QImage::Format_RGBA8888);
  QImage grey(from.size(), QImage::Format_Grayscale8);
  for (int y = 0; y < from.height(); ++y) {
    const std::span pixels(straight.constScanLine(y),
                           static_cast<std::size_t>(from.width()) * 4);
    const std::span to(grey.scanLine(y),
                       static_cast<std::size_t>(from.width()));
    for (std::size_t x = 0; x < to.size(); ++x) {
      to[x] = pixels[(x * 4) + static_cast<std::size_t>(which)];
    }
  }
  return grey;
}

}  // namespace

Ktx2View::Ktx2View(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
  setClip(true);
}

QStringList Ktx2View::channels() {
  return {tr("All"), tr("Red"), tr("Green"), tr("Blue"), tr("Alpha")};
}

QString Ktx2View::name() const {
  return files_.isEmpty() ? QString()
                          : QFileInfo(files_.at(current_)).fileName();
}

QString Ktx2View::levelSize() const {
  if (shown_.levels.isEmpty()) return {};
  const QSize size = shown_.levels.at(level_).size();
  return QStringLiteral("%1 × %2").arg(size.width()).arg(size.height());
}

void Ktx2View::setFiles(const QStringList& files) {
  if (files == files_) return;
  files_ = files;
  current_ = 0;
  emit filesChanged();
  emit currentChanged();
  reload();
}

void Ktx2View::open(const QList<QUrl>& files) {
  QStringList paths;
  for (const QUrl& file : files) paths.append(file.toLocalFile());
  setFiles(paths);
}

void Ktx2View::setCurrent(int current) {
  const auto count = static_cast<int>(files_.size());
  if (count == 0) return;
  const int next = ((current % count) + count) % count;
  if (next == current_) return;
  current_ = next;
  emit currentChanged();
  reload();
}

Ktx2View::Loaded Ktx2View::load(const QString& path) {
  const auto failed = [](const QString& why) {
    return Loaded{.levels = {}, .details = {}, .error = why};
  };
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return failed(file.errorString());
  const QByteArray bytes = file.readAll();
  const auto view = std::as_bytes(std::span(bytes));
  const auto ktx2 = KtxImg::read({view.begin(), view.end()});
  if (!ktx2) return failed(QString::fromStdString(ktx2.error().message));
  // As the GPU would have it, for what it takes; then as pixels, to be seen.
  const auto sent = sentOf(*ktx2);
  if (!sent) return failed(QString::fromStdString(sent.error().message));
  const auto images = imagesOf(*ktx2, *sent);
  if (!images) return failed(QString::fromStdString(images.error().message));
  Loaded loaded;
  loaded.levels = *images;
  const QLocale locale;
  loaded.details =
      tr("%1 × %2, %3, levels: %4. %5 on the disk, %6 on the GPU")
          .arg(sent->width())
          .arg(sent->height())
          .arg(nameOf(sent->format()))
          .arg(loaded.levels.size())
          .arg(
              locale.formattedDataSize(bytes.size()),
              locale.formattedDataSize(static_cast<qint64>(sent->byteCount())));
  return loaded;
}

void Ktx2View::reload() {
  if (files_.isEmpty()) return;
  const QString path = files_.at(current_);
  static_cast<void>(owl::external::qt::async::run(
      reader_, this, [path] { return load(path); },
      [this, path](Loaded read) {
        // Another one was asked for meanwhile.
        if (files_.value(current_) != path) return;
        shown_ = std::move(read);
        level_ = std::clamp(level_, 0, std::max(levels() - 1, 0));
        paintOver();
        emit loaded();
        emit levelChanged();
      }));
}

void Ktx2View::setLevel(int level) {
  const int within = std::clamp(level, 0, std::max(levels() - 1, 0));
  if (within == level_) return;
  level_ = within;
  paintOver();
  emit levelChanged();
}

void Ktx2View::setChannel(int channel) {
  if (channel == channel_ || channel < 0 || channel > 4) return;
  channel_ = channel;
  paintOver();
  emit channelChanged();
}

void Ktx2View::paintOver() {
  const QImage level = shown_.levels.value(level_);
  picture_ =
      level.isNull() || channel_ == 0 ? level : channelOf(level, channel_ - 1);
  stale_ = true;
  update();
}

void Ktx2View::zoomBy(qreal by, QPointF at) {
  const qreal zoom = std::clamp(zoom_ * by, 1.0, kLargest);
  // What is under at stays there.
  const QPointF middle(width() / 2, height() / 2);
  moved_ = at - middle - ((at - middle - moved_) * (zoom / zoom_));
  zoom_ = zoom;
  moveBy(0, 0);
}

void Ktx2View::moveBy(qreal x, qreal y) {
  moved_ += QPointF(x, y);
  // Never out of the window.
  const QSizeF size = place().size();
  const auto within = [](qreal moved, qreal picture, qreal window) {
    const qreal most = std::max((picture - window) / 2, 0.0);
    return std::clamp(moved, -most, most);
  };
  moved_ = {within(moved_.x(), size.width(), width()),
            within(moved_.y(), size.height(), height())};
  update();
}

void Ktx2View::fit() {
  zoom_ = 1;
  moved_ = {};
  update();
}

QRectF Ktx2View::place() const {
  if (shown_.levels.isEmpty()) return {};
  // The largest level's shape: a smaller one is drawn as large.
  const QSizeF size = QSizeF(shown_.levels.first().size())
                          .scaled(this->size(), Qt::KeepAspectRatio) *
                      zoom_;
  return {
      QPointF((width() - size.width()) / 2, (height() - size.height()) / 2) +
          moved_,
      size};
}

void Ktx2View::geometryChange(const QRectF& now, const QRectF& before) {
  QQuickItem::geometryChange(now, before);
  moveBy(0, 0);
}

QSGNode* Ktx2View::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
  if (picture_.isNull() || size().isEmpty()) {
    delete old;
    return nullptr;
  }
  auto* node = static_cast<QSGImageNode*>(old);
  if (node == nullptr) {
    node = window()->createImageNode();
    node->setOwnsTexture(true);
    stale_ = true;
  }
  if (stale_) {
    node->setTexture(window()->createTextureFromImage(
        picture_, QQuickWindow::TextureHasMipmaps));
    stale_ = false;
  }
  const QRectF rect = place();
  const bool enlarged =
      rect.width() * window()->effectiveDevicePixelRatio() > picture_.width();
  node->setFiltering(enlarged ? QSGTexture::Nearest : QSGTexture::Linear);
  node->setMipmapFiltering(enlarged ? QSGTexture::None : QSGTexture::Linear);
  node->setRect(rect);
  return node;
}

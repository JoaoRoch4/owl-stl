// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/film.h"

#include <QBuffer>
#include <QFont>
#include <QMetaObject>
#include <QPainter>
#include <QString>
#include <algorithm>
#include <utility>

#include "owl/external/qt/agent/scene.h"

namespace owl::external::qt::agent {

namespace {

constexpr int kColumns = 4;
/** The band under each frame for its label. */
constexpr int kLabelPx = 24;

}  // namespace

Camera::Camera(QQuickWindow* window, QObject* parent)
    : QObject(parent), window_(window) {
  timer_.setTimerType(Qt::PreciseTimer);
  connect(&timer_, &QTimer::timeout, this, &Camera::grab);
}

bool Camera::take(int frames, int everyMs) {
  if (running_ || window_ == nullptr) return false;
  running_ = true;
  wanted_ = std::max(frames, 1);
  frames_.clear();
  clock_.start();
  if (wanted_ > 1) {
    timer_.setInterval(std::max(everyMs, 1));
    timer_.start();
  }
  grab();
  return true;
}

void Camera::grab() {
  if (!running_) return;
  if (!onScreen(window_)) {
    // Hidden: what was taken is all there is.
    finish();
    return;
  }
  const qint64 at = clock_.elapsed();
  QImage image = window_->grabWindow();
  const QSize logical = window_->size();
  if (image.size() != logical) {
    image =
        image.scaled(logical, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
  }
  image.setDevicePixelRatio(1);
  frames_.append(Frame{image, at});
  if (frames_.size() >= wanted_) finish();
}

void Camera::finish() {
  timer_.stop();
  // Out of take() first, so taken() never comes before take() returns.
  QMetaObject::invokeMethod(
      this,
      [this] {
        running_ = false;
        emit taken(std::exchange(frames_, {}));
      },
      Qt::QueuedConnection);
}

QImage composeFilm(const QList<Frame>& frames) {
  if (frames.isEmpty()) return {};
  int width = 0;
  int height = 0;
  for (const Frame& frame : frames) {
    width = std::max(width, frame.image.width());
    height = std::max(height, frame.image.height());
  }
  const int columns = std::min<int>(kColumns, frames.size());
  const int rows = (static_cast<int>(frames.size()) + kColumns - 1) / kColumns;
  const int row_height = height + kLabelPx;
  QImage film(columns * width, rows * row_height, QImage::Format_RGB32);
  film.fill(Qt::black);
  QPainter painter(&film);
  QFont font = painter.font();
  font.setPixelSize(kLabelPx - 8);
  painter.setFont(font);
  painter.setPen(Qt::white);
  const qint64 first = frames.constFirst().atMs;
  for (qsizetype i = 0; i < frames.size(); ++i) {
    const int x = static_cast<int>(i % kColumns) * width;
    const int y = static_cast<int>(i / kColumns) * row_height;
    painter.drawImage(QPoint(x, y), frames.at(i).image);
    const double seconds =
        static_cast<double>(frames.at(i).atMs - first) / 1000.0;
    painter.drawText(QRect(x, y + height, width, kLabelPx), Qt::AlignCenter,
                     QStringLiteral("+%1 s").arg(seconds, 0, 'f', 1));
  }
  painter.end();
  return film;
}

QByteArray png(const QImage& image) {
  QByteArray bytes;
  QBuffer buffer(&bytes);
  buffer.open(QIODevice::WriteOnly);
  image.save(&buffer, "PNG");
  return bytes;
}

}  // namespace owl::external::qt::agent

// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/settle.h"

#include <QJsonValue>
#include <algorithm>
#include <cmath>
#include <functional>

#include "owl/external/qt/agent/scene.h"

namespace owl::external::qt::agent {

namespace {

/** A 100 ms look, for a screen that draws no frames. */
constexpr int kRecheckMs = 100;

bool isFlickable(const QQuickItem* item) {
  return item->inherits("QQuickFlickable");
}

/** Whether a visible Flickable of the tree under item is moving. */
bool anyMoving(const QQuickItem* item) {
  if (!item->isVisible()) return false;
  if (isFlickable(item) && item->property("moving").toBool()) return true;
  const QList<QQuickItem*> children = item->childItems();
  return std::ranges::any_of(children, anyMoving);
}

}  // namespace

Settle::Settle(QQuickWindow* window, QObject* parent)
    : QObject(parent), window_(window) {
  recheck_.setInterval(kRecheckMs);
  connect(&recheck_, &QTimer::timeout, this, &Settle::check);
  if (window != nullptr) {
    // Emitted on the render thread: queued to this one.
    connect(window, &QQuickWindow::frameSwapped, this, &Settle::check,
            Qt::QueuedConnection);
  }
}

void Settle::watch(QQuickItem* target, int timeoutMs) {
  target_ = target;
  flickable_ = flickableOf(target);
  timeout_ms_ = std::clamp(timeoutMs, 0, kMaxWaitMs);
  still_ = 0;
  last_ = look();
  watching_ = true;
  clock_.start();
  recheck_.start();
}

void Settle::cancel() {
  watching_ = false;
  recheck_.stop();
}

Settle::Look Settle::look() const {
  Look now;
  if (target_ != nullptr) {
    now.rect = target_->mapRectToScene(target_->boundingRect());
  }
  if (flickable_ != nullptr) {
    now.content = QPointF(flickable_->property("contentX").toDouble(),
                          flickable_->property("contentY").toDouble());
  }
  if (window_ != nullptr && window_->contentItem() != nullptr) {
    now.moving = anyMoving(window_->contentItem());
  }
  return now;
}

void Settle::check() {
  if (!watching_) return;
  if (!onScreen(window_)) {
    finish(QJsonObject{{QStringLiteral("hidden"), true}});
    return;
  }
  const Look now = look();
  still_ = now == last_ && !now.moving ? still_ + 1 : 0;
  last_ = now;
  if (still_ >= kStillFrames) {
    finish(QJsonObject{{QStringLiteral("settledInMs"), clock_.elapsed()}});
  } else if (clock_.elapsed() >= timeout_ms_) {
    finish(QJsonObject{{QStringLiteral("timedOut"), true}});
  }
}

void Settle::finish(QJsonObject result) {
  watching_ = false;
  recheck_.stop();
  if (target_ != nullptr) {
    QJsonObject after = describe(target_);
    if (flickable_ != nullptr) {
      after.insert(QStringLiteral("contentX"),
                   flickable_->property("contentX").toDouble());
      after.insert(QStringLiteral("contentY"),
                   flickable_->property("contentY").toDouble());
    }
    result.insert(QStringLiteral("after"), after);
  }
  emit settled(result);
}

QQuickItem* flickableOf(QQuickItem* item) {
  for (QQuickItem* at = item; at != nullptr; at = at->parentItem()) {
    if (isFlickable(at)) return at;
  }
  return nullptr;
}

std::optional<Stroke> scrollStroke(QQuickItem* flickable, double pages,
                                   double dp, bool fling) {
  QQuickItem* list = flickableOf(flickable);
  if (list == nullptr) return std::nullopt;
  const QRectF rect = list->mapRectToScene(list->boundingRect());
  const double wanted = pages != 0 ? pages * rect.height() : dp;
  const double most = rect.height() * 0.8;
  const double distance = std::clamp(wanted, -most, most);
  // The content goes on (down) as the finger goes up.
  const QPointF middle = rect.center();
  Stroke stroke;
  stroke.from = QPointF(middle.x(), middle.y() + distance / 2);
  stroke.to = QPointF(middle.x(), middle.y() - distance / 2);
  stroke.ms =
      fling ? 120 : std::max(300, static_cast<int>(std::abs(distance) * 4));
  return stroke;
}

}  // namespace owl::external::qt::agent

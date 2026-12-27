// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/finger.h"

#include <QtTest/qtestmouse.h>
#include <QtTest/qtesttouch.h>

#include <QJsonArray>
#include <QJsonValue>
#include <QTimer>
#include <algorithm>
#include <cmath>

#include "owl/external/qt/agent/scene.h"

namespace owl::external::qt::agent {

namespace {

QJsonArray pair(QPointF point) { return QJsonArray{point.x(), point.y()}; }

}  // namespace

Finger::Finger(QQuickWindow* window, QObject* parent)
    : QObject(parent),
      window_(window),
      device_(QTest::createTouchDevice()),
      mouse_base_(QTest::lastMouseTimestamp) {
  clock_.start();
}

bool Finger::stroke(const Stroke& stroke, Path path) {
  if (busy_ || window_ == nullptr) return false;
  busy_ = true;
  path_ = path;
  stroke_ = stroke;
  stroke_.ms = std::max(stroke.ms, 1);
  const QPointF from = onWindow(stroke.from);
  pressed_ = hitAt(window_, from);
  had_item_ = pressed_ != nullptr;
  hit_ = describe(pressed_);
  step_ = 0;
  steps_ = 0;
  if (stroke.from != stroke.to) {
    // Steps of at most kStepMs and kStepPx, so a list sees a drag pass the
    // threshold it starts moving at, and a fling its real speed.
    const QPointF to = onWindow(stroke.to);
    const double distance = std::hypot(to.x() - from.x(), to.y() - from.y());
    steps_ = std::max({1, static_cast<int>(std::ceil(distance / kStepPx)),
                       static_cast<int>(std::ceil(
                           static_cast<double>(stroke_.ms) / kStepMs))});
  }
  pressed_at_ = clock_.elapsed();
  last_ = from;
  send(Phase::kPress, from);
  scheduleStep();
  return true;
}

void Finger::scheduleStep() {
  // A move's time is its share of the stroke; the release comes at the end.
  const qint64 at =
      steps_ == 0 || step_ >= steps_
          ? stroke_.ms
          : static_cast<qint64>(stroke_.ms) * (step_ + 1) / steps_;
  const qint64 wait = std::max<qint64>(0, pressed_at_ + at - clock_.elapsed());
  QTimer::singleShot(std::chrono::milliseconds(wait), Qt::PreciseTimer, this,
                     &Finger::step);
}

void Finger::step() {
  if (step_ < steps_) {
    ++step_;
    const QPointF from = stroke_.from;
    const QPointF at = from + (stroke_.to - from) * step_ / steps_;
    last_ = onWindow(at);
    send(Phase::kMove, last_);
    scheduleStep();
    return;
  }
  // The window may have shrunk since the last move.
  last_ = onWindow(last_);
  send(Phase::kRelease, last_);
  busy_ = false;
  emit done(QJsonObject{
      {QStringLiteral("hit"), had_item_ ? QJsonValue(hit_) : QJsonValue()},
      {QStringLiteral("from"), pair(onWindow(stroke_.from))},
      {QStringLiteral("to"), pair(last_)},
      {QStringLiteral("ms"), clock_.elapsed() - pressed_at_},
      {QStringLiteral("gone"), had_item_ && pressed_.isNull()}});
}

/**
 * Through Qt's window system queue, as a real finger's events come: an event
 * sent straight to the window skips QGuiApplication, and the item that took
 * the press never gets the moves. Touches carry the real time (Qt stamps
 * them); QTest stamps mouse events 1 ms after the last one, so the mouse
 * path moves its stamp to the real time first, never back.
 */
void Finger::send(Phase phase, QPointF point) {
  if (window_ == nullptr) return;
  const QPoint at = point.toPoint();
  if (path_ == Path::kTouch) {
    QTest::QTouchEventSequence touch =
        QTest::touchEvent(window_, device_, false);
    switch (phase) {
      case Phase::kPress:
        touch.press(0, at, window_);
        break;
      case Phase::kMove:
        touch.move(0, at, window_);
        break;
      case Phase::kRelease:
        touch.release(0, at, window_);
        break;
    }
    touch.commit(false);
    return;
  }
  // QTest adds 1 to it for the event.
  QTest::lastMouseTimestamp =
      std::max(QTest::lastMouseTimestamp,
               mouse_base_ + static_cast<int>(clock_.elapsed()) - 1);
  switch (phase) {
    case Phase::kPress:
      QTest::mousePress(window_, Qt::LeftButton, Qt::NoModifier, at, 0);
      break;
    case Phase::kMove:
      QTest::mouseMove(window_, at, 0);
      break;
    case Phase::kRelease:
      QTest::mouseRelease(window_, Qt::LeftButton, Qt::NoModifier, at, 0);
      break;
  }
}

QPointF Finger::onWindow(QPointF point) const {
  // A finger can't leave the screen, and far points would make millions of
  // steps.
  if (window_ == nullptr) return point;
  return {std::clamp(point.x(), 0.0, std::max(0.0, window_->width() - 1.0)),
          std::clamp(point.y(), 0.0, std::max(0.0, window_->height() - 1.0))};
}

}  // namespace owl::external::qt::agent

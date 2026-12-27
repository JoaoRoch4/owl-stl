// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/alarm.h"

#include <QMouseEvent>
#include <QPointerEvent>
#include <algorithm>

namespace owl::external::qt::agent {

namespace {

/**
 * What a person's finger or mouse does on purpose: a mouse resting over a
 * desktop window (a move without a button) doesn't count.
 */
bool isTouch(const QEvent* event) {
  switch (event->type()) {
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TouchCancel:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseButtonDblClick:
    case QEvent::Wheel:
    case QEvent::TabletPress:
    case QEvent::TabletMove:
    case QEvent::TabletRelease:
      return true;
    case QEvent::MouseMove:
      return static_cast<const QMouseEvent*>(event)->buttons() != Qt::NoButton;
    default:
      return false;
  }
}

}  // namespace

Alarm::Alarm(QQuickWindow* window, const QPointingDevice* ours, QObject* parent)
    : QObject(parent), window_(window), ours_(ours) {
  clock_.start();
  if (window != nullptr) window->installEventFilter(this);
}

qint64 Alarm::mark() const { return clock_.elapsed(); }

bool Alarm::touchedSince(qint64 mark) const {
  return last_real_ >= 0 && last_real_ >= mark;
}

qint64 Alarm::lastRealMsAgo() const {
  return last_real_ < 0 ? -1 : mark() - last_real_;
}

void Alarm::lease(int ms) {
  lease_ends_ = mark() + std::clamp(ms, 0, kMaxLeaseMs);
}

bool Alarm::eventFilter(QObject* watched, QEvent* event) {
  if (event->isPointerEvent() && isTouch(event)) {
    const auto* pointer = static_cast<const QPointerEvent*>(event);
    const qint64 now = mark();
    if (pointer->pointingDevice() != ours_ && now >= lease_ends_) {
      last_real_ = now;
    }
  }
  return QObject::eventFilter(watched, event);
}

}  // namespace owl::external::qt::agent

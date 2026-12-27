// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/alarm.h"

namespace owl::external::qt::agent {

Alarm::Alarm(QQuickWindow* window, const QPointingDevice* ours, QObject* parent)
    : QObject(parent), window_(window), ours_(ours) {}

qint64 Alarm::mark() const { return 0; }

bool Alarm::touchedSince(qint64 /*mark*/) const { return true; }

qint64 Alarm::lastRealMsAgo() const { return 0; }

void Alarm::lease(int /*ms*/) {}

bool Alarm::eventFilter(QObject* watched, QEvent* event) {
  return QObject::eventFilter(watched, event);
}

}  // namespace owl::external::qt::agent

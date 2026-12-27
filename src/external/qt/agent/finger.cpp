// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/finger.h"

namespace owl::external::qt::agent {

Finger::Finger(QQuickWindow* window, QObject* parent)
    : QObject(parent), window_(window) {}

bool Finger::stroke(const Stroke& /*stroke*/, Path /*path*/) { return false; }

void Finger::send(Phase /*phase*/, QPointF /*point*/) {}

void Finger::step() {}

QPointF Finger::onWindow(QPointF point) const { return point; }

}  // namespace owl::external::qt::agent

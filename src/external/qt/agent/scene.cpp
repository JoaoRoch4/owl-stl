// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/scene.h"

namespace owl::external::qt::agent {

std::optional<Selector> selectorFrom(const QJsonObject& /*fields*/,
                                     QString* /*why*/) {
  return Selector{};
}

bool onScreen(const QQuickWindow* /*window*/) { return true; }

Lookup lookup(QQuickWindow* /*window*/, const Selector& /*selector*/) {
  return {};
}

QQuickItem* hitAt(QQuickWindow* /*window*/, QPointF /*point*/) {
  return nullptr;
}

QJsonObject describe(const QQuickItem* /*item*/) { return {}; }

QJsonObject treeOf(QQuickWindow* /*window*/) { return {}; }

}  // namespace owl::external::qt::agent

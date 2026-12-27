// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/settle.h"

namespace owl::external::qt::agent {

Settle::Settle(QQuickWindow* window, QObject* parent)
    : QObject(parent), window_(window) {}

void Settle::watch(QQuickItem* /*target*/, int /*timeoutMs*/) {}

Settle::Look Settle::look() const { return {}; }

void Settle::check() {}

void Settle::finish(QJsonObject /*result*/) {}

QQuickItem* flickableOf(QQuickItem* /*item*/) { return nullptr; }

std::optional<Stroke> scrollStroke(QQuickItem* /*flickable*/, double /*pages*/,
                                   double /*dp*/, bool /*fling*/) {
  return std::nullopt;
}

}  // namespace owl::external::qt::agent

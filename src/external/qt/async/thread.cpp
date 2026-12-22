// SPDX-License-Identifier: BSD-3-Clause
// owl::async::thread<QThread> and LoopWatch (owl/external/qt/async/thread.h).
#include "owl/external/qt/async/thread.h"

#include <QAbstractEventDispatcher>
#include <QObject>
#include <QString>
#include <QThread>
#include <chrono>
#include <string_view>

#include "owl/async/registry.h"

namespace owl::async {

thread<QThread>::thread(std::string_view name) : name_(name) {
  // What Qt names the system's thread after.
  setObjectName(QString::fromStdString(name_));
}

void thread<QThread>::finish() {
  requestInterruption();
  quit();
  wait();
}

void thread<QThread>::run() {
  const owl::async::Member member(name_, owl::async::Kind::kQThread);
  work();
}

}  // namespace owl::async

namespace owl::external::qt::async {

LoopWatch::LoopWatch(std::string_view name, std::chrono::milliseconds limit)
    : member_(name, owl::async::Kind::kLoop) {
  QAbstractEventDispatcher* loop = QAbstractEventDispatcher::instance();
  if (loop == nullptr) return;
  // Direct: both are said on this thread, which destroys this.
  awake_ = QObject::connect(
      loop, &QAbstractEventDispatcher::awake, loop,
      [this, limit] { member_.begin("events", limit); }, Qt::DirectConnection);
  block_ = QObject::connect(
      loop, &QAbstractEventDispatcher::aboutToBlock, loop,
      [this] { member_.end(); }, Qt::DirectConnection);
}

LoopWatch::~LoopWatch() {
  QObject::disconnect(awake_);
  QObject::disconnect(block_);
}

}  // namespace owl::external::qt::async

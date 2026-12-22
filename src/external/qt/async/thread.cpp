// SPDX-License-Identifier: BSD-3-Clause
// owl::async::thread<QThread> and LoopWatch (owl/external/qt/async/thread.h).
#include "owl/external/qt/async/thread.h"

#include <QAbstractEventDispatcher>
#include <QObject>
#include <QString>
#include <QThread>
#include <chrono>
#include <stop_token>
#include <string_view>

#include "owl/async/registry.h"

namespace owl::async {

thread<QThread>::thread(std::string_view name) : name_(name) {
  // What Qt names the system's thread after, and its own messages say.
  setObjectName(QString::fromStdString(detail::system_name(name_)));
}

void thread<QThread>::start(Priority priority) {
  // Asked to die before and ended: this is another life.
  if (!isRunning() && stop_.stop_requested()) stop_ = std::stop_source();
  QThread::start(priority);
}

void thread<QThread>::ask_to_die() {
  stop_.request_stop();
  requestInterruption();
  quit();
}

void thread<QThread>::finish() {
  if (!isRunning()) {
    wait();
    return;
  }
  ask_to_die();
  const owl::async::Busy waiting(detail::waiting_for(name_).what());
  wait();
}

void thread<QThread>::run() {
  const std::stop_token stop = stop_.get_token();
  const owl::async::Member member(name_, owl::async::Kind::kQThread, stop);
  work(stop);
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

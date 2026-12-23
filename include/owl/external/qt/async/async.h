// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::async: owl::async for a Qt app (the user, 2026-12-14:
// "Ja cria o owl::async"). run() does the work on a Worker and hands the
// result to a QObject's thread (the GUI's), the way a slot gets a queued
// signal; deliver() only hands a call to that thread.
#ifndef OWL_EXTERNAL_QT_ASYNC_ASYNC_H
#define OWL_EXTERNAL_QT_ASYNC_ASYNC_H

#include <QMetaObject>
#include <QObject>
#include <concepts>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

#include "owl/async/errand.h"
#include "owl/async/worker.h"

namespace owl::external::qt::async {

/**
 * Calls f on context's thread, from its event loop (a queued call). If
 * context is deleted before then, f is dropped. context must be alive
 * while deliver() runs: a task does that by being run by a Worker that
 * context (or what owns it) owns, declared after what the task touches.
 */
template <std::copy_constructible F>
void deliver(QObject* context, F f) {
  QMetaObject::invokeMethod(context, std::move(f), Qt::QueuedConnection);
}
/**
 * The same for a move-only call (one that holds a unique_ptr), in a shared
 * box: Qt keeps a queued call by copy.
 */
template <typename F>
  requires(!std::copy_constructible<F>)
void deliver(QObject* context, F f) {
  deliver(context,
          [box = std::make_shared<F>(std::move(f))] { std::invoke(*box); });
}

/** Work with nothing to hand on. */
template <typename Work>
concept VoidWork = std::is_void_v<std::invoke_result_t<Work&>>;

/**
 * Runs work() on worker, then done(result) (or done() for a void work) on
 * context's thread. The same rule as deliver(): context outlives the
 * worker's tasks. Returns where the task went (Posted::kRanHere once the
 * worker is closed: work ran here, done still comes queued).
 */
template <typename Work, typename Done>
owl::async::Posted run(owl::async::Worker& worker, QObject* context, Work work,
                       Done done) {
  return worker.post(
      [context, work = std::move(work), done = std::move(done)]() mutable {
        deliver(context,
                [done = std::move(done), result = std::invoke(work)]() mutable {
                  std::invoke(done, std::move(result));
                });
      });
}
template <VoidWork Work, typename Done>
owl::async::Posted run(owl::async::Worker& worker, QObject* context, Work work,
                       Done done) {
  return worker.post(
      [context, work = std::move(work), done = std::move(done)]() mutable {
        std::invoke(work);
        deliver(context, std::move(done));
      });
}

/**
 * The same on an errand: a question to Android (a JNI call whose answer is
 * another process's) and what to do with the answer, on context's thread.
 */
template <typename Work, typename Done>
void run(owl::async::Errand& errand, QObject* context, Work work, Done done) {
  static_cast<void>(
      run(errand.worker(), context, std::move(work), std::move(done)));
}

}  // namespace owl::external::qt::async

#endif  // OWL_EXTERNAL_QT_ASYNC_ASYNC_H

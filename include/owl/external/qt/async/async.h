// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::async: owl::async for a Qt app (the user, 2026-12-14:
// "Ja cria o owl::async"). run() does the work on a Worker and hands the
// result to a QObject's thread (the GUI's), the way a slot gets a queued
// signal; deliver() only hands a call to that thread.
#ifndef OWL_EXTERNAL_QT_ASYNC_ASYNC_H
#define OWL_EXTERNAL_QT_ASYNC_ASYNC_H

#include <QMetaObject>
#include <QObject>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

#include "owl/async/worker.h"

namespace owl::external::qt::async {

/**
 * Calls f on context's thread, from its event loop (a queued call). If
 * context is deleted before then, f is dropped. context must be alive
 * while deliver() runs: a task does that by being run by a Worker that
 * context (or what owns it) owns, declared after what the task touches.
 */
template <typename F>
void deliver(QObject* context, F f) {
  // Qt keeps a queued call by copy: a move-only call (one that holds a
  // unique_ptr) goes in a shared box.
  if constexpr (std::is_copy_constructible_v<F>) {
    QMetaObject::invokeMethod(context, std::move(f), Qt::QueuedConnection);
  } else {
    auto box = std::make_shared<F>(std::move(f));
    QMetaObject::invokeMethod(
        context, [box] { std::invoke(*box); }, Qt::QueuedConnection);
  }
}

/**
 * Runs work() on worker, then done(result) (or done() for a void work) on
 * context's thread. The same rule as deliver(): context outlives the
 * worker's tasks. Returns where the task went (Posted::kRanHere once the
 * worker is closed: work ran here, done still comes queued).
 */
template <typename Work, typename Done>
owl::async::Posted run(owl::async::Worker& worker, QObject* context, Work work,
                       Done done) {
  return worker.post([context, work = std::move(work),
                      done = std::move(done)]() mutable {
    if constexpr (std::is_void_v<std::invoke_result_t<Work&>>) {
      std::invoke(work);
      deliver(context, std::move(done));
    } else {
      deliver(context, [done = std::move(done),
                        result = std::invoke(work)]() mutable {
        std::invoke(done, std::move(result));
      });
    }
  });
}

}  // namespace owl::external::qt::async

#endif  // OWL_EXTERNAL_QT_ASYNC_ASYNC_H

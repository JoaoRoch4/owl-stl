// SPDX-License-Identifier: BSD-3-Clause
// owl::async::semaphore<QThread>: the QSemaphore of owl/async/semaphore.h.
#ifndef OWL_EXTERNAL_QT_ASYNC_SEMAPHORE_H
#define OWL_EXTERNAL_QT_ASYNC_SEMAPHORE_H

#include <QDeadlineTimer>
#include <QSemaphore>
#include <QThread>
#include <chrono>

#include "owl/async/semaphore.h"

namespace owl::async {

/** A QSemaphore itself to Qt. */
template <>
class semaphore<QThread> : public QSemaphore {
 public:
  explicit semaphore(int places) : QSemaphore(places) {}

  [[nodiscard]] bool try_acquire() { return tryAcquire(); }
  [[nodiscard]] bool try_acquire_for(std::chrono::milliseconds time) {
    return tryAcquire(1, QDeadlineTimer(time));
  }
};

}  // namespace owl::async

#endif  // OWL_EXTERNAL_QT_ASYNC_SEMAPHORE_H

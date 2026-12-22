// SPDX-License-Identifier: BSD-3-Clause
// owl::async::condition_variable<QThread>: the QWaitCondition of
// owl/async/condition_variable.h.
#ifndef OWL_EXTERNAL_QT_ASYNC_CONDITION_VARIABLE_H
#define OWL_EXTERNAL_QT_ASYNC_CONDITION_VARIABLE_H

#include <QDeadlineTimer>
#include <QMutex>
#include <QThread>
#include <QWaitCondition>
#include <chrono>
#include <stop_token>

#include "owl/async/condition_variable.h"

namespace owl::async {

/** A QWaitCondition that a stop_token wakes too, on any of our locks. */
template <>
class condition_variable<QThread> {
 public:
  condition_variable() = default;
  condition_variable(const condition_variable&) = delete;
  condition_variable& operator=(const condition_variable&) = delete;

  void notify_one() {
    const QMutexLocker lock(&asleep_);
    wake_.wakeOne();
  }
  void notify_all() {
    const QMutexLocker lock(&asleep_);
    wake_.wakeAll();
  }

  // The analysis: see condition_variable<std::jthread>.
  /** Sleeps until ready(), called with held locked. */
  template <typename Mutex, typename Ready>
  void wait(Mutex& held, Ready ready)
      OWL_REQUIRES(held) OWL_NO_THREAD_SAFETY_ANALYSIS {
    while (!ready()) sleep(held, {}, QDeadlineTimer(QDeadlineTimer::Forever));
  }
  /** As wait(), or until stop; whether it is ready. */
  template <typename Mutex, typename Ready>
  [[nodiscard]] bool wait(Mutex& held, const std::stop_token& stop, Ready ready)
      OWL_REQUIRES(held) OWL_NO_THREAD_SAFETY_ANALYSIS {
    const std::stop_callback wakes(stop, [this] { notify_all(); });
    while (!ready()) {
      if (stop.stop_requested()) return false;
      sleep(held, stop, QDeadlineTimer(QDeadlineTimer::Forever));
    }
    return true;
  }
  /** As wait(), for time at most; whether it is ready. */
  template <typename Mutex, typename Ready>
  [[nodiscard]] bool wait_for(Mutex& held, std::chrono::milliseconds time,
                              Ready ready)
      OWL_REQUIRES(held) OWL_NO_THREAD_SAFETY_ANALYSIS {
    const QDeadlineTimer until(time);
    while (!ready()) {
      if (until.hasExpired()) return false;
      sleep(held, {}, until);
    }
    return true;
  }

 private:
  /** One sleep, held let go meanwhile. asleep_ is taken before held is let
   * go, and every wake takes it: none falls between the look and the sleep. */
  template <typename Mutex>
  void sleep(Mutex& held, const std::stop_token& stop,
             const QDeadlineTimer& until) OWL_NO_THREAD_SAFETY_ANALYSIS {
    {
      const QMutexLocker lock(&asleep_);
      if (stop.stop_requested()) return;
      held.unlock();
      wake_.wait(&asleep_, until);
    }
    held.lock();
  }

  QMutex asleep_;
  QWaitCondition wake_;
};

}  // namespace owl::async

#endif  // OWL_EXTERNAL_QT_ASYNC_CONDITION_VARIABLE_H

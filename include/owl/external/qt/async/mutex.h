// SPDX-License-Identifier: BSD-3-Clause
// owl::async::mutex<QThread>: the QMutex of owl/async/mutex.h.
#ifndef OWL_EXTERNAL_QT_ASYNC_MUTEX_H
#define OWL_EXTERNAL_QT_ASYNC_MUTEX_H

#include <QMutex>
#include <QThread>
#include <chrono>

#include "owl/async/mutex.h"
#include "owl/attributes.h"

namespace owl::async {

/** A QMutex itself to Qt: a QWaitCondition waits on it (wait(&mutex)). */
template <>
class OWL_CAPABILITY("mutex") mutex<QThread> : public QMutex {
 public:
  mutex() = default;
  /** name (a literal) tells this lock from others in the watchdog's lines.
   * A global one is ready before any code runs (constinit). */
  constexpr explicit mutex(const char* name OWL_LIFETIMEBOUND) noexcept
      : name_(name) {}

  void lock() OWL_ACQUIRE() {
    if (QMutex::tryLock()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    QMutex::lock();
  }
  bool try_lock() OWL_TRY_ACQUIRE(true) { return QMutex::tryLock(); }
  void unlock() OWL_RELEASE() { QMutex::unlock(); }

 private:
  const char* name_ = "a lock";
};

/** A QRecursiveMutex. */
template <>
class OWL_CAPABILITY("mutex")
    recursive_mutex<QThread> : public QRecursiveMutex {
 public:
  recursive_mutex() = default;
  explicit recursive_mutex(const char* name OWL_LIFETIMEBOUND) : name_(name) {}

  void lock() OWL_ACQUIRE() {
    if (QRecursiveMutex::tryLock()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    QRecursiveMutex::lock();
  }
  bool try_lock() OWL_TRY_ACQUIRE(true) { return QRecursiveMutex::tryLock(); }
  void unlock() OWL_RELEASE() { QRecursiveMutex::unlock(); }

 private:
  const char* name_ = "a lock";
};

/** A QMutex, which can already give up. */
template <>
class OWL_CAPABILITY("mutex") timed_mutex<QThread> : public QMutex {
 public:
  timed_mutex() = default;
  explicit timed_mutex(const char* name OWL_LIFETIMEBOUND) : name_(name) {}

  void lock() OWL_ACQUIRE() {
    if (QMutex::tryLock()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    QMutex::lock();
  }
  bool try_lock() OWL_TRY_ACQUIRE(true) { return QMutex::tryLock(); }
  /** Whether it got the lock before the time was up. */
  bool try_lock_for(std::chrono::milliseconds time) OWL_TRY_ACQUIRE(true) {
    return QMutex::try_lock_for(time);
  }
  void unlock() OWL_RELEASE() { QMutex::unlock(); }

 private:
  const char* name_ = "a lock";
};

}  // namespace owl::async

#endif  // OWL_EXTERNAL_QT_ASYNC_MUTEX_H

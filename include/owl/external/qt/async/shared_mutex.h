// SPDX-License-Identifier: BSD-3-Clause
// owl::async::shared_mutex<QThread>: the QReadWriteLock of
// owl/async/shared_mutex.h.
#ifndef OWL_EXTERNAL_QT_ASYNC_SHARED_MUTEX_H
#define OWL_EXTERNAL_QT_ASYNC_SHARED_MUTEX_H

#include <QReadWriteLock>
#include <QThread>

#include "owl/async/shared_mutex.h"
#include "owl/attributes.h"

namespace owl::async {

/** A QReadWriteLock itself to Qt. A waiting writer goes before new readers. */
template <>
class OWL_CAPABILITY("shared_mutex")
    shared_mutex<QThread> : public QReadWriteLock {
 public:
  shared_mutex() = default;
  /** name (a literal) tells this lock from others in the watchdog's lines. */
  explicit shared_mutex(const char* name OWL_LIFETIMEBOUND) : name_(name) {}

  void lock() OWL_ACQUIRE() {
    if (tryLockForWrite()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    lockForWrite();
  }
  bool try_lock() OWL_TRY_ACQUIRE(true) { return tryLockForWrite(); }
  void unlock() OWL_RELEASE() { QReadWriteLock::unlock(); }

  void lock_shared() OWL_ACQUIRE_SHARED() {
    if (tryLockForRead()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    lockForRead();
  }
  bool try_lock_shared() OWL_TRY_ACQUIRE_SHARED(true) {
    return tryLockForRead();
  }
  void unlock_shared() OWL_RELEASE_SHARED() { QReadWriteLock::unlock(); }

 private:
  const char* name_ = "a lock";
};

}  // namespace owl::async

#endif  // OWL_EXTERNAL_QT_ASYNC_SHARED_MUTEX_H

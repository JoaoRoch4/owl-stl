// SPDX-License-Identifier: BSD-3-Clause
// owl::async::mutex<QThread>: the QMutex of owl/async/mutex.h.
#ifndef OWL_EXTERNAL_QT_ASYNC_MUTEX_H
#define OWL_EXTERNAL_QT_ASYNC_MUTEX_H

#include <QMutex>
#include <QThread>

#include "owl/async/mutex.h"

namespace owl::async {

/** A QMutex itself to Qt: a QWaitCondition waits on it (wait(&mutex)). */
template <>
class OWL_CAPABILITY("mutex") mutex<QThread> : public QMutex {
 public:
  mutex() = default;
  /** name (a literal) tells this lock from others in the watchdog's lines. */
  explicit mutex(const char* name) : name_(name) {}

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

}  // namespace owl::async

#endif  // OWL_EXTERNAL_QT_ASYNC_MUTEX_H

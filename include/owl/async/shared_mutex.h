// SPDX-License-Identifier: BSD-3-Clause
// owl::async::shared_mutex<T>: many threads read at once, one writes alone
// (the user, 2026-12-22: "esses
// nomes, tipo, que a gente já fez, Mutex, Atomic, mas aí outros também").
// lock<> holds it to write and shared_lock<> to read; Clang's analysis tells
// the two apart. For data read far more often than written; else mutex<T> is
// cheaper. QThread's is in owl/external/qt/async/shared_mutex.h.
#ifndef OWL_ASYNC_SHARED_MUTEX_H
#define OWL_ASYNC_SHARED_MUTEX_H

#include <shared_mutex>
#include <thread>

#include "owl/async/mutex.h"
#include "owl/async/registry.h"
#include "owl/async/threadsafety.h"
#include "owl/attributes.h"

namespace owl::async {

/** The readers' and writer's lock of T's threads; see each T's. */
template <typename T>
class shared_mutex;

/** A std::shared_mutex. */
template <>
class OWL_CAPABILITY("shared_mutex") shared_mutex<std::jthread> {
 public:
  shared_mutex() = default;
  /** name (a literal) tells this lock from others in the watchdog's lines. */
  explicit shared_mutex(const char* name OWL_LIFETIMEBOUND) : name_(name) {}
  shared_mutex(const shared_mutex&) = delete;
  shared_mutex& operator=(const shared_mutex&) = delete;

  void lock() OWL_ACQUIRE() {
    if (mutex_.try_lock()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    mutex_.lock();
  }
  bool try_lock() OWL_TRY_ACQUIRE(true) { return mutex_.try_lock(); }
  void unlock() OWL_RELEASE() { mutex_.unlock(); }

  void lock_shared() OWL_ACQUIRE_SHARED() {
    if (mutex_.try_lock_shared()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    mutex_.lock_shared();
  }
  bool try_lock_shared() OWL_TRY_ACQUIRE_SHARED(true) {
    return mutex_.try_lock_shared();
  }
  void unlock_shared() OWL_RELEASE_SHARED() { mutex_.unlock_shared(); }

 private:
  std::shared_mutex mutex_;
  const char* name_ = "a lock";
};

/** Holds a shared_mutex to read, to the end of the scope. */
template <typename Mutex>
class OWL_SCOPED_CAPABILITY shared_lock {
 public:
  explicit shared_lock(Mutex& held OWL_LIFETIMEBOUND) OWL_ACQUIRE_SHARED(held)
      : held_(held) {
    held_.lock_shared();
  }
  ~shared_lock() OWL_RELEASE() { held_.unlock_shared(); }
  shared_lock(const shared_lock&) = delete;
  shared_lock& operator=(const shared_lock&) = delete;

 private:
  Mutex& held_;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_SHARED_MUTEX_H

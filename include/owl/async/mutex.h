// SPDX-License-Identifier: BSD-3-Clause
// owl::async::mutex<T>: the lock that goes with the threads of type T (the
// user, 2026-12-22: "e owl::async::mutex<QThread> qmutex;"). Clang's
// analysis knows it (threadsafety.h), and a thread kept waiting for it is a
// piece of work the watchdog times: a deadlock shows in the log as "waiting
// for <name>" on each of its threads. A free lock costs what T's own does.
// This header has std::jthread's, over std::mutex; QThread's, over QMutex,
// is in owl/external/qt/async/mutex.h.
#ifndef OWL_ASYNC_MUTEX_H
#define OWL_ASYNC_MUTEX_H

#include <chrono>
#include <mutex>
#include <thread>

#include "owl/async/registry.h"
#include "owl/async/threadsafety.h"
#include "owl/attributes.h"

namespace owl::async {

/** The lock of T's threads; see each T's. */
template <typename T>
class mutex;

/** A std::mutex; a condition_variable_any waits on it. */
template <>
class OWL_CAPABILITY("mutex") mutex<std::jthread> {
 public:
  mutex() = default;
  /** name (a literal) tells this lock from others in the watchdog's lines.
   * A global one is ready before any code runs (constinit) where a
   * std::mutex is: everywhere but on MinGW. */
  constexpr explicit mutex(const char* name OWL_LIFETIMEBOUND) noexcept
      : name_(name) {}
  mutex(const mutex&) = delete;
  mutex& operator=(const mutex&) = delete;

  void lock() OWL_ACQUIRE() {
    if (mutex_.try_lock()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    mutex_.lock();
  }
  bool try_lock() OWL_TRY_ACQUIRE(true) { return mutex_.try_lock(); }
  void unlock() OWL_RELEASE() { mutex_.unlock(); }

 private:
  std::mutex mutex_;
  const char* name_ = "a lock";
};

/** A mutex the thread that holds it may lock again. Prefer mutex<T>: needing
 * this one usually means a lock taken too early. See each T's. */
template <typename T>
class recursive_mutex;

/** A std::recursive_mutex. */
template <>
class OWL_CAPABILITY("mutex") recursive_mutex<std::jthread> {
 public:
  recursive_mutex() = default;
  explicit recursive_mutex(const char* name OWL_LIFETIMEBOUND) : name_(name) {}
  recursive_mutex(const recursive_mutex&) = delete;
  recursive_mutex& operator=(const recursive_mutex&) = delete;

  void lock() OWL_ACQUIRE() {
    if (mutex_.try_lock()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    mutex_.lock();
  }
  bool try_lock() OWL_TRY_ACQUIRE(true) { return mutex_.try_lock(); }
  void unlock() OWL_RELEASE() { mutex_.unlock(); }

 private:
  std::recursive_mutex mutex_;
  const char* name_ = "a lock";
};

/** A mutex a thread may give up waiting for. See each T's. */
template <typename T>
class timed_mutex;

/** A std::timed_mutex. */
template <>
class OWL_CAPABILITY("mutex") timed_mutex<std::jthread> {
 public:
  timed_mutex() = default;
  explicit timed_mutex(const char* name OWL_LIFETIMEBOUND) : name_(name) {}
  timed_mutex(const timed_mutex&) = delete;
  timed_mutex& operator=(const timed_mutex&) = delete;

  void lock() OWL_ACQUIRE() {
    if (mutex_.try_lock()) return;
    const owl::async::Busy waiting(detail::waiting_for(name_).what());
    mutex_.lock();
  }
  bool try_lock() OWL_TRY_ACQUIRE(true) { return mutex_.try_lock(); }
  /** Whether it got the lock before the time was up. */
  bool try_lock_for(std::chrono::milliseconds time) OWL_TRY_ACQUIRE(true) {
    return mutex_.try_lock_for(time);
  }
  void unlock() OWL_RELEASE() { mutex_.unlock(); }

 private:
  std::timed_mutex mutex_;
  const char* name_ = "a lock";
};

/** Holds a mutex from its construction to the end of the scope. */
template <typename Mutex>
class OWL_SCOPED_CAPABILITY lock {
 public:
  explicit lock(Mutex& held OWL_LIFETIMEBOUND) OWL_ACQUIRE(held) : held_(held) {
    held_.lock();
  }
  /** As a QMutexLocker is made. */
  explicit lock(Mutex* held OWL_LIFETIMEBOUND) OWL_ACQUIRE(*held)
      : lock(*held) {}
  ~lock() OWL_RELEASE() { held_.unlock(); }
  lock(const lock&) = delete;
  lock& operator=(const lock&) = delete;

 private:
  Mutex& held_;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_MUTEX_H

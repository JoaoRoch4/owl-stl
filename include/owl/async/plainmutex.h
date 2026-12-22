// SPDX-License-Identifier: BSD-3-Clause
// The lock inside the stl's own classes: a std::mutex clang's analysis sees
// (the user, 2026-12-22: "Incluse adiciona no codigo os atributos do clang").
// Not owl::async::mutex, which tells the registry when it waits: the registry
// and the log lock while they serve it. Same size, same cost as the std's.
#ifndef OWL_ASYNC_PLAINMUTEX_H
#define OWL_ASYNC_PLAINMUTEX_H

#include <mutex>

#include "owl/async/threadsafety.h"

namespace owl::async::detail {

/** A std::mutex, held through a plain_lock. */
class OWL_CAPABILITY("mutex") plain_mutex {
 public:
  plain_mutex() = default;
  plain_mutex(const plain_mutex&) = delete;
  plain_mutex& operator=(const plain_mutex&) = delete;

 private:
  friend class plain_lock;
  std::mutex mutex_;
};

/** Holds a plain_mutex to the end of the scope, or to unlock(). */
class OWL_SCOPED_CAPABILITY plain_lock {
 public:
  explicit plain_lock(plain_mutex& held) OWL_ACQUIRE(held)
      : lock_(held.mutex_) {}
  ~plain_lock() OWL_RELEASE() {}
  plain_lock(const plain_lock&) = delete;
  plain_lock& operator=(const plain_lock&) = delete;

  void unlock() OWL_RELEASE() { lock_.unlock(); }
  void lock() OWL_ACQUIRE() { lock_.lock(); }

  /**
   * For a condition variable's wait, which gives it back held. The condition
   * reads guarded members, so it says OWL_REQUIRES(mutex_) itself.
   */
  [[nodiscard]] std::unique_lock<std::mutex>& native() { return lock_; }

 private:
  std::unique_lock<std::mutex> lock_;
};

}  // namespace owl::async::detail

#endif  // OWL_ASYNC_PLAINMUTEX_H

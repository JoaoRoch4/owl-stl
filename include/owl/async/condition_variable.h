// SPDX-License-Identifier: BSD-3-Clause
// owl::async::condition_variable<T>: a thread sleeps on it, a mutex<T> held,
// until another says that something changed (the user, 2026-12-22: "esses
// nomes, tipo, que a gente já fez, Mutex, Atomic, mas aí outros também").
// Every wait takes what it waits for, so a wake for nothing goes back to
// sleep; one given a stop_token (this_stop_token()) also ends when the thread
// is asked to die, which a destructor that waits for the thread needs:
//   lock held(mutex_);
//   if (!wake_.wait(mutex_, this_stop_token(),
//                   [this]() OWL_REQUIRES(mutex_) { return !queue_.empty(); }))
//     return;
// A thread asleep here is idle to the watchdog. QThread's is in
// owl/external/qt/async/condition_variable.h.
#ifndef OWL_ASYNC_CONDITION_VARIABLE_H
#define OWL_ASYNC_CONDITION_VARIABLE_H

#include <chrono>
#include <condition_variable>
#include <stop_token>
#include <thread>
#include <utility>

#include "owl/async/mutex.h"
#include "owl/async/threadsafety.h"

namespace owl::async {

/** What T's threads sleep on; see each T's. */
template <typename T>
class condition_variable;

/** A std::condition_variable_any. */
template <>
class condition_variable<std::jthread> {
 public:
  condition_variable() = default;
  condition_variable(const condition_variable&) = delete;
  condition_variable& operator=(const condition_variable&) = delete;

  void notify_one() { wake_.notify_one(); }
  void notify_all() { wake_.notify_all(); }

  // The bodies call ready with held locked, which the analysis can't see is
  // the lock ready names; the caller's side is checked.
  /** Sleeps until ready(), called with held locked. */
  template <typename Mutex, typename Ready>
  void wait(Mutex& held, Ready ready)
      OWL_REQUIRES(held) OWL_NO_THREAD_SAFETY_ANALYSIS {
    wake_.wait(held, std::move(ready));
  }
  /** As wait(), or until stop; whether it is ready. */
  template <typename Mutex, typename Ready>
  [[nodiscard]] bool wait(Mutex& held, std::stop_token stop, Ready ready)
      OWL_REQUIRES(held) OWL_NO_THREAD_SAFETY_ANALYSIS {
    return wake_.wait(held, std::move(stop), std::move(ready));
  }
  /** As wait(), for time at most; whether it is ready. */
  template <typename Mutex, typename Ready>
  [[nodiscard]] bool wait_for(Mutex& held, std::chrono::milliseconds time,
                              Ready ready)
      OWL_REQUIRES(held) OWL_NO_THREAD_SAFETY_ANALYSIS {
    return wake_.wait_for(held, time, std::move(ready));
  }

 private:
  std::condition_variable_any wake_;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_CONDITION_VARIABLE_H

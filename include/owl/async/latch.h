// SPDX-License-Identifier: BSD-3-Clause
// owl::async::latch<T>, barrier<T> and once_flag<T>: the standard's meeting
// points, for every kind of thread (the user, 2026-12-22: "esses
// nomes, tipo, que a gente já fez, Mutex, Atomic, mas aí outros também").
// Qt has none of the three and its threads take the standard's, so T only
// says whose they are, and no line changes with it.
//   latch     counts down to 0 once: "every worker has started".
//   barrier   the threads meet at every round, each waiting for the rest.
//   once_flag call_once(flag, f) runs f once, whoever comes first.
#ifndef OWL_ASYNC_LATCH_H
#define OWL_ASYNC_LATCH_H

#include <barrier>
#include <cstddef>
#include <latch>
#include <mutex>
#include <utility>

namespace owl::async {

/** A std::latch: count_down(), wait(), arrive_and_wait(), try_wait(). */
template <typename T>
class latch : public std::latch {
 public:
  explicit latch(std::ptrdiff_t count) : std::latch(count) {}
};

/** A std::barrier: arrive_and_wait(), arrive_and_drop(). */
template <typename T>
class barrier : public std::barrier<> {
 public:
  explicit barrier(std::ptrdiff_t threads) : std::barrier<>(threads) {}
};

/** Whether something ran already; call_once()'s. */
template <typename T>
class once_flag {
 public:
  once_flag() = default;
  once_flag(const once_flag&) = delete;
  once_flag& operator=(const once_flag&) = delete;

 private:
  template <typename U, typename Call>
  friend void call_once(once_flag<U>& flag, Call&& call);
  std::once_flag flag_;
};

/** Runs call the first time only; the others wait until it ended. */
template <typename T, typename Call>
void call_once(once_flag<T>& flag, Call&& call) {
  std::call_once(flag.flag_, std::forward<Call>(call));
}

}  // namespace owl::async

#endif  // OWL_ASYNC_LATCH_H

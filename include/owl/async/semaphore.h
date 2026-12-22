// SPDX-License-Identifier: BSD-3-Clause
// owl::async::semaphore<T>: a count of places (two downloads at once); a
// thread takes one, or sleeps until another gives one back (the user,
// 2026-12-22: "esses nomes, tipo, que a gente já fez, Mutex, Atomic, mas aí
// outros também"). QThread's is in owl/external/qt/async/semaphore.h.
#ifndef OWL_ASYNC_SEMAPHORE_H
#define OWL_ASYNC_SEMAPHORE_H

#include <chrono>
#include <semaphore>
#include <thread>

#include "owl/attributes.h"

namespace owl::async {

/** The places T's threads take and give back; see each T's. */
template <typename T>
class semaphore;

/** A std::counting_semaphore. */
template <>
class semaphore<std::jthread> {
 public:
  explicit semaphore(int places) : places_(places) {}
  semaphore(const semaphore&) = delete;
  semaphore& operator=(const semaphore&) = delete;

  void acquire() { places_.acquire(); }
  [[nodiscard]] bool try_acquire() { return places_.try_acquire(); }
  [[nodiscard]] bool try_acquire_for(std::chrono::milliseconds time) {
    return places_.try_acquire_for(time);
  }
  void release(int places = 1) { places_.release(places); }

 private:
  std::counting_semaphore<> places_;
};

/** One place of a semaphore, given back at the end of the scope. */
template <typename Semaphore>
class place {
 public:
  explicit place(Semaphore& from OWL_LIFETIMEBOUND) : from_(from) {
    from_.acquire();
  }
  ~place() { from_.release(); }
  place(const place&) = delete;
  place& operator=(const place&) = delete;

 private:
  Semaphore& from_;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_SEMAPHORE_H

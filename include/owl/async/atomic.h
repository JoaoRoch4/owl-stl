// SPDX-License-Identifier: BSD-3-Clause
// owl::async::atomic<T, Value>: a value the threads of type T read and
// change without a lock (the user, 2026-12-22: "Ai também
// owl::async::atomic<QThread, int> val;"), as thread<T> and mutex<T> are.
// This header has std::jthread's, a std::atomic; QThread's, Qt's own atomics,
// is in owl/external/qt/async/atomic.h. Both have load(), store(),
// exchange(), compare_exchange_strong(), ++, -- and the reading as a Value,
// so a change of T changes no other line. Several values that change together
// want a mutex<T>.
#ifndef OWL_ASYNC_ATOMIC_H
#define OWL_ASYNC_ATOMIC_H

#include <atomic>
#include <thread>
#include <type_traits>

namespace owl::async {

/** What an atomic holds: copied byte by byte. */
template <typename Value>
concept AtomicValue =
    std::is_trivially_copyable_v<Value> &&
    std::is_copy_constructible_v<Value> && std::is_copy_assignable_v<Value>;

/** The value T's threads share; see each T's. */
template <typename T, AtomicValue Value>
class atomic;

/** A std::atomic, started at Value{}. */
template <AtomicValue Value>
class atomic<std::jthread, Value> : public std::atomic<Value> {
 public:
  constexpr atomic() noexcept : std::atomic<Value>(Value{}) {}
  // As std::atomic's own: atomic<std::jthread, int> n = 3.
  // NOLINTNEXTLINE(google-explicit-constructor)
  constexpr atomic(Value value) noexcept : std::atomic<Value>(value) {}
  Value operator=(Value value) noexcept {
    this->store(value);
    return value;
  }
};

}  // namespace owl::async

#endif  // OWL_ASYNC_ATOMIC_H

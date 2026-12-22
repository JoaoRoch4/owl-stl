// SPDX-License-Identifier: BSD-3-Clause
// owl::async::sptr: a shared pointer that any thread reads or swaps (the
// user, 2026-12-15: "Tambem adiciona owl::thread::sptr"; a shared slot, as
// vkl's RefSlot). A reader takes a std::shared_ptr and keeps that value for
// as long as it holds it, whatever the slot gets later; a writer publishes a
// whole new value. Nothing is changed in place, so a reader never sees half
// of a change.
#ifndef OWL_ASYNC_SPTR_H
#define OWL_ASYNC_SPTR_H

#include <memory>
#include <utility>

#include "owl/async/plainmutex.h"
#include "owl/async/threadsafety.h"

namespace owl::async {

/**
 * A std::shared_ptr<T> behind a short lock: load(), store(), exchange(),
 * compare_exchange() and update() (copy, change, publish) from any thread.
 * The lock covers only the pointer's copy or swap; a value that leaves the
 * slot is released after the lock, so its destructor may use the slot. Not
 * std::atomic<std::shared_ptr>: the libc++ of the phone's Termux doesn't
 * have it.
 */
template <typename T>
class sptr {
 public:
  sptr() = default;
  explicit sptr(std::shared_ptr<T> value) : value_(std::move(value)) {}
  sptr(const sptr&) = delete;
  sptr& operator=(const sptr&) = delete;

  /** The value now; it stays the caller's whatever the slot gets later. */
  [[nodiscard]] std::shared_ptr<T> load() const {
    const detail::plain_lock lock(mutex_);
    return value_;
  }

  /** Publishes value; the old one is released after the lock. */
  void store(std::shared_ptr<T> value) {
    static_cast<void>(exchange(std::move(value)));
  }

  /** Publishes value and hands the old one back. */
  [[nodiscard]] std::shared_ptr<T> exchange(std::shared_ptr<T> value) {
    const detail::plain_lock lock(mutex_);
    value_.swap(value);
    return value;
  }

  /** Publishes a new T made from args, and hands it back. */
  template <typename... Args>
  std::shared_ptr<T> emplace(Args&&... args) {
    auto made = std::make_shared<T>(std::forward<Args>(args)...);
    store(made);
    return made;
  }

  /**
   * Publishes desired if the slot still holds expected (the same pointer);
   * else false, with expected set to what it holds.
   */
  bool compare_exchange(std::shared_ptr<T>& expected,
                        std::shared_ptr<T> desired) {
    std::shared_ptr<T> gone;  // Released after the lock.
    const detail::plain_lock lock(mutex_);
    if (value_ != expected) {
      expected = value_;
      return false;
    }
    gone = std::exchange(value_, std::move(desired));
    return true;
  }

  /**
   * Copy on write: change(T&) on a copy of the value (a T made by default
   * when empty), published if nobody published meanwhile, or done again on
   * the newer one. Returns what it published. change may run more than once.
   */
  template <typename Change>
  std::shared_ptr<T> update(Change&& change) {
    std::shared_ptr<T> seen = load();
    while (true) {
      auto next = seen ? std::make_shared<T>(*seen) : std::make_shared<T>();
      change(*next);
      if (compare_exchange(seen, next)) return next;
    }
  }

  /** Whether it holds a value. */
  explicit operator bool() const { return load() != nullptr; }

 private:
  mutable detail::plain_mutex mutex_;
  std::shared_ptr<T> value_ OWL_GUARDED_BY(mutex_);
};

}  // namespace owl::async

#endif  // OWL_ASYNC_SPTR_H

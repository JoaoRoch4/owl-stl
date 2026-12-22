// SPDX-License-Identifier: BSD-3-Clause
// owl::async::signal: owl::HTalk for several threads (the user, 2026-12-15:
// "Tambem adiciona owl::thread::signal"; an HTalk between threads). A slot
// connected with an owl::async::Worker runs on that worker's thread, with
// the arguments copied, as a Qt::QueuedConnection; one connected without
// runs at once on the thread that says, as a Qt::DirectConnection. Like
// HTalk, nothing allocates: the slots are HDelegates kept in place, and a
// queued call is an owl::async::Task, its capture inline.
#ifndef OWL_ASYNC_SIGNAL_H
#define OWL_ASYNC_SIGNAL_H

#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

#include "owl/async/plainmutex.h"
#include "owl/async/threadsafety.h"
#include "owl/async/worker.h"
#include "owl/hdelegate.h"

namespace owl::async {

/** A signal of the function type Signature (`void(int)`): see below. */
template <typename Signature, std::size_t Capacity = 8>
class signal;

/**
 * say(args...) calls every slot connected, in the order they were
 * connected: a direct one at once, a queued one by a task on its worker
 * (which runs the calls of one worker in the order they were said). At most
 * Capacity slots; a full signal refuses the next one.
 *
 * Any thread may connect, disconnect and say. disconnect() returns once no
 * call is left for the slot: it waits for says under way on other threads
 * and then for the slot's worker, so the receiver may go right after it.
 * Two cases it can't wait for, which would wait for themselves: on the
 * slot's own worker thread, calls already queued there still run after it;
 * and a slot may disconnect from inside a say of this signal on its thread,
 * whose other calls of that say still come. A queued call holds the slot
 * and the arguments in owl::async::kTaskSize bytes (the slot takes three
 * words): larger arguments don't compile; pass them by a pointer.
 */
template <typename... Args, std::size_t Capacity>
class signal<void(Args...), Capacity> {
  static_assert((std::is_copy_constructible_v<std::decay_t<Args>> && ...),
                "signal: each slot gets its own copy of the arguments");

 public:
  /** What a slot is. */
  using Slot = HDelegate<void(Args...)>;

  signal() = default;
  signal(const signal&) = delete;
  signal& operator=(const signal&) = delete;

  /**
   * Connects slot after the others, run on worker's thread (nullptr: at
   * once, on the thread that says); false when it is empty or the signal
   * full. worker must outlive the connection.
   */
  [[nodiscard]] bool connect(Slot slot, async::Worker* worker = nullptr) {
    if (!slot) return false;
    const detail::plain_lock lock(mutex_);
    if (count_ == Capacity) return false;
    connections_[count_++] = Connection{slot, worker};
    return true;
  }

  /** Connects the function F, named at compile time, run at once. */
  template <auto F>
  [[nodiscard]] bool connect() {
    return connect(Slot::template of<F>());
  }

  /** Connects Method on object, run at once; object must outlive it. */
  template <auto Method, typename C>
  [[nodiscard]] bool connect(C& object) {
    return connect(Slot::template bind<Method>(object));
  }

  /** Connects Method on object, run on worker's thread. */
  template <auto Method, typename C>
  [[nodiscard]] bool connect(C& object, async::Worker& worker) {
    return connect(Slot::template bind<Method>(object), &worker);
  }

  /**
   * Disconnects slot (the first equal one), then waits until no call is
   * left for it (see the class); false when it wasn't there.
   */
  bool disconnect(const Slot& slot) {
    async::Worker* worker = nullptr;
    {
      detail::plain_lock lock(mutex_);
      const auto end = connections_.begin() + count_;
      const auto found =
          std::ranges::find(connections_.begin(), end, slot, &Connection::slot);
      if (found == end) return false;
      worker = found->worker;
      std::ranges::move(found + 1, end, found);  // The order stays.
      connections_[--count_] = Connection{};
      // Says on other threads may hold a copy with the slot: they post or
      // call it before they end.
      const std::size_t own = Frame::depth(this);
      said_.wait(lock.native(),
                 [this, own]() OWL_REQUIRES(mutex_) { return saying_ == own; });
    }
    if (worker != nullptr) worker->flush();
    return true;
  }

  /** Disconnects the function F (connect<F>()). */
  template <auto F>
  bool disconnect() {
    return disconnect(Slot::template of<F>());
  }

  /** Disconnects Method on object (either connect<Method>(object…)). */
  template <auto Method, typename C>
  bool disconnect(C& object) {
    return disconnect(Slot::template bind<Method>(object));
  }

  /** Calls every slot connected, in order, with args (see the class). */
  void say(Args... args) const {
    std::array<Connection, Capacity> now;
    std::size_t count = 0;
    {
      const detail::plain_lock lock(mutex_);
      now = connections_;
      count = count_;
      ++saying_;
    }
    const Frame frame(this);
    for (std::size_t i = 0; i < count; ++i) {
      const Connection& to = now[i];
      if (to.worker == nullptr) {
        to.slot(args...);
        continue;
      }
      to.worker->post(
          [slot = to.slot, held = std::tuple<std::decay_t<Args>...>(args...)] {
            std::apply(slot, held);
          });
    }
    {
      const detail::plain_lock lock(mutex_);
      --saying_;
    }
    said_.notify_all();
  }

  /** say(args...). */
  void operator()(Args... args) const { say(args...); }

  /** Whether slot is connected. */
  [[nodiscard]] bool connected(const Slot& slot) const {
    const detail::plain_lock lock(mutex_);
    return std::ranges::contains(connections_.begin(),
                                 connections_.begin() + count_, slot,
                                 &Connection::slot);
  }

  /** How many slots are connected. */
  [[nodiscard]] std::size_t size() const {
    const detail::plain_lock lock(mutex_);
    return count_;
  }

  /** Whether none is. */
  [[nodiscard]] bool empty() const { return size() == 0; }

  /** How many fit. */
  static constexpr std::size_t capacity() { return Capacity; }

 private:
  struct Connection {
    Slot slot;
    async::Worker* worker = nullptr;
  };

  /**
   * The says under way on this thread, innermost first, kept on the stack:
   * disconnect() from inside one of this signal's says doesn't wait for it.
   */
  struct Frame {
    explicit Frame(const void* who) : who_(who), outer_(top()) { top() = this; }
    ~Frame() { top() = outer_; }
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;

    /** How many of this thread's says under way are who's. */
    static std::size_t depth(const void* who) {
      std::size_t n = 0;
      for (const Frame* f = top(); f != nullptr; f = f->outer_) {
        if (f->who_ == who) ++n;
      }
      return n;
    }

   private:
    static const Frame*& top() {
      thread_local const Frame* innermost = nullptr;
      return innermost;
    }
    const void* who_;
    const Frame* outer_;
  };

  mutable detail::plain_mutex mutex_;
  mutable std::condition_variable said_;
  std::array<Connection, Capacity> connections_ OWL_GUARDED_BY(mutex_){};
  std::size_t count_ OWL_GUARDED_BY(mutex_) = 0;
  /** Says under way. */
  mutable std::size_t saying_ OWL_GUARDED_BY(mutex_) = 0;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_SIGNAL_H

// SPDX-License-Identifier: BSD-3-Clause
// owl::async::Task: one piece of work for a Worker (worker.h), a call with no
// arguments that holds what it calls inline, never on the heap (the user,
// 2026-12-14: "Ja cria o owl::async"; std::function may allocate, which the
// projects' rules keep out, see owl::HDelegate). Unlike the HDelegate, a task
// owns its capture: it can carry the data it works on (a list of paths, a
// unique_ptr) to the worker's thread, and frees it there.
#ifndef OWL_ASYNC_TASK_H
#define OWL_ASYNC_TASK_H

#include <cstddef>
#include <functional>
#include <new>
#include <type_traits>
#include <utility>

namespace owl::async {

/** Room for a task's capture: eight words. */
inline constexpr std::size_t kTaskSize = 64;

/**
 * A move-only call `void()` whose capture fits in Size bytes, kept inside
 * the task. A capture that does not fit refuses to compile: capture less,
 * or a pointer to it.
 */
template <std::size_t Size = kTaskSize>
class BasicTask {
 public:
  BasicTask() = default;

  /** Holds f (a lambda, a function object) by value. */
  template <typename F>
    requires(!std::is_same_v<std::remove_cvref_t<F>, BasicTask> &&
             std::is_invocable_v<std::decay_t<F>&>)
  BasicTask(F&& f)  // NOLINT(google-explicit-constructor): a lambda converts.
  {
    using Held = std::decay_t<F>;
    static_assert(sizeof(Held) <= Size,
                  "owl::async::Task: the capture does not fit; capture less "
                  "or a pointer to it");
    static_assert(alignof(Held) <= alignof(std::max_align_t),
                  "owl::async::Task: the capture is over-aligned");
    static_assert(std::is_nothrow_move_constructible_v<Held>,
                  "owl::async::Task: the capture must move without throwing");
    ::new (static_cast<void*>(storage_)) Held(std::forward<F>(f));
    ops_ = &kOps<Held>;
  }

  BasicTask(BasicTask&& other) noexcept { take(other); }

  BasicTask& operator=(BasicTask&& other) noexcept {
    if (this != &other) {
      reset();
      take(other);
    }
    return *this;
  }

  BasicTask(const BasicTask&) = delete;
  BasicTask& operator=(const BasicTask&) = delete;

  ~BasicTask() { reset(); }

  /** Whether the task holds a call. */
  explicit operator bool() const { return ops_ != nullptr; }

  /** Calls what the task holds; it must hold one. */
  void operator()() { ops_->call(storage_); }

 private:
  struct Ops {
    void (*call)(void* held);
    void (*move)(void* to, void* from) noexcept;  // Destroys from.
    void (*destroy)(void* held) noexcept;
  };

  template <typename Held>
  static Held* as(void* held) {
    return std::launder(static_cast<Held*>(held));
  }

  template <typename Held>
  static constexpr Ops kOps{
      [](void* held) { std::invoke(*as<Held>(held)); },
      [](void* to, void* from) noexcept {
        ::new (to) Held(std::move(*as<Held>(from)));
        as<Held>(from)->~Held();
      },
      [](void* held) noexcept { as<Held>(held)->~Held(); },
  };

  void take(BasicTask& other) noexcept {
    if (other.ops_ == nullptr) return;
    other.ops_->move(storage_, other.storage_);
    ops_ = std::exchange(other.ops_, nullptr);
  }

  void reset() noexcept {
    if (ops_ != nullptr) std::exchange(ops_, nullptr)->destroy(storage_);
  }

  alignas(std::max_align_t) std::byte storage_[Size];
  const Ops* ops_ = nullptr;
};

/** The task a Worker runs. */
using Task = BasicTask<>;

}  // namespace owl::async

#endif  // OWL_ASYNC_TASK_H

// SPDX-License-Identifier: BSD-3-Clause
// owl::async::thread<T>: a named thread the watchdog counts, over the thread
// type T (the user, 2026-12-22: "você põe a JThread e a QThread na STL, e aí
// todas são contadas pelo watchdog, mas o tipo muda", "podia ser por
// template tipo owl::thread<std::jthread>::create()", then "faz on async
// thread, porque ter on thread e on async ficou sem sentido mesmo": what
// was in the namespace owl::thread is here too since 0.23.0). This header
// has std::jthread's; owl/external/qt/async/thread.h has QThread's.
#ifndef OWL_ASYNC_THREAD_H
#define OWL_ASYNC_THREAD_H

#include <concepts>
#include <functional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include "owl/async/registry.h"

namespace owl::async {

/** What a thread runs when it takes the token that asks it to stop. */
template <typename Body>
concept StoppableBody = std::invocable<Body&, std::stop_token>;
/** What a thread runs when it takes nothing. */
template <typename Body>
concept PlainBody = std::invocable<Body&> && !StoppableBody<Body>;

/**
 * A thread over T, made by create(name, body). While body runs, the thread is
 * in owl::async's registry, idle until body says what it is at
 * (owl::async::Busy).
 *
 * Its end is the same for every T (the user, 2026-12-22: "nao esquece do raii
 * e ask to die"). RAII: the destructor asks it to die and waits until it
 * has, so a thread never outlives who holds it. ask_to_die() asks and
 * returns at once, to go on with something else meanwhile. The body finds
 * out by its stop_token, which also wakes a condition_variable_any, or by
 * owl::async::asked_to_die(). It is never killed: a killed thread leaves its
 * locks taken. The wait is a piece of work of whoever waits ("waiting for
 * <name>"), so the watchdog names a thread that doesn't die.
 */
template <typename T>
class thread;

/**
 * A std::jthread: body(stop_token), or body() when it takes none. Movable,
 * and empty when made without create().
 */
template <>
class thread<std::jthread> {
 public:
  /** No thread. */
  thread() = default;
  ~thread() { finish(); }
  thread(thread&&) = default;
  /** The thread held until now is asked to die and waited for. */
  thread& operator=(thread&& other) {
    finish();
    thread_ = std::move(other.thread_);
    name_ = std::move(other.name_);
    return *this;
  }

  /** Starts body; name is what the log, the system and a debugger show. */
  template <StoppableBody Body>
  [[nodiscard]] static thread create(std::string_view name, Body body) {
    thread made;
    made.name_ = name;
    made.thread_ =
        std::jthread([name = std::string(name),
                      body = std::move(body)](std::stop_token stop) mutable {
          const Member member(name, Kind::kJThread, stop);
          detail::name_this_thread(name);
          std::invoke(body, std::move(stop));
        });
    return made;
  }
  /** The same for a body that isn't told of a stop. */
  template <PlainBody Body>
  [[nodiscard]] static thread create(std::string_view name, Body body) {
    return create(name, [body = std::move(body)](
                            const std::stop_token& /*stop*/) mutable {
      std::invoke(body);
    });
  }

  [[nodiscard]] bool joinable() const { return thread_.joinable(); }
  /** Waits until its body has returned. */
  void join() {
    const Busy waiting(detail::waiting_for(name_).what());
    thread_.join();
  }
  /** Asks it to stop, and doesn't wait. */
  void ask_to_die() { thread_.request_stop(); }
  /** Asks it to die and waits until it has; nothing when it is empty. */
  void finish() {
    if (!thread_.joinable()) return;
    ask_to_die();
    join();
  }
  [[nodiscard]] std::thread::id get_id() const { return thread_.get_id(); }

 private:
  std::string name_;
  std::jthread thread_;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_THREAD_H

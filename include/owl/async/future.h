// SPDX-License-Identifier: BSD-3-Clause
// owl::async::promise<T, Value> and future<T, Value>: a result one thread
// makes and another waits for (the user, 2026-12-22: "esses
// nomes, tipo, que a gente já fez, Mutex, Atomic, mas aí outros também").
// get() gives std::nullopt when the promise died with nothing set (its thread
// was asked to die first), where the standard throws and Qt asserts. With no
// value to hand over, a latch<T> does. QThread's, whose future is a QFuture
// (then(), QFutureWatcher), is in owl/external/qt/async/future.h.
#ifndef OWL_ASYNC_FUTURE_H
#define OWL_ASYNC_FUTURE_H

#include <chrono>
#include <concepts>
#include <future>
#include <optional>
#include <thread>
#include <type_traits>
#include <utility>

namespace owl::async {

/** What a promise hands over: an object, moved. */
template <typename Value>
concept Result = std::is_object_v<Value> && std::move_constructible<Value>;

/** The side that waits; see each T's. */
template <typename T, Result Value>
class future;
/** The side that sets the value; see each T's. */
template <typename T, Result Value>
class promise;

/** A std::future. */
template <Result Value>
class future<std::jthread, Value> {
 public:
  future() = default;

  /** Whether it has a promise, its value not taken yet. */
  [[nodiscard]] bool valid() const { return future_.valid(); }
  /** Whether get() wouldn't wait. */
  [[nodiscard]] bool ready() const {
    return future_.wait_for(std::chrono::seconds(0)) ==
           std::future_status::ready;
  }
  void wait() const { future_.wait(); }
  /** Waits and takes the value, once; nullopt: none will come. */
  [[nodiscard]] std::optional<Value> get() { return future_.get(); }

 private:
  friend class promise<std::jthread, Value>;
  explicit future(std::future<std::optional<Value>> from)
      : future_(std::move(from)) {}
  std::future<std::optional<Value>> future_;
};

/** A std::promise. */
template <Result Value>
class promise<std::jthread, Value> {
 public:
  promise() = default;
  promise(promise&& other) noexcept
      : promise_(std::move(other.promise_)),
        open_(std::exchange(other.open_, false)) {}
  promise& operator=(promise&&) = delete;
  promise(const promise&) = delete;
  promise& operator=(const promise&) = delete;
  ~promise() {
    if (open_) promise_.set_value(std::nullopt);
  }

  /** The other side; ask once. */
  [[nodiscard]] future<std::jthread, Value> get_future() {
    return future<std::jthread, Value>(promise_.get_future());
  }
  /** Hands value over; a second one is ignored. */
  void set_value(Value value) {
    if (!std::exchange(open_, false)) return;
    promise_.set_value(std::optional<Value>(std::move(value)));
  }

 private:
  std::promise<std::optional<Value>> promise_;
  bool open_ = true;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_FUTURE_H

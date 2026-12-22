// SPDX-License-Identifier: BSD-3-Clause
// owl::async::promise<QThread, Value> and future<QThread, Value>: the
// QPromise and QFuture of owl/async/future.h.
#ifndef OWL_EXTERNAL_QT_ASYNC_FUTURE_H
#define OWL_EXTERNAL_QT_ASYNC_FUTURE_H

#include <QFuture>
#include <QPromise>
#include <QThread>
#include <optional>
#include <utility>

#include "owl/async/future.h"

namespace owl::async {

/** A QFuture. */
template <Result Value>
class future<QThread, Value> {
 public:
  future() = default;

  /** Whether it has a promise, its value not taken yet. */
  [[nodiscard]] bool valid() const { return valid_; }
  /** Whether get() wouldn't wait. */
  [[nodiscard]] bool ready() const { return future_.isFinished(); }
  // By a copy (the same future): Qt's wait isn't const.
  void wait() const { QFuture<Value>(future_).waitForFinished(); }
  /** Waits and takes the value, once; nullopt: none will come. */
  [[nodiscard]] std::optional<Value> get() {
    future_.waitForFinished();
    if (!std::exchange(valid_, false) || !future_.isResultReadyAt(0)) {
      return std::nullopt;
    }
    return future_.takeResult();
  }
  /** Qt's own, for then(context, …) or a QFutureWatcher. */
  [[nodiscard]] QFuture<Value> qt() const { return future_; }

 private:
  friend class promise<QThread, Value>;
  explicit future(QFuture<Value> from)
      : future_(std::move(from)), valid_(true) {}
  QFuture<Value> future_;
  bool valid_ = false;
};

/** A QPromise, started. */
template <Result Value>
class promise<QThread, Value> {
 public:
  promise() { promise_.start(); }
  promise(promise&& other) noexcept
      : promise_(std::move(other.promise_)),
        open_(std::exchange(other.open_, false)) {}
  promise& operator=(promise&&) = delete;
  promise(const promise&) = delete;
  promise& operator=(const promise&) = delete;
  /** With nothing set, QPromise cancels the future, then finishes it. */
  ~promise() = default;

  /** The other side; ask once. */
  [[nodiscard]] future<QThread, Value> get_future() {
    return future<QThread, Value>(promise_.future());
  }
  /** Hands value over; a second one is ignored. */
  void set_value(Value value) {
    if (!std::exchange(open_, false)) return;
    promise_.addResult(std::move(value));
    promise_.finish();
  }

 private:
  QPromise<Value> promise_;
  bool open_ = true;
};

}  // namespace owl::async

#endif  // OWL_EXTERNAL_QT_ASYNC_FUTURE_H

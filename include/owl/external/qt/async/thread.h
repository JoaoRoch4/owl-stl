// SPDX-License-Identifier: BSD-3-Clause
// owl::async::thread<QThread>, and the rest of a Qt app's threads for
// owl::async's watchdog (the user, 2026-12-22: "você põe a JThread e a
// QThread na STL, e aí todas são contadas pelo watchdog, mas o tipo muda"):
// a pool's task that says what it is, and an event loop watched.
#ifndef OWL_EXTERNAL_QT_ASYNC_THREAD_H
#define OWL_EXTERNAL_QT_ASYNC_THREAD_H

#include <QAbstractEventDispatcher>
#include <QObject>
#include <QString>
#include <QThread>
#include <QThreadPool>
#include <chrono>
#include <concepts>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "owl/async/registry.h"
#include "owl/async/thread.h"

namespace owl::async {

/**
 * A QThread: create(name, body) makes it, start() runs body(). RAII: the
 * destructor asks it to stop (requestInterruption(), quit()) and waits, so
 * whoever holds it never leaves a thread running behind, nor deletes one
 * that runs (which ends the program). A body that waits on a condition must
 * be woken by its owner before that.
 */
template <>
class thread<QThread> : public QThread {
 public:
  /** The thread, not started. */
  template <typename Body>
    requires std::invocable<Body&>
  [[nodiscard]] static std::unique_ptr<thread> create(std::string_view name,
                                                      Body body);

  /** Asks it to stop and waits until it has. */
  void finish();

 protected:
  explicit thread(std::string_view name);
  /** What the thread does. */
  virtual void work() = 0;

 private:
  void run() final;

  std::string name_;
};

namespace detail {

template <typename Body>
class QtThreadOf final : public thread<QThread> {
 public:
  QtThreadOf(std::string_view name, Body body)
      : thread<QThread>(name), body_(std::move(body)) {}
  // Here, while body_ and work() still exist.
  ~QtThreadOf() override { finish(); }

 private:
  void work() override { std::invoke(body_); }

  Body body_;
};

}  // namespace detail

template <typename Body>
  requires std::invocable<Body&>
std::unique_ptr<thread<QThread>> thread<QThread>::create(std::string_view name,
                                                         Body body) {
  return std::make_unique<detail::QtThreadOf<Body>>(name, std::move(body));
}

}  // namespace owl::async

namespace owl::external::qt::async {

/** A pool's task: Qt copies it (it keeps a std::function). */
template <typename Task>
concept CopyableTask = std::invocable<Task&> && std::copy_constructible<Task>;
/** One Qt couldn't keep: it holds a unique_ptr, say. */
template <typename Task>
concept MoveOnlyTask = std::invocable<Task&> && !std::copy_constructible<Task>;

/**
 * Runs task() on pool, as pool.start() does, counted as what while it lasts
 * (Kind::kPool); past limit the watchdog speaks.
 */
template <CopyableTask Task>
void start(QThreadPool& pool, std::string_view what, Task task,
           std::chrono::milliseconds limit = owl::async::kWorkLimit) {
  pool.start(
      [what = std::string(what), limit, task = std::move(task)]() mutable {
        const owl::async::Busy busy(what, limit);
        std::invoke(task);
      });
}
/** The same for a move-only task, in a shared box. */
template <MoveOnlyTask Task>
void start(QThreadPool& pool, std::string_view what, Task task,
           std::chrono::milliseconds limit = owl::async::kWorkLimit) {
  start(
      pool, what,
      [box = std::make_shared<Task>(std::move(task))] { std::invoke(*box); },
      limit);
}

/**
 * The calling thread's event loop in the registry (Kind::kLoop): busy from
 * when it wakes with events until it blocks for more. No timer: Qt tells
 * both moments, so an app at rest stays at rest. Made and destroyed on that
 * thread, after the QCoreApplication.
 */
class LoopWatch {
 public:
  LoopWatch(std::string_view name, std::chrono::milliseconds limit);
  ~LoopWatch();
  LoopWatch(const LoopWatch&) = delete;
  LoopWatch& operator=(const LoopWatch&) = delete;

 private:
  owl::async::Member member_;
  QMetaObject::Connection awake_;
  QMetaObject::Connection block_;
};

}  // namespace owl::external::qt::async

#endif  // OWL_EXTERNAL_QT_ASYNC_THREAD_H

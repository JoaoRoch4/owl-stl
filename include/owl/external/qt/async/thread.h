// SPDX-License-Identifier: BSD-3-Clause
// owl::async::thread<QThread>, and the rest of a Qt app's threads for
// owl::async's watchdog (the user, 2026-12-22: "você põe a JThread e a
// QThread na STL, e aí todas são contadas pelo watchdog, mas o tipo muda"):
// a pool's task that says what it is, and an event loop watched.
#ifndef OWL_EXTERNAL_QT_ASYNC_THREAD_H
#define OWL_EXTERNAL_QT_ASYNC_THREAD_H

#include <QAbstractEventDispatcher>
#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QThread>
#include <QThreadPool>
#include <chrono>
#include <concepts>
#include <functional>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>

#include "owl/async/registry.h"
#include "owl/async/thread.h"

namespace owl::async {

/**
 * A QThread: create(name, body) makes it, start() runs body(stop_token), or
 * body() when it takes none. RAII and ask_to_die() as every thread<T>'s: Qt's
 * own ways are asked too (requestInterruption(), quit()), so a body with an
 * event loop leaves it. A body that waits on a QWaitCondition must be woken
 * by its owner after ask_to_die().
 */
template <>
class thread<QThread> : public QThread {
 public:
  /** The thread, not started. */
  template <typename Body>
    requires StoppableBody<Body> || PlainBody<Body>
  [[nodiscard]] static std::unique_ptr<thread> create(std::string_view name,
                                                      Body body);

  /** Runs the body; again, once it has ended. */
  void start(Priority priority = InheritPriority);
  /** Asks it to stop, and doesn't wait. */
  void ask_to_die();
  /** Asks it to die and waits until it has. */
  void finish();

 protected:
  explicit thread(std::string_view name);
  /** What the thread does. */
  virtual void work(std::stop_token stop) = 0;

 private:
  void run() final;

  std::string name_;
  std::stop_source stop_;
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
  void work(std::stop_token stop) override { call(body_, std::move(stop)); }

  static void call(StoppableBody auto& body, std::stop_token stop) {
    std::invoke(body, std::move(stop));
  }
  static void call(PlainBody auto& body, const std::stop_token& /*stop*/) {
    std::invoke(body);
  }

  Body body_;
};

}  // namespace detail

template <typename Body>
  requires StoppableBody<Body> || PlainBody<Body>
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
 *
 * Qt says it will block before it runs the timers, the sockets and the
 * window system's events, every touch among them. Those are seen only when
 * the application is a WatchedApp.
 */
class LoopWatch {
 public:
  LoopWatch(std::string_view name, std::chrono::milliseconds limit);
  ~LoopWatch();
  LoopWatch(const LoopWatch&) = delete;
  LoopWatch& operator=(const LoopWatch&) = delete;

 private:
  friend class LoopEvent;

  void work();
  void rest();

  owl::async::Member member_;
  std::chrono::milliseconds limit_;
  bool busy_ = false;
  QMetaObject::Connection awake_;
  QMetaObject::Connection block_;
};

/**
 * An event being delivered on this thread, until the end of the scope: work
 * for its LoopWatch, if it has one that thinks the loop at rest. Only while
 * the event lasts, never up to the loop's next turn: on Android a stopped
 * app's loop sleeps on a semaphore before it, and that is no stall.
 */
class LoopEvent {
 public:
  LoopEvent();
  ~LoopEvent();
  LoopEvent(const LoopEvent&) = delete;
  LoopEvent& operator=(const LoopEvent&) = delete;

  /**
   * What Qt does with the event isn't over with its delivery: the work goes
   * on until the loop next blocks.
   */
  void go_on() { watch_ = nullptr; }

 private:
  LoopWatch* watch_; /**< The one told of this event; null for none. */
};

/** An application that comes to the front and leaves it (QGuiApplication). */
template <typename App>
concept HasState = requires {
  { App::applicationState() } -> std::same_as<Qt::ApplicationState>;
};

/** Whether event has just brought App to the front. */
template <typename App>
[[nodiscard]] bool came_to_front(QEvent::Type /*event*/) {
  return false;
}
template <HasState App>
[[nodiscard]] bool came_to_front(QEvent::Type event) {
  return event == QEvent::ApplicationStateChange &&
         App::applicationState() == Qt::ApplicationActive;
}

/**
 * App (a QCoreApplication or one of its kinds) whose LoopWatch sees every
 * event: WatchedApp<QGuiApplication> app(argc, argv). The return to the front
 * too: Qt says it with a signal after the event, outside of it, and the work
 * apps hang on that signal was seen by nobody until 0.29.0.
 */
template <std::derived_from<QCoreApplication> App>
class WatchedApp : public App {
 public:
  using App::App;

  bool notify(QObject* receiver, QEvent* event) override {
    LoopEvent at;
    const QEvent::Type type = event->type();
    const bool taken = App::notify(receiver, event);
    if (came_to_front<App>(type)) at.go_on();
    return taken;
  }
};

}  // namespace owl::external::qt::async

#endif  // OWL_EXTERNAL_QT_ASYNC_THREAD_H

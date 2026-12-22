// SPDX-License-Identifier: BSD-3-Clause
// owl::async::Worker: one thread that runs tasks in the order they came (the
// user, 2026-12-14: "Ja cria o owl::async", after the review of what blocks
// the main and UI threads). Work that must not run on the GUI thread (a file
// written or deleted, an fsync, a settings sync) is posted here instead. The
// thread starts with the first task and stop() ends it; the next task starts
// it again, so an idle worker costs no thread. It is the shape of the log's
// LogThread (owl/external/qt/log/logthread.h) for any work. Since 0.12.0 the
// thread is RAII about its own life too (the user, 2026-12-15: "adiciona
// raii nas threads assim elas deletam depois de servir"): once it has served
// its queue and waited its linger with nothing to do, it ends by itself, and
// the next task starts another.
#ifndef OWL_ASYNC_WORKER_H
#define OWL_ASYNC_WORKER_H

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include "owl/async/plainmutex.h"
#include "owl/async/task.h"
#include "owl/async/thread.h"
#include "owl/async/threadsafety.h"

namespace owl::async {

/** Where post() put a task. */
enum class Posted {
  kQueued,  /**< On the worker's queue. */
  kRanHere, /**< Run on the caller's thread: the worker is closed. */
};

/**
 * A serial queue with its own thread. Tasks run one at a time, in order;
 * a task's capture is freed on the worker's thread after it runs. A task
 * that throws ends the program, as on any thread. The destructor runs what
 * is queued and joins: declare the worker after what its tasks touch.
 */
class Worker {
 public:
  /** How long an idle thread waits for a task before it ends by default. */
  static constexpr std::chrono::milliseconds kLinger{2000};
  /** A linger that never ends: the thread stays until stop() or close(). */
  static constexpr std::chrono::milliseconds kKeep =
      std::chrono::milliseconds::max();

  /**
   * A worker whose thread ends after linger with nothing to do (kKeep: never
   * by itself). A short linger saves the idle thread; a longer one saves
   * starting a thread for each task of a slow trickle.
   */
  explicit Worker(std::chrono::milliseconds linger = kLinger);
  /**
   * The same with the thread's name, as the system, the watchdog
   * (owl::async) and its reports show it; each task is a piece of work
   * there, so one that hangs is told by this name.
   */
  explicit Worker(std::string_view name,
                  std::chrono::milliseconds linger = kLinger);
  ~Worker();
  Worker(const Worker&) = delete;
  Worker& operator=(const Worker&) = delete;

  /** Queues the task (starting the thread), or runs it here once closed. */
  Posted post(Task task) OWL_EXCLUDES(mutex_);

  /** Whether the thread runs (one that ended idle doesn't). */
  [[nodiscard]] bool running() const OWL_EXCLUDES(mutex_);

  /** How long an idle thread waits for a task before it ends. */
  [[nodiscard]] std::chrono::milliseconds linger() const { return linger_; }

  /** Whether the caller is the worker's own thread. */
  [[nodiscard]] bool on_worker() const OWL_EXCLUDES(mutex_);

  /**
   * Until every task queued so far has run; at once on the worker's own
   * thread, which would wait for itself.
   */
  void flush() OWL_EXCLUDES(mutex_);

  /** Runs what is queued and ends the thread; a task after it starts it. */
  void stop() OWL_EXCLUDES(mutex_);

  /** As stop(), for good: a task after it runs on the caller's thread. */
  void close() OWL_EXCLUDES(mutex_);

 private:
  void run(const std::stop_token& stop) OWL_EXCLUDES(mutex_);

  void end(bool for_good) OWL_EXCLUDES(mutex_);

  mutable detail::plain_mutex mutex_;
  std::condition_variable_any wake_;
  std::condition_variable_any done_;
  std::deque<Task> queue_ OWL_GUARDED_BY(mutex_);
  std::uint64_t added_ OWL_GUARDED_BY(mutex_) = 0;
  std::uint64_t ran_ OWL_GUARDED_BY(mutex_) = 0;
  owl::async::thread<std::jthread> thread_ OWL_GUARDED_BY(mutex_);
  bool closed_ OWL_GUARDED_BY(mutex_) = false;
  /** thread_ returned from run(). */
  bool idle_ended_ OWL_GUARDED_BY(mutex_) = false;
  const std::chrono::milliseconds linger_;
  const std::string name_;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_WORKER_H

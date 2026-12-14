// SPDX-License-Identifier: BSD-3-Clause
// owl::async::Worker: one thread that runs tasks in the order they came (the
// user, 2026-12-14: "Ja cria o owl::async", after the review of what blocks
// the main and UI threads). Work that must not run on the GUI thread (a file
// written or deleted, an fsync, a settings sync) is posted here instead. The
// thread starts with the first task and stop() ends it; the next task starts
// it again, so an idle worker costs no thread. It is the shape of the log's
// LogThread (owl/external/qt/log/logthread.h) for any work.
#ifndef OWL_ASYNC_WORKER_H
#define OWL_ASYNC_WORKER_H

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>

#include "owl/async/task.h"

namespace owl::async {

/** Where post() put a task. */
enum class Posted {
  kQueued,   /**< On the worker's queue. */
  kRanHere,  /**< Run on the caller's thread: the worker is closed. */
};

/**
 * A serial queue with its own thread. Tasks run one at a time, in order;
 * a task's capture is freed on the worker's thread after it runs. A task
 * that throws ends the program, as on any thread. The destructor runs what
 * is queued and joins: declare the worker after what its tasks touch.
 */
class Worker {
 public:
  Worker() = default;
  ~Worker() { close(); }
  Worker(const Worker&) = delete;
  Worker& operator=(const Worker&) = delete;

  /** Queues the task (starting the thread), or runs it here once closed. */
  Posted post(Task task) {
    bool wake = false;
    {
      const std::scoped_lock lock(mutex_);
      if (!closed_) {
        // Woken only when the queue was empty: with tasks in it, the thread
        // is at work and takes the new one with them.
        wake = queue_.empty();
        queue_.push_back(std::move(task));
        ++added_;
        if (!thread_.joinable()) {
          thread_ = std::jthread([this](std::stop_token stop) { run(stop); });
        }
      }
    }
    if (task) {
      task();
      return Posted::kRanHere;
    }
    if (wake) wake_.notify_one();
    return Posted::kQueued;
  }

  /** Whether the thread runs. */
  [[nodiscard]] bool running() const {
    const std::scoped_lock lock(mutex_);
    return thread_.joinable();
  }

  /** Whether the caller is the worker's own thread. */
  [[nodiscard]] bool on_worker() const {
    const std::scoped_lock lock(mutex_);
    return thread_.get_id() == std::this_thread::get_id();
  }

  /**
   * Until every task queued so far has run; at once on the worker's own
   * thread, which would wait for itself.
   */
  void flush() {
    std::unique_lock lock(mutex_);
    if (thread_.get_id() == std::this_thread::get_id()) return;
    const std::uint64_t target = added_;
    done_.wait(lock,
               [this, target] { return ran_ >= target || !thread_.joinable(); });
  }

  /** Runs what is queued and ends the thread; a task after it starts it. */
  void stop() { end(false); }

  /** As stop(), for good: a task after it runs on the caller's thread. */
  void close() { end(true); }

 private:
  void run(const std::stop_token& stop) {
    std::unique_lock lock(mutex_);
    while (true) {
      wake_.wait(lock, stop, [this] { return !queue_.empty(); });
      std::deque<Task> batch;
      batch.swap(queue_);
      lock.unlock();
      for (Task& task : batch) task();
      const std::uint64_t count = batch.size();
      batch.clear();  // The captures are freed here, on the worker.
      lock.lock();
      ran_ += count;
      done_.notify_all();
      if (stop.stop_requested() && queue_.empty()) break;
    }
  }

  void end(bool for_good) {
    std::jthread thread;
    {
      const std::scoped_lock lock(mutex_);
      if (for_good) closed_ = true;
      // From one of its own tasks the thread cannot join itself: it keeps
      // running, and the owner's stop() or destructor ends it.
      if (thread_.get_id() == std::this_thread::get_id()) return;
      thread = std::move(thread_);
    }
    // The thread runs the tasks queued before it saw the request.
    thread.request_stop();
    if (thread.joinable()) thread.join();
    // A task queued after the thread's last look: run here.
    std::deque<Task> rest;
    {
      const std::scoped_lock lock(mutex_);
      rest.swap(queue_);
    }
    for (Task& task : rest) task();
    {
      const std::scoped_lock lock(mutex_);
      ran_ += rest.size();
    }
    done_.notify_all();
  }

  mutable std::mutex mutex_;
  std::condition_variable_any wake_;
  std::condition_variable_any done_;
  std::deque<Task> queue_;  // Under mutex_.
  std::uint64_t added_ = 0;  // Under mutex_.
  std::uint64_t ran_ = 0;    // Under mutex_.
  std::jthread thread_;      // Under mutex_.
  bool closed_ = false;      // Under mutex_.
};

}  // namespace owl::async

#endif  // OWL_ASYNC_WORKER_H

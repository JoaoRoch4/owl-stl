// SPDX-License-Identifier: BSD-3-Clause

// owl::external::qt::log::LogThread: the log's own thread (the user,
// 2026-12-14: "Cria uma thread de log que so e chamado quando o log for
// ligado"). A line logged only joins its queue; the thread hands the lines
// to the target sink (the file, the ring), so the thread that logged (the
// GUI's) never writes or waits for a writer. The thread starts with the
// first line, which comes only while the log is on, and stop() (the log
// switched off) ends it; the next line starts it again.

#ifndef OWL_EXTERNAL_QT_LOG_LOGTHREAD_H
#define OWL_EXTERNAL_QT_LOG_LOGTHREAD_H

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>

#include "owl/external/qt/log/logger.h"

namespace owl::external::qt::log {

/**
 * One thread that delivers the log's lines to a sink, started by the first
 * line and ended by stop(). Must outlive the logger's use of sink().
 */
class LogThread {
 public:
  explicit LogThread(Sink target) : target_(target) {}
  ~LogThread() { close(); }
  LogThread(const LogThread&) = delete;
  LogThread& operator=(const LogThread&) = delete;

  /** The sink to give the logger: it only queues the line. */
  [[nodiscard]] Sink sink() { return Sink::bind<&LogThread::push>(*this); }

  /** Whether the thread runs. */
  [[nodiscard]] bool running() const {
    const std::scoped_lock lock(mutex_);
    return thread_.joinable();
  }

  /**
   * Delivers what is queued and ends the thread (the log switched off); a
   * line after it starts the thread again.
   */
  void stop() { end(false); }

  /**
   * As stop(), for good (the program's end): a line after it is delivered
   * on the thread that logged it.
   */
  void close() { end(true); }

  /**
   * Until every line queued so far is delivered; at once on the log's own
   * thread (a fatal message there), which would wait for itself.
   */
  void flush() {
    std::unique_lock lock(mutex_);
    if (thread_.get_id() == std::this_thread::get_id()) return;
    const std::uint64_t target = added_;
    done_.wait(lock, [this, target] {
      return delivered_ >= target || !thread_.joinable();
    });
  }

 private:
  void push(const Record& record) {
    bool wake = false;
    bool direct = false;
    {
      const std::scoped_lock lock(mutex_);
      direct = closed_;
      if (!direct) {
        // Woken only when the queue was empty: with lines in it, the thread
        // is at work and takes the new one with them (one wake per batch,
        // not per line).
        wake = queue_.empty();
        queue_.push_back(record);
        ++added_;
        if (!thread_.joinable()) {
          thread_ = std::jthread([this](std::stop_token stop) { run(stop); });
        }
      }
    }
    if (direct) {
      target_(record);
      return;
    }
    if (wake) wake_.notify_one();
  }

  void run(const std::stop_token& stop) {
    // A line logged from here (a sink that fails) would come back to this
    // queue: the logger drops it (see in_sink()).
    detail::in_sink() = true;
    std::unique_lock lock(mutex_);
    while (true) {
      wake_.wait(lock, stop, [this] { return !queue_.empty(); });
      std::deque<Record> batch;
      batch.swap(queue_);
      lock.unlock();
      for (const Record& record : batch) target_(record);
      lock.lock();
      delivered_ += batch.size();
      done_.notify_all();
      if (stop.stop_requested() && queue_.empty()) break;
    }
  }

  void end(bool for_good) {
    std::jthread thread;
    {
      const std::scoped_lock lock(mutex_);
      if (for_good) closed_ = true;
      thread = std::move(thread_);
    }
    // The thread takes the lines queued before it saw the request.
    thread.request_stop();
    if (thread.joinable()) thread.join();
    // A line queued after the thread's last look: delivered here.
    std::deque<Record> rest;
    {
      const std::scoped_lock lock(mutex_);
      rest.swap(queue_);
      delivered_ += rest.size();
    }
    for (const Record& record : rest) target_(record);
    done_.notify_all();
  }

  Sink target_;
  mutable std::mutex mutex_;
  std::condition_variable_any wake_;
  std::condition_variable_any done_;
  std::deque<Record> queue_;     // Under mutex_.
  std::uint64_t added_ = 0;      // Under mutex_.
  std::uint64_t delivered_ = 0;  // Under mutex_.
  std::jthread thread_;          // Under mutex_.
  bool closed_ = false;          // Under mutex_.
};

}  // namespace owl::external::qt::log

#endif  // OWL_EXTERNAL_QT_LOG_LOGTHREAD_H

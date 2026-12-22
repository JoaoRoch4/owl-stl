// SPDX-License-Identifier: BSD-3-Clause

// owl::external::qt::log::LogThread: the log's own thread (the user,
// 2026-12-14: "Cria uma thread de log que so e chamado quando o log for
// ligado"). A line logged only joins its queue; the thread hands the lines
// to the target sink (the file, the ring), so the thread that logged (the
// GUI's) never writes or waits for a writer. The thread starts with the
// first line, which comes only while the log is on, and stop() (the log
// switched off) ends it; the next line starts it again. Since 0.15.0 it is
// a temporary thread (the user, 2026-12-16: "coloca na propria api para
// criar uma thread temporaria de log"), like the owl::async::Worker's: once
// it has delivered its lines and waited its linger with none, it ends by
// itself, and the next line starts another.

#ifndef OWL_EXTERNAL_QT_LOG_LOGTHREAD_H
#define OWL_EXTERNAL_QT_LOG_LOGTHREAD_H

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>

#include "owl/async/thread.h"
#include "owl/external/qt/log/logger.h"

namespace owl::external::qt::log {

/**
 * One thread that delivers the log's lines to a sink, started by the first
 * line and ended by stop(), or by itself after linger with no line. Must
 * outlive the logger's use of sink().
 */
class LogThread {
 public:
  /** The linger when none is given: as long as the Worker's. */
  static constexpr std::chrono::milliseconds kLinger{2000};
  /** A linger that never ends: the thread stays until stop() or close(). */
  static constexpr std::chrono::milliseconds kKeep =
      std::chrono::milliseconds::max();

  /**
   * A log thread whose thread ends after linger with no line (kKeep: never
   * by itself). A log that writes in bursts frees the idle thread between
   * them; a steady one keeps a single thread.
   */
  explicit LogThread(Sink target, std::chrono::milliseconds linger = kLinger);
  ~LogThread();
  LogThread(const LogThread&) = delete;
  LogThread& operator=(const LogThread&) = delete;

  /** The sink to give the logger: it only queues the line. */
  [[nodiscard]] Sink sink() { return Sink::bind<&LogThread::push>(*this); }

  /** Whether the thread runs (one that ended idle doesn't). */
  [[nodiscard]] bool running() const;

  /** How long an idle thread waits for a line before it ends. */
  [[nodiscard]] std::chrono::milliseconds linger() const { return linger_; }

  /**
   * Delivers what is queued and ends the thread (the log switched off); a
   * line after it starts the thread again.
   */
  void stop();

  /**
   * As stop(), for good (the program's end): a line after it is delivered
   * on the thread that logged it.
   */
  void close();

  /**
   * Until every line queued so far is delivered; at once on the log's own
   * thread (a fatal message there), which would wait for itself.
   */
  void flush();

 private:
  void push(const Record& record);

  void run(const std::stop_token& stop);

  void end(bool for_good);

  Sink target_;
  mutable std::mutex mutex_;
  std::condition_variable_any wake_;
  std::condition_variable_any done_;
  std::deque<Record> queue_;                 // Under mutex_.
  std::uint64_t added_ = 0;                  // Under mutex_.
  std::uint64_t delivered_ = 0;              // Under mutex_.
  owl::async::thread<std::jthread> thread_;  // Under mutex_.
  bool closed_ = false;                      // Under mutex_.
  bool idle_ended_ = false;  // Under mutex_: thread_ returned from run().
  const std::chrono::milliseconds linger_;
};

}  // namespace owl::external::qt::log

#endif  // OWL_EXTERNAL_QT_LOG_LOGTHREAD_H

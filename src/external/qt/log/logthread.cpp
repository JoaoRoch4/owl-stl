// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::log::LogThread (owl/external/qt/log/logthread.h).
#include "owl/external/qt/log/logthread.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <stop_token>
#include <thread>
#include <utility>

#include "owl/async/plainmutex.h"
#include "owl/async/registry.h"
#include "owl/async/thread.h"
#include "owl/async/threadsafety.h"
#include "owl/external/qt/log/logger.h"

namespace owl::external::qt::log {

LogThread::LogThread(Sink target, std::chrono::milliseconds linger)
    : target_(target), linger_(linger) {}

LogThread::~LogThread() { close(); }

bool LogThread::running() const {
  const owl::async::detail::plain_lock lock(mutex_);
  return thread_.joinable() && !idle_ended_;
}

void LogThread::stop() { end(false); }

void LogThread::close() { end(true); }

void LogThread::flush() {
  owl::async::detail::plain_lock lock(mutex_);
  if (thread_.get_id() == std::this_thread::get_id()) return;
  const std::uint64_t target = added_;
  done_.wait(lock.native(), [this, target]() OWL_REQUIRES(mutex_) {
    return delivered_ >= target || !thread_.joinable() || idle_ended_;
  });
}

void LogThread::push(const Record& record) {
  bool wake = false;
  bool direct = false;
  owl::async::thread<std::jthread>
      ended;  // One that ended idle: joined here, off the lock.
  {
    const owl::async::detail::plain_lock lock(mutex_);
    direct = closed_;
    if (!direct) {
      // Woken only when the queue was empty: with lines in it, the thread
      // is at work and takes the new one with them (one wake per batch,
      // not per line).
      wake = queue_.empty();
      queue_.push_back(record);
      ++added_;
      if (idle_ended_) {
        ended = std::move(thread_);
        idle_ended_ = false;
      }
      if (!thread_.joinable()) {
        thread_ = owl::async::thread<std::jthread>::create(
            "log", [this](std::stop_token stop) { run(stop); });
        wake = false;  // A new thread looks at the queue first.
      }
    }
  }
  if (direct) {
    target_(record);
    return;
  }
  if (wake) wake_.notify_one();
}

void LogThread::run(const std::stop_token& stop) {
  // A line logged from here (a sink that fails) would come back to this
  // queue: the logger drops it (see in_sink()).
  detail::in_sink() = true;
  owl::async::detail::plain_lock lock(mutex_);
  const auto has_lines = [this]()
                             OWL_REQUIRES(mutex_) { return !queue_.empty(); };
  while (true) {
    const bool woken =
        linger_ == kKeep
            ? wake_.wait(lock.native(), stop, has_lines)
            : wake_.wait_for(lock.native(), stop, linger_, has_lines);
    if (!woken) {
      if (stop.stop_requested()) break;
      // Delivered and idle for linger_: the thread ends, and the next
      // line joins it and starts another. Under the lock, so a line
      // logged now sees idle_ended_ and is never left for a thread that
      // has gone.
      idle_ended_ = true;
      done_.notify_all();
      break;
    }
    std::deque<Record> batch;
    batch.swap(queue_);
    lock.unlock();
    {
      const owl::async::Busy busy("log");
      for (const Record& record : batch) {
        owl::async::heartbeat();
        target_(record);
      }
    }
    lock.lock();
    delivered_ += batch.size();
    done_.notify_all();
    if (stop.stop_requested() && queue_.empty()) break;
  }
}

void LogThread::end(bool for_good) {
  owl::async::thread<std::jthread> thread;
  {
    const owl::async::detail::plain_lock lock(mutex_);
    if (for_good) closed_ = true;
    thread = std::move(thread_);
    idle_ended_ = false;
  }
  // The thread takes the lines queued before it saw the request.
  thread.ask_to_die();
  if (thread.joinable()) thread.join();
  // A line queued after the thread's last look: delivered here.
  std::deque<Record> rest;
  {
    const owl::async::detail::plain_lock lock(mutex_);
    rest.swap(queue_);
    delivered_ += rest.size();
  }
  for (const Record& record : rest) target_(record);
  done_.notify_all();
}

}  // namespace owl::external::qt::log

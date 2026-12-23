// SPDX-License-Identifier: BSD-3-Clause
// owl::async::Worker's thread and queue (owl/async/worker.h).
#include "owl/async/worker.h"

#include <cstdint>
#include <deque>
#include <stop_token>
#include <string_view>
#include <thread>
#include <utility>

#include "owl/async/plainmutex.h"
#include "owl/async/registry.h"
#include "owl/async/thread.h"
#include "owl/async/threadsafety.h"

namespace owl::async {

Worker::Worker(std::chrono::milliseconds linger) : Worker("worker", linger) {}

Worker::Worker(std::string_view name, std::chrono::milliseconds linger)
    : linger_(linger), name_(name) {}

Worker::~Worker() { close(); }

Posted Worker::post(Task task) {
  bool wake = false;
  {
    const detail::plain_lock lock(mutex_);
    if (!closed_) {
      // Woken only when the queue was empty: with tasks in it, the thread
      // is at work and takes the new one with them.
      wake = queue_.empty();
      queue_.push_back(std::move(task));
      ++added_;
      if (idle_ended_ || !thread_.joinable()) {
        // One that ended idle is joined by the next, never here: the caller
        // may be the GUI thread, and a thread that has returned still has
        // its leave to take (on Android, of the Java machine).
        thread_ = owl::async::thread<std::jthread>::create(
            name_, [this, ended = std::move(thread_)](
                       const std::stop_token& stop) mutable {
              ended.finish();
              run(stop);
            });
        idle_ended_ = false;
        wake = false;  // A new thread looks at the queue first.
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

bool Worker::running() const {
  const detail::plain_lock lock(mutex_);
  return thread_.joinable() && !idle_ended_;
}

bool Worker::on_worker() const {
  const detail::plain_lock lock(mutex_);
  return thread_.get_id() == std::this_thread::get_id();
}

void Worker::flush() {
  detail::plain_lock lock(mutex_);
  if (thread_.get_id() == std::this_thread::get_id()) return;
  const std::uint64_t target = added_;
  done_.wait(lock.native(), [this, target]() OWL_REQUIRES(mutex_) {
    return ran_ >= target || !thread_.joinable() || idle_ended_;
  });
}

void Worker::stop() { end(false); }

void Worker::close() { end(true); }

void Worker::run(const std::stop_token& stop) {
  detail::plain_lock lock(mutex_);
  const auto has_work = [this]()
                            OWL_REQUIRES(mutex_) { return !queue_.empty(); };
  while (true) {
    const bool woken =
        linger_ == kKeep
            ? wake_.wait(lock.native(), stop, has_work)
            : wake_.wait_for(lock.native(), stop, linger_, has_work);
    if (!woken) {
      if (stop.stop_requested()) break;
      // Served and idle for linger_: the thread ends, and the next post()
      // joins it and starts another. Under the lock, so a task posted now
      // sees idle_ended_ and is never left for a thread that has gone.
      idle_ended_ = true;
      done_.notify_all();
      break;
    }
    std::deque<Task> batch;
    batch.swap(queue_);
    lock.unlock();
    const std::uint64_t count = batch.size();
    {
      const owl::async::Busy busy(name_);
      for (Task& task : batch) {
        owl::async::heartbeat();
        task();
      }
      batch.clear();  // The captures are freed here, on the worker.
    }
    lock.lock();
    ran_ += count;
    done_.notify_all();
    if (stop.stop_requested() && queue_.empty()) break;
  }
}

void Worker::end(bool for_good) {
  owl::async::thread<std::jthread> thread;
  {
    const detail::plain_lock lock(mutex_);
    if (for_good) closed_ = true;
    // From one of its own tasks the thread cannot join itself: it keeps
    // running, and the owner's stop() or destructor ends it.
    if (thread_.get_id() == std::this_thread::get_id()) return;
    thread = std::move(thread_);
    idle_ended_ = false;
  }
  // The thread runs the tasks queued before it saw the request.
  thread.ask_to_die();
  if (thread.joinable()) thread.join();
  // A task queued after the thread's last look: run here.
  std::deque<Task> rest;
  {
    const detail::plain_lock lock(mutex_);
    rest.swap(queue_);
  }
  for (Task& task : rest) task();
  {
    const detail::plain_lock lock(mutex_);
    ran_ += rest.size();
  }
  done_.notify_all();
}

}  // namespace owl::async

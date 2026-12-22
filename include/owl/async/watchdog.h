// SPDX-License-Identifier: BSD-3-Clause
// owl::async::Watchdog: says when a registered thread stays at one piece of
// work past its limit, and when it comes back (the user, 2026-12-22:
// "Inclusive um watchdog de thread seria interessante, igual tinha no meu
// player antigo"). It only tells: a C++ thread that hangs can't be ended
// from outside without leaving its locks and memory broken, so it is never
// restarted.
#ifndef OWL_ASYNC_WATCHDOG_H
#define OWL_ASYNC_WATCHDOG_H

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <stop_token>
#include <unordered_map>

#include "owl/async/plainmutex.h"
#include "owl/async/registry.h"
#include "owl/async/thread.h"
#include "owl/async/threadsafety.h"
#include "owl/hdelegate.h"

namespace owl::async {

/** What the watchdog says. */
struct Report {
  enum class What : std::uint8_t {
    kStalled, /**< thread passed the limit of thread.what. */
    kBack,    /**< It moved on; thread.working is how long it was seen at it. */
  };
  What what = What::kStalled;
  ThreadInfo thread;
};

/**
 * A thread that looks at the registry each period while some thread is busy,
 * and sleeps, waking nothing, while all are idle. The listener is called on
 * the watchdog's thread, once per stall and once when it ends. A process the
 * system froze (Android, in the background) is not a stall: the time it
 * slept is taken from every work.
 */
class Watchdog {
 public:
  using Listener = HDelegate<void(const Report&)>;
  static constexpr std::chrono::milliseconds kPeriod{250};

  /** Watches from here to stop(). What listener calls must outlive it. */
  explicit Watchdog(Listener listener,
                    std::chrono::milliseconds period = kPeriod);
  ~Watchdog();
  Watchdog(const Watchdog&) = delete;
  Watchdog& operator=(const Watchdog&) = delete;

  /** Ends it, for good. */
  void stop() OWL_EXCLUDES(mutex_);

 private:
  void run(const std::stop_token& stop) OWL_EXCLUDES(mutex_);
  void look() OWL_REQUIRES(mutex_);

  const Listener listener_;
  const std::chrono::milliseconds period_;
  detail::plain_mutex mutex_;
  /** By key. */
  std::unordered_map<std::uint64_t, ThreadInfo> stalled_ OWL_GUARDED_BY(mutex_);
  std::condition_variable_any wake_;
  owl::async::thread<std::jthread> thread_;  // Last: it uses the rest.
};

}  // namespace owl::async

#endif  // OWL_ASYNC_WATCHDOG_H

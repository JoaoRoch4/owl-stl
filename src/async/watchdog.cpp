// SPDX-License-Identifier: BSD-3-Clause
// owl::async::Watchdog (owl/async/watchdog.h).
#include "owl/async/watchdog.h"

#include <chrono>
#include <cstdint>
#include <stop_token>
#include <unordered_map>
#include <utility>

#include "owl/async/plainmutex.h"
#include "owl/async/registry.h"

namespace owl::async {

namespace {

/** A wait this much longer than asked: the process was frozen. */
constexpr std::chrono::milliseconds kFrozen{2000};

}  // namespace

Watchdog::Watchdog(Listener listener, std::chrono::milliseconds period)
    : listener_(listener),
      period_(period),
      thread_(owl::async::thread<std::jthread>::create(
          "watchdog", [this](std::stop_token stop) { run(stop); })) {}

Watchdog::~Watchdog() { stop(); }

void Watchdog::stop() {
  if (!thread_.joinable()) return;
  thread_.ask_to_die();
  thread_.join();
}

void Watchdog::run(const std::stop_token& stop) {
  using Clock = std::chrono::steady_clock;
  detail::plain_lock lock(mutex_);
  while (!stop.stop_requested()) {
    if (stalled_.empty() && !detail::any_busy()) {
      detail::wait_for_work(stop);
      continue;
    }
    const Clock::time_point before = Clock::now();
    wake_.wait_for(lock.native(), stop, period_, [] { return false; });
    if (stop.stop_requested()) return;
    const auto late = std::chrono::duration_cast<std::chrono::milliseconds>(
                          Clock::now() - before) -
                      period_;
    if (late > kFrozen) detail::forgive(late);
    look();
  }
}

void Watchdog::look() {
  std::unordered_map<std::uint64_t, ThreadInfo> still;
  for (ThreadInfo& now : threads()) {
    const auto known = stalled_.find(now.key);
    const bool same =
        known != stalled_.end() && now.busy && known->second.work == now.work;
    if (!same && (!now.busy || now.silent < now.limit)) continue;
    if (!same) listener_({.what = Report::What::kStalled, .thread = now});
    still.emplace(now.key, std::move(now));
  }
  for (const auto& [key, was] : stalled_) {
    const auto found = still.find(key);
    if (found != still.end() && found->second.work == was.work) continue;
    listener_({.what = Report::What::kBack, .thread = was});
  }
  stalled_ = std::move(still);
}

}  // namespace owl::async

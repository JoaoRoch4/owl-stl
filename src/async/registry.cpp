// SPDX-License-Identifier: BSD-3-Clause
// owl::async's registry (owl/async/registry.h).
#include "owl/async/registry.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined(__linux__)
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace owl::async {

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::duration_cast;
using std::chrono::milliseconds;

std::int64_t system_id() {
#if defined(__linux__)
  return syscall(SYS_gettid);
#else
  return static_cast<std::int64_t>(
      std::hash<std::thread::id>{}(std::this_thread::get_id()) >> 1U);
#endif
}

}  // namespace

namespace detail {

/** A registered thread. */
struct Entry {
  Entry(std::string_view thread_name, Kind thread_kind, std::uint64_t number,
        std::stop_token asks)
      : key(number),
        name(thread_name),
        kind(thread_kind),
        id(system_id()),
        stop(std::move(asks)) {}

  const std::uint64_t key;
  const std::string name;
  const Kind kind;
  const std::int64_t id;
  const std::stop_token stop;
  const Clock::time_point started = Clock::now();
  std::mutex mutex;  // The rest is under it.
  bool busy = false;
  Work work;
  Clock::time_point since;  // When the work began, or last beat.
  std::uint64_t count = 0;  // ThreadInfo::work.
};

}  // namespace detail

namespace {

/** The process's threads. Never destroyed: a thread may end after main(). */
struct Registry {
  std::mutex mutex;  // Of entries and next_key.
  std::vector<std::shared_ptr<detail::Entry>> entries;
  std::uint64_t next_key = 1;
  // A watchdog that found every thread idle sleeps on wake; the next thread
  // to turn busy wakes it. While one is awake, a Busy only reads resting.
  std::atomic<bool> resting = false;
  std::mutex wake_mutex;
  std::condition_variable_any wake;
  std::uint64_t wakes = 0;  // Under wake_mutex.
};

Registry& registry() {
  static Registry* const kept = std::make_unique<Registry>().release();
  return *kept;
}

thread_local detail::Entry* t_entry = nullptr;

std::vector<std::shared_ptr<detail::Entry>> entries() {
  Registry& all = registry();
  const std::scoped_lock lock(all.mutex);
  return all.entries;
}

void set_busy(detail::Entry& entry, const detail::Work& work) {
  {
    const std::scoped_lock lock(entry.mutex);
    entry.busy = true;
    entry.work = work;
    entry.since = Clock::now();
    ++entry.count;
  }
  // After the entry: a watchdog about to rest sets resting before it looks
  // at the entries, so one of the two sees the other.
  if (registry().resting.load()) detail::wake_watchdogs();
}

void set_idle(detail::Entry& entry) {
  const std::scoped_lock lock(entry.mutex);
  entry.busy = false;
}

}  // namespace

std::string_view kind_name(Kind kind) {
  constexpr auto kNames =
      std::to_array<std::string_view>({"loop", "jthread", "qthread", "pool"});
  return kNames.at(static_cast<std::size_t>(kind));
}

bool asked_to_die() {
  return t_entry != nullptr && t_entry->stop.stop_requested();
}

std::vector<ThreadInfo> threads() {
  std::vector<ThreadInfo> found;
  for (const std::shared_ptr<detail::Entry>& entry : entries()) {
    const std::scoped_lock lock(entry->mutex);
    // Read under the lock: a work begun after it would look negative.
    const Clock::time_point now = Clock::now();
    ThreadInfo info{.key = entry->key,
                    .name = entry->name,
                    .kind = entry->kind,
                    .id = entry->id,
                    .alive = duration_cast<milliseconds>(now - entry->started),
                    .asked = entry->stop.stop_requested(),
                    .busy = entry->busy,
                    .what = {},
                    .work = entry->count};
    if (entry->busy) {
      info.what = entry->work.what();
      info.working = duration_cast<milliseconds>(now - entry->since);
      info.limit = entry->work.limit;
    }
    found.push_back(std::move(info));
  }
  return found;
}

namespace detail {

Work::Work(std::string_view what, milliseconds work_limit)
    : length(std::min(what.size(), kNameSize)), limit(work_limit) {
  std::ranges::copy(what.substr(0, length), name.begin());
}

Entry* current() { return t_entry; }

bool any_busy() {
  return std::ranges::any_of(entries(), [](const auto& entry) {
    const std::scoped_lock lock(entry->mutex);
    return entry->busy;
  });
}

void wait_for_work(const std::stop_token& stop) {
  Registry& all = registry();
  std::unique_lock lock(all.wake_mutex);
  const std::uint64_t before = all.wakes;
  all.resting = true;
  if (!any_busy()) {
    all.wake.wait(lock, stop, [&all, before] { return all.wakes != before; });
  }
  all.resting = false;
}

void wake_watchdogs() {
  Registry& all = registry();
  {
    const std::scoped_lock lock(all.wake_mutex);
    ++all.wakes;
  }
  all.wake.notify_all();
}

void forgive(milliseconds by) {
  for (const std::shared_ptr<Entry>& entry : entries()) {
    const std::scoped_lock lock(entry->mutex);
    entry->since = std::min(entry->since + by, Clock::now());
  }
}

void name_this_thread(std::string_view name) {
#if defined(__linux__)
  // prctl and not pthread_setname_np, which older Android headers hide.
  const std::string shown(name.substr(0, 15));
  prctl(PR_SET_NAME, shown.c_str(), 0, 0, 0);
#else
  static_cast<void>(name);
#endif
}

}  // namespace detail

Member::Member(std::string_view name, Kind kind, std::stop_token stop) {
  if (t_entry != nullptr) return;
  Registry& all = registry();
  const std::scoped_lock lock(all.mutex);
  entry_ = std::make_shared<detail::Entry>(name, kind, all.next_key++,
                                           std::move(stop));
  all.entries.push_back(entry_);
  t_entry = entry_.get();
}

Member::~Member() {
  if (!entry_) return;
  t_entry = nullptr;
  Registry& all = registry();
  const std::scoped_lock lock(all.mutex);
  std::erase(all.entries, entry_);
}

void Member::begin(std::string_view what, milliseconds limit) {
  if (entry_) set_busy(*entry_, detail::Work(what, limit));
}

void Member::end() {
  if (entry_) set_idle(*entry_);
}

Busy::Busy(std::string_view what, milliseconds limit) {
  if (t_entry == nullptr) guest_.emplace(what, Kind::kPool);
  {
    const std::scoped_lock lock(t_entry->mutex);
    nested_ = t_entry->busy;
    if (nested_) outer_ = t_entry->work;
  }
  set_busy(*t_entry, detail::Work(what, limit));
}

Busy::~Busy() {
  if (nested_) {
    set_busy(*t_entry, outer_);
  } else {
    set_idle(*t_entry);
  }
}

void Busy::beat() {
  const std::scoped_lock lock(t_entry->mutex);
  t_entry->since = Clock::now();
  ++t_entry->count;
}

}  // namespace owl::async

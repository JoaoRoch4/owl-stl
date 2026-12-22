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
#elif defined(__APPLE__)
#include <pthread.h>
#elif defined(_WIN32)
#include <windows.h>

#include <bit>
#endif

#include "owl/async/plainmutex.h"
#include "owl/async/threadsafety.h"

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
  plain_mutex mutex;
  bool busy OWL_GUARDED_BY(mutex) = false;
  Work work OWL_GUARDED_BY(mutex);
  /** When the work began. */
  Clock::time_point since OWL_GUARDED_BY(mutex);
  /** Its last heartbeat, or since. */
  Clock::time_point beat OWL_GUARDED_BY(mutex);
  /** ThreadInfo::work. */
  std::uint64_t count OWL_GUARDED_BY(mutex) = 0;
};

}  // namespace detail

namespace {

/** The process's threads. Never destroyed: a thread may end after main(). */
struct Registry {
  detail::plain_mutex mutex;
  std::vector<std::shared_ptr<detail::Entry>> entries OWL_GUARDED_BY(mutex);
  std::uint64_t next_key OWL_GUARDED_BY(mutex) = 1;
  // A watchdog that found every thread idle sleeps on wake; the next thread
  // to turn busy wakes it. While one is awake, a Busy only reads resting.
  std::atomic<bool> resting = false;
  detail::plain_mutex wake_mutex;
  std::condition_variable_any wake;
  std::uint64_t wakes OWL_GUARDED_BY(wake_mutex) = 0;
};

Registry& registry() {
  static Registry* const kept = std::make_unique<Registry>().release();
  return *kept;
}

/** What every name ends in, to tell our threads from the libraries'. */
constexpr std::string_view kMark = "-owl";

thread_local detail::Entry* t_entry = nullptr;

std::vector<std::shared_ptr<detail::Entry>> entries() {
  Registry& all = registry();
  const detail::plain_lock lock(all.mutex);
  return all.entries;
}

void set_busy(detail::Entry& entry, const detail::Work& work) {
  {
    const detail::plain_lock lock(entry.mutex);
    entry.busy = true;
    entry.work = work;
    entry.since = Clock::now();
    entry.beat = entry.since;
    ++entry.count;
  }
  // After the entry: a watchdog about to rest sets resting before it looks
  // at the entries, so one of the two sees the other.
  if (registry().resting.load()) detail::wake_watchdogs();
}

void set_idle(detail::Entry& entry) {
  const detail::plain_lock lock(entry.mutex);
  entry.busy = false;
}

}  // namespace

std::string_view kind_name(Kind kind) {
  constexpr auto kNames =
      std::to_array<std::string_view>({"loop", "jthread", "qthread", "pool"});
  return kNames.at(static_cast<std::size_t>(kind));
}

void heartbeat() {
  if (t_entry == nullptr) return;
  const detail::plain_lock lock(t_entry->mutex);
  t_entry->beat = Clock::now();
  ++t_entry->count;
}

bool asked_to_die() {
  return t_entry != nullptr && t_entry->stop.stop_requested();
}

std::stop_token this_stop_token() {
  return t_entry != nullptr ? t_entry->stop : std::stop_token();
}

bool sleep_for(milliseconds time) {
  const std::stop_token stop = this_stop_token();
  std::mutex mutex;
  std::condition_variable_any wake;
  std::unique_lock lock(mutex);
  // Never ready: only the time or the stop end it.
  wake.wait_for(lock, stop, time, [] { return false; });
  return !stop.stop_requested();
}

std::vector<ThreadInfo> threads() {
  std::vector<ThreadInfo> found;
  for (const std::shared_ptr<detail::Entry>& entry : entries()) {
    const detail::plain_lock lock(entry->mutex);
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
      info.silent = duration_cast<milliseconds>(now - entry->beat);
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
    const detail::plain_lock lock(entry->mutex);
    return entry->busy;
  });
}

void wait_for_work(const std::stop_token& stop) {
  Registry& all = registry();
  plain_lock lock(all.wake_mutex);
  const std::uint64_t before = all.wakes;
  all.resting = true;
  if (!any_busy()) {
    all.wake.wait(lock.native(), stop,
                  [&all, before]() OWL_REQUIRES(all.wake_mutex) {
                    return all.wakes != before;
                  });
  }
  all.resting = false;
}

void wake_watchdogs() {
  Registry& all = registry();
  {
    const plain_lock lock(all.wake_mutex);
    ++all.wakes;
  }
  all.wake.notify_all();
}

void forgive(milliseconds by) {
  for (const std::shared_ptr<Entry>& entry : entries()) {
    const detail::plain_lock lock(entry->mutex);
    entry->since = std::min(entry->since + by, Clock::now());
    entry->beat = std::min(entry->beat + by, Clock::now());
  }
}

std::string system_name(std::string_view name) {
#if defined(__linux__)
  // The system keeps 15 characters: the name gives way, never the mark.
  name = name.substr(0, 15 - kMark.size());
#endif
  std::string shown(name);
  std::ranges::replace(shown, ' ', '-');
  return shown.append(kMark);
}

void name_this_thread(std::string_view name) {
  const std::string shown = system_name(name);
#if defined(__linux__)
  // The first thread's name is the process's (ps, pkill): left alone.
  if (syscall(SYS_gettid) == getpid()) return;
  // prctl and not pthread_setname_np, which older Android headers hide.
  prctl(PR_SET_NAME, shown.c_str(), 0, 0, 0);
#elif defined(__APPLE__)
  pthread_setname_np(shown.c_str());
#elif defined(_WIN32)
  // By its address: MinGW's headers don't have it.
  using SetDescription = HRESULT(WINAPI*)(HANDLE, PCWSTR);
  const auto set = std::bit_cast<SetDescription>(GetProcAddress(
      GetModuleHandleW(L"kernel32.dll"), "SetThreadDescription"));
  const std::wstring wide(shown.begin(), shown.end());
  if (set != nullptr) set(GetCurrentThread(), wide.c_str());
#endif
}

}  // namespace detail

Member::Member(std::string_view name, Kind kind, std::stop_token stop) {
  if (t_entry != nullptr) return;
  Registry& all = registry();
  const detail::plain_lock lock(all.mutex);
  entry_ = std::make_shared<detail::Entry>(name, kind, all.next_key++,
                                           std::move(stop));
  all.entries.push_back(entry_);
  t_entry = entry_.get();
}

Member::~Member() {
  if (!entry_) return;
  t_entry = nullptr;
  Registry& all = registry();
  const detail::plain_lock lock(all.mutex);
  std::erase(all.entries, entry_);
}

void Member::begin(std::string_view what, milliseconds limit) {
  if (entry_) set_busy(*entry_, detail::Work(what, limit));
}

void Member::end() {
  if (entry_) set_idle(*entry_);
}

Busy::Busy(std::string_view what, milliseconds limit) {
  if (t_entry == nullptr) {
    guest_.emplace(what, Kind::kPool);
    detail::name_this_thread(what);
  }
  {
    const detail::plain_lock lock(t_entry->mutex);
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
  if (guest_) detail::name_this_thread("pool");
}

}  // namespace owl::async

// SPDX-License-Identifier: BSD-3-Clause
// owl::async's registry: every thread of the program that said it exists,
// what kind it is and what it is doing (the user, 2026-12-22: "você põe a
// JThread e a QThread na STL, e aí todas são contadas pelo watchdog, mas o
// tipo muda"). A thread enters it as a Member (owl::async::thread<T>
// and the Qt event loop's LoopWatch do it themselves), and says what it is at
// with a Busy; a pool's thread, which is nobody's, is a member only while a
// Busy lasts. Idle threads cost nothing: nobody asks them for a heartbeat. The
// Watchdog (watchdog.h) reads it.
#ifndef OWL_ASYNC_REGISTRY_H
#define OWL_ASYNC_REGISTRY_H

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "owl/attributes.h"

namespace owl::async {

/** What a registered thread is. */
enum class Kind : std::uint8_t {
  kLoop,    /**< An event loop's own thread (the GUI's). */
  kJThread, /**< An owl::async::thread<std::jthread>. */
  kQThread, /**< An owl::async::thread<QThread>. */
  kPool,    /**< A pool's thread, while it runs a Busy. */
};

/** The kind's name, for a log: "loop", "jthread", "qthread", "pool". */
[[nodiscard]] std::string_view kind_name(Kind kind);

/** How long a piece of work may take before the watchdog speaks. */
inline constexpr std::chrono::milliseconds kWorkLimit{10'000};
/** A limit never reached: work that takes as long as it takes. */
inline constexpr std::chrono::milliseconds kNoLimit =
    std::chrono::milliseconds::max();

/** A thread, as it was when threads() looked. */
struct ThreadInfo {
  std::uint64_t key = 0; /**< Its own, never used again. */
  std::string name;
  Kind kind = Kind::kJThread;
  std::int64_t id = 0;                /**< The system's (gettid). */
  std::chrono::milliseconds alive{0}; /**< Since it registered. */
  bool asked = false; /**< Asked to die (thread<T>::ask_to_die()). */
  bool busy = false;
  std::string what;                     /**< The work, while busy. */
  std::chrono::milliseconds working{0}; /**< Since it began. */
  std::chrono::milliseconds silent{0};  /**< Since its last heartbeat. */
  std::chrono::milliseconds limit{0};   /**< The work's. */
  std::uint64_t work = 0; /**< Counts its pieces of work: another number is
                             another piece, or a beat. */
};

/**
 * Whether the calling thread was asked to die: long work looks between its
 * steps and returns (the user, 2026-12-22: "nao esquece do raii e ask to
 * die"). The same on every kind of thread; false on one nobody can ask (the
 * GUI's, a pool's).
 */
[[nodiscard]] bool asked_to_die();

/** What asks the calling thread to die, for a wait that must end then
 * (condition_variable<T>::wait()); one that never asks on a thread nobody can
 * ask. */
[[nodiscard]] std::stop_token this_stop_token();

/** Sleeps for time, or until the calling thread is asked to die; whether it
 * slept it all. */
bool sleep_for(std::chrono::milliseconds time);

/**
 * The calling thread is alive and getting on with its work: the work's limit
 * counts from now again (the user, 2026-12-22: "E o heartbeat"). Long work
 * calls it at each step (a file, a frame), so its limit is a step's and not
 * the whole's. Cheap: a lock nobody else wants. Nothing on a thread that
 * isn't registered. An idle thread beats for nobody.
 */
void heartbeat();

/** Every registered thread, the oldest first. */
[[nodiscard]] std::vector<ThreadInfo> threads();

namespace detail {

struct Entry;

/** What a thread is at: a name cut to fit, never on the heap. */
struct Work {
  static constexpr std::size_t kNameSize = 64;
  std::array<char, kNameSize> name{};
  std::size_t length = 0;
  std::chrono::milliseconds limit{0};

  Work() = default;
  Work(std::string_view what, std::chrono::milliseconds work_limit);
  [[nodiscard]] std::string_view what() const OWL_LIFETIMEBOUND {
    return {name.data(), length};
  }
};

/** "waiting for <name>", the wait as a piece of work. */
Work waiting_for(std::string_view name);

/** The calling thread's entry, or null. */
[[nodiscard]] Entry* current();

/** Whether some thread is busy; the watchdog's next look needs one. */
[[nodiscard]] bool any_busy();
/** Sleeps until a thread turns busy, or stop. */
void wait_for_work(const std::stop_token& stop);
/** Wakes every wait_for_work(). */
void wake_watchdogs();
/** Moves every work's start later by `by`: the process was frozen. */
void forgive(std::chrono::milliseconds by);

/**
 * The name a debugger, perf and top show for a thread: name-owl (the user,
 * 2026-12-22: "seria bom as threads terem nomes também … senão fica aquele
 * monte de x1009"), with - for spaces, and on Linux name cut so that the
 * whole fits its 15 characters. A pool's thread has its work's.
 */
[[nodiscard]] std::string system_name(std::string_view name);
/** Names the calling thread so; not the program's first one, whose name is
 * the process's. */
void name_this_thread(std::string_view name);

}  // namespace detail

/**
 * The calling thread in the registry, from here to the end of the scope. The
 * same thread makes and destroys it; a thread already in keeps its first
 * entry, and this one is then empty.
 */
class Member {
 public:
  /** stop is what asks this thread to die (asked_to_die()). */
  Member(std::string_view name, Kind kind, std::stop_token stop = {});
  ~Member();
  Member(const Member&) = delete;
  Member& operator=(const Member&) = delete;

  /** The thread is at what, from now. */
  void begin(std::string_view what, std::chrono::milliseconds limit);
  /** The thread has nothing to do. */
  void end();

 private:
  std::shared_ptr<detail::Entry> entry_;
};

/**
 * The calling thread is at what until the end of the scope; the watchdog
 * speaks if limit goes by with no heartbeat(). Inside another Busy it covers
 * it, and the outer one's time starts again after it. On a thread that isn't in
 * the registry (a pool's), it is a member of kind kPool while this lasts.
 */
class Busy {
 public:
  explicit Busy(std::string_view what,
                std::chrono::milliseconds limit = kWorkLimit);
  ~Busy();
  Busy(const Busy&) = delete;
  Busy& operator=(const Busy&) = delete;

 private:
  std::optional<Member> guest_;  // The pool's thread, registered for this.
  detail::Work outer_;           // What it was at before; empty: nothing.
  bool nested_ = false;
};

}  // namespace owl::async

#endif  // OWL_ASYNC_REGISTRY_H

// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_LOG_LOGGER_H
#define OWL_LOG_LOGGER_H

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <format>
#include <mutex>
#include <source_location>
#include <string_view>
#include <type_traits>
#include <utility>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include "owl/hdelegate.h"
#include "owl/log/level.h"

/**
 * owl::log, a log with no macros (the user, 2026-12-12: "crie a biblioteca
 * owl::log sem macros static e pode ser deslogada e ajustada a verbose em
 * runtime e saber se o app é debug ou realese", "e colorido"):
 *
 * - functions, not macros: where a message comes from is a
 *   std::source_location taken at the call, and its format is checked when
 *   the app compiles, as std::format's;
 * - no global state: the app owns its Logger (or several), and passes it
 *   to whoever logs;
 * - at run time: on and off (set_enabled), the level (set_level, a name
 *   read from an option by level_from), the colors and the sink; the
 *   colored sink is owl::term::print::write_log(), on termcolor;
 * - the build (kBuild): a Logger starts at the level its build suggests,
 *   and says which it was (build());
 * - no heap: a message is formatted into a buffer on the stack (cut at
 *   kMessageSize), and the sink is an HDelegate.
 */
namespace owl::log {

/** The longest message a Record carries; a longer one is cut, ending "...". */
inline constexpr std::size_t kMessageSize = 1024;

/** One message, as a sink receives it. */
struct Record {
  Level level = Level::kInfo; /**< How much it matters. */
  std::string_view message;   /**< Valid only while the sink runs. */
  std::source_location where; /**< The call that logged it. */
  std::chrono::system_clock::time_point time; /**< When. */
  bool colors = false; /**< Whether the logger wants it colored. */
};

/** Where the records go: a call kept without the heap. */
using Sink = HDelegate<void(const Record&)>;

/** Whether a logger colors its records. */
enum class Colors : std::uint8_t {
  kAuto,   /**< When standard error is a terminal and NO_COLOR isn't set. */
  kAlways, /**< Always (a pipe into a pager that shows them). */
  kNever,  /**< Never (a file). */
};

/** The file of a path, without its folders. */
constexpr std::string_view base_name(std::string_view path) {
  const std::size_t slash = path.find_last_of("/\\");
  return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

/**
 * Whether standard error takes colors: no when NO_COLOR is set (even
 * empty, as owl::term::print::colors_wanted() reads it), else whether it
 * is a terminal.
 */
inline bool stderr_wants_colors() {
  if (std::getenv("NO_COLOR") != nullptr) return false;
#ifdef _WIN32
  return _isatty(_fileno(stderr)) != 0;
#else
  return isatty(STDERR_FILENO) == 1;
#endif
}

/**
 * The default sink: one plain line on standard error, "level file:line
 * message", one fwrite per line so two threads' lines don't mix. It never
 * colors: owl::term::print::write_log() is the colored one, on termcolor,
 * whose named colors work on Windows' console too (the user, 2026-12-12:
 * "usa o termcolor pro windows").
 */
inline void write_stderr(const Record& record) {
  std::array<char, kMessageSize + 512> line{};
  const auto written = std::format_to_n(
      line.data(), static_cast<std::ptrdiff_t>(line.size()), "{:<7} {}:{} {}\n",
      name_of(record.level), base_name(record.where.file_name()),
      record.where.line(), record.message);
  std::size_t size = static_cast<std::size_t>(written.size);
  if (size > line.size()) {
    size = line.size();
    line.back() = '\n';  // Cut: the line still ends.
  }
  std::fwrite(line.data(), 1, size, stderr);
}

/**
 * A message's format, checked when the app compiles, and where it was
 * written: the call's location comes in as the default argument of this
 * constructor, which is how a function, not a macro, learns its caller's
 * file and line.
 */
template <class... Args>
struct Format {
  template <class Text>
    requires std::convertible_to<const Text&, std::string_view>
  consteval Format(  // NOLINT(google-explicit-constructor)
      const Text& text,
      std::source_location where = std::source_location::current())
      : text(text), where(where) {}

  std::format_string<Args...> text; /**< The format, as std::format's. */
  std::source_location where;       /**< The call that logs. */
};

namespace detail {

/**
 * How much of buffer to keep for a message that wanted wanted bytes: all
 * of it when it fit; else cut on a character's edge (never inside a UTF-8
 * sequence) and marked with "...".
 */
inline std::size_t fit(std::array<char, kMessageSize>& buffer,
                       std::size_t wanted) {
  if (wanted <= buffer.size()) return wanted;
  constexpr std::string_view kCut = "...";
  std::size_t keep = buffer.size() - kCut.size();
  // buffer[keep] is the first byte left out: a continuation byte there
  // means the character it belongs to would be split.
  while (keep > 0 &&
         (static_cast<unsigned char>(buffer[keep]) & 0xC0U) == 0x80U) {
    --keep;
  }
  std::ranges::copy(kCut, buffer.begin() + static_cast<std::ptrdiff_t>(keep));
  return keep + kCut.size();
}

}  // namespace detail

/**
 * A log: messages at or above its level go to its sink while it is on.
 * Thread-safe: any thread may log or change its settings; the sink is
 * called under a lock, one record at a time.
 *
 *   owl::log::Logger log(owl::log::kBuild);
 *   if (const auto level = owl::log::level_from(option)) log.set_level(*level);
 *   log.info("{} files in {}", count, folder);
 */
class Logger {
 public:
  /**
   * A logger for an app built as build (owl::log::kBuild, read in the
   * app's own file), at the level that build suggests (default_level()):
   * debug's messages show in a debug build only. The sink's target must
   * outlive the logger (an HDelegate doesn't own it).
   */
  explicit Logger(Build build, Sink sink = Sink::of<&write_stderr>(),
                  Colors colors = Colors::kAuto)
      : build_(build), level_(default_level(build)), sink_(sink) {
    set_colors(colors);
  }

  Logger(const Logger&) = delete;
  Logger& operator=(const Logger&) = delete;

  /** How the app was built, as the constructor was told. */
  [[nodiscard]] Build build() const { return build_; }

  /** On or off: off, nothing is formatted nor written. */
  void set_enabled(bool on) { enabled_.store(on, std::memory_order_relaxed); }
  [[nodiscard]] bool enabled() const {
    return enabled_.load(std::memory_order_relaxed);
  }

  /** The least level written (the verbosity). */
  void set_level(Level level) {
    level_.store(level, std::memory_order_relaxed);
  }
  [[nodiscard]] Level level() const {
    return level_.load(std::memory_order_relaxed);
  }

  /** Colors on, off, or by standard error (read now, not at each line). */
  void set_colors(Colors colors) {
    const bool on = colors == Colors::kAlways ||
                    (colors == Colors::kAuto && stderr_wants_colors());
    colors_.store(on, std::memory_order_relaxed);
  }
  /** Whether the records ask for colors. */
  [[nodiscard]] bool colors() const {
    return colors_.load(std::memory_order_relaxed);
  }

  /** Where the records go; an empty sink drops them. */
  void set_sink(Sink sink) {
    const std::scoped_lock lock(mutex_);
    sink_ = sink;
  }

  /** Whether a message at level would be written: test before costly work. */
  [[nodiscard]] bool wants(Level level) const {
    return enabled() && level >= this->level();
  }

  /** A message at level, given at run time. */
  template <class... Args>
  void write(Level level, Format<std::type_identity_t<Args>...> format,
             Args&&... args) const {
    if (!wants(level)) return;
    std::array<char, kMessageSize> buffer;  // NOLINT: written before it's read
    std::size_t size = 0;
    try {
      const auto written = std::format_to_n(
          buffer.data(), static_cast<std::ptrdiff_t>(buffer.size()),
          format.text, std::forward<Args>(args)...);
      size = detail::fit(buffer, static_cast<std::size_t>(written.size));
    } catch (const std::exception&) {
      // A format that fails at run time (a width out of range): the log
      // says so instead of throwing into its caller.
      constexpr std::string_view kFailed =
          "owl::log: this message could not be formatted";
      std::ranges::copy(kFailed, buffer.begin());
      size = kFailed.size();
    }
    const Record record{.level = level,
                        .message = std::string_view(buffer.data(), size),
                        .where = format.where,
                        .time = std::chrono::system_clock::now(),
                        .colors = colors()};
    const std::scoped_lock lock(mutex_);
    if (sink_) sink_(record);
  }

  template <class... Args>
  void trace(Format<std::type_identity_t<Args>...> format,
             Args&&... args) const {
    write(Level::kTrace, format, std::forward<Args>(args)...);
  }
  template <class... Args>
  void debug(Format<std::type_identity_t<Args>...> format,
             Args&&... args) const {
    write(Level::kDebug, format, std::forward<Args>(args)...);
  }
  template <class... Args>
  void info(Format<std::type_identity_t<Args>...> format,
            Args&&... args) const {
    write(Level::kInfo, format, std::forward<Args>(args)...);
  }
  template <class... Args>
  void warning(Format<std::type_identity_t<Args>...> format,
               Args&&... args) const {
    write(Level::kWarning, format, std::forward<Args>(args)...);
  }
  template <class... Args>
  void error(Format<std::type_identity_t<Args>...> format,
             Args&&... args) const {
    write(Level::kError, format, std::forward<Args>(args)...);
  }

 private:
  Build build_;
  std::atomic<bool> enabled_{true};
  std::atomic<Level> level_;
  std::atomic<bool> colors_{false};
  mutable std::mutex mutex_;
  Sink sink_;  // Under mutex_.
};

}  // namespace owl::log

#endif  // OWL_LOG_LOGGER_H

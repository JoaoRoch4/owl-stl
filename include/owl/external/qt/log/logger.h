// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::log::Logger: owl::log for a Qt app (the user,
// 2026-12-14: "o log tem que ser igual o original, com templates e nível
// dinâmico em tempo de execução, sem macros", made "para funcionar numa
// janela do QML"). The same shape as owl::log::Logger: the format checked
// when the app compiles, the call's place from a std::source_location, on,
// off and the level changed at run time, no global state; the message is a
// QString and each line carries its Category.
#ifndef OWL_EXTERNAL_QT_LOG_LOGGER_H
#define OWL_EXTERNAL_QT_LOG_LOGGER_H

#include <QDateTime>
#include <QString>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <exception>
#include <format>
#include <mutex>
#include <optional>
#include <source_location>
#include <string_view>
#include <type_traits>
#include <utility>

#include "owl/external/qt/log/category.h"
#include "owl/external/qt/log/format.h"
#include "owl/hdelegate.h"
#include "owl/log/format.h"
#include "owl/log/level.h"
#include "owl/log/logger.h"

namespace owl::external::qt::log {

/** One line, as a sink gets it. */
struct Record {
  owl::log::Level level = owl::log::Level::kInfo; /**< How much it matters. */
  QString message;                                /**< The text, formatted. */
  QString category;           /**< Its Category's name; empty for Qt's own. */
  std::source_location where; /**< The call; empty for a forwarded line. */
  QDateTime time;             /**< When. */
};

/**
 * Where the records go: called on the thread that logged, outside the
 * Logger's lock, so from several threads at once: it guards its own state.
 */
using Sink = HDelegate<void(const Record&)>;

namespace detail {

/**
 * Whether this thread is inside a sink: a line logged from there (a sink
 * that warns through Qt) would take the logger's lock again and deadlock,
 * so it is dropped by the logger and the bridge sends it to the handler
 * before it alone.
 */
inline bool& in_sink() {
  thread_local bool inside = false;
  return inside;
}

}  // namespace detail

/**
 * A log for a Qt app. Thread-safe as owl::log::Logger: any thread logs or
 * changes its settings, and the sink is called under a lock, one record at
 * a time.
 *
 *   constinit Category kFiles("owl.storage");
 *   Logger log(owl::log::kBuild, sink);
 *   log.info(kFiles, "{} files in {}", count, folder);
 */
class Logger {
 public:
  /**
   * A logger for an app built as build, at the level that build suggests
   * (owl::log::default_level()). The sink's target must outlive it.
   */
  explicit Logger(owl::log::Build build, Sink sink = {})
      : build_(build), level_(owl::log::default_level(build)), sink_(sink) {}

  Logger(const Logger&) = delete;
  Logger& operator=(const Logger&) = delete;

  /** How the app was built, as the constructor was told. */
  [[nodiscard]] owl::log::Build build() const { return build_; }

  /** On or off: off, nothing is formatted nor written. */
  void set_enabled(bool on) { enabled_.store(on, std::memory_order_relaxed); }
  [[nodiscard]] bool enabled() const {
    return enabled_.load(std::memory_order_relaxed);
  }

  /** The least level written, for a category without one of its own. */
  void set_level(owl::log::Level level) {
    level_.store(level, std::memory_order_relaxed);
  }
  [[nodiscard]] owl::log::Level level() const {
    return level_.load(std::memory_order_relaxed);
  }

  /** Where the records go; an empty sink drops them. */
  void set_sink(Sink sink) {
    const std::scoped_lock lock(mutex_);
    sink_ = sink;
  }

  /** Whether a line of category at level would be written. */
  [[nodiscard]] bool wants(const Category& category,
                           owl::log::Level level) const {
    return wants(category.level(), level);
  }

  /** A message at level, given at run time. */
  template <class... Args>
  void write(const Category& category, owl::log::Level level,
             owl::log::Format<std::type_identity_t<Args>...> format,
             Args&&... args) const {
    if (!wants(category, level)) return;
    std::array<char, owl::log::kMessageSize> buffer;  // NOLINT: written first
    std::size_t size = 0;
    try {
      const auto written = std::format_to_n(
          buffer.data(), static_cast<std::ptrdiff_t>(buffer.size()),
          format.text, std::forward<Args>(args)...);
      size =
          owl::log::detail::fit(buffer, static_cast<std::size_t>(written.size));
    } catch (const std::exception&) {
      // A format that fails at run time: say so instead of throwing.
      constexpr std::string_view kFailed =
          "owl::log: this message could not be formatted";
      std::ranges::copy(kFailed, buffer.begin());
      size = kFailed.size();
    }
    deliver(category.name(), level,
            QString::fromUtf8(buffer.data(), static_cast<qsizetype>(size)),
            format.where);
  }

  template <class... Args>
  void trace(const Category& category,
             owl::log::Format<std::type_identity_t<Args>...> format,
             Args&&... args) const {
    write(category, owl::log::Level::kTrace, format,
          std::forward<Args>(args)...);
  }
  template <class... Args>
  void debug(const Category& category,
             owl::log::Format<std::type_identity_t<Args>...> format,
             Args&&... args) const {
    write(category, owl::log::Level::kDebug, format,
          std::forward<Args>(args)...);
  }
  template <class... Args>
  void info(const Category& category,
            owl::log::Format<std::type_identity_t<Args>...> format,
            Args&&... args) const {
    write(category, owl::log::Level::kInfo, format,
          std::forward<Args>(args)...);
  }
  template <class... Args>
  void warning(const Category& category,
               owl::log::Format<std::type_identity_t<Args>...> format,
               Args&&... args) const {
    write(category, owl::log::Level::kWarning, format,
          std::forward<Args>(args)...);
  }
  template <class... Args>
  void error(const Category& category,
             owl::log::Format<std::type_identity_t<Args>...> format,
             Args&&... args) const {
    write(category, owl::log::Level::kError, format,
          std::forward<Args>(args)...);
  }

  /**
   * A message already written elsewhere (Qt's own, the script's), passed
   * as it is: no format, the same level checks.
   */
  void forward(const Category& category, owl::log::Level level, QString message,
               std::source_location where) const {
    if (!wants(category, level)) return;
    deliver(category.name(), level, std::move(message), where);
  }
  /** The same, for a category known only by name (Qt's): the logger's level. */
  void forward(std::string_view category, owl::log::Level level,
               QString message, std::source_location where) const {
    if (!wants(std::nullopt, level)) return;
    deliver(category, level, std::move(message), where);
  }

 private:
  [[nodiscard]] bool wants(std::optional<owl::log::Level> own,
                           owl::log::Level level) const {
    return enabled() && level >= own.value_or(this->level());
  }

  void deliver(std::string_view category, owl::log::Level level,
               QString message, std::source_location where) const {
    if (detail::in_sink()) return;  // From inside a sink: see in_sink().
    const Record record{
        .level = level,
        .message = std::move(message),
        .category = QString::fromUtf8(category.data(),
                                      static_cast<qsizetype>(category.size())),
        .where = where,
        .time = QDateTime::currentDateTime()};
    // The sink is copied under the lock and called outside it (the user,
    // 2026-12-14: "Revisa se nada esta bloqueando a main theread e a de ui"):
    // held across the call, one thread's line made every other thread's
    // wait (perf: a quarter of a busy log's time in the lock's wait and
    // wake). A sink is called from many threads at once, so it guards its
    // own state (Ring, Fanout's sinks, the app's file writer).
    Sink sink;
    {
      const std::scoped_lock lock(mutex_);
      sink = sink_;
    }
    if (!sink) return;
    detail::in_sink() = true;
    sink(record);
    detail::in_sink() = false;
  }

  owl::log::Build build_;
  std::atomic<bool> enabled_{true};
  std::atomic<owl::log::Level> level_;
  mutable std::mutex mutex_;
  Sink sink_;  // Under mutex_.
};

}  // namespace owl::external::qt::log

#endif  // OWL_EXTERNAL_QT_LOG_LOGGER_H

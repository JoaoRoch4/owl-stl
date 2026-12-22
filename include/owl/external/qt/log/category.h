// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::log::Category: where a line comes from, as an object
// instead of Qt's Q_LOGGING_CATEGORY macro (the user, 2026-12-14: "sem
// macros"), with a level of its own that changes at run time.
#ifndef OWL_EXTERNAL_QT_LOG_CATEGORY_H
#define OWL_EXTERNAL_QT_LOG_CATEGORY_H

#include <atomic>
#include <cstdint>
#include <optional>
#include <string_view>
#include <type_traits>

#include "owl/attributes.h"
#include "owl/log/level.h"

namespace owl::external::qt::log {

/**
 * A named source of log lines ("owl.bridge.ibh"). Declared constinit where
 * the code that logs lives; its level, when set, replaces the logger's for
 * its lines, and changes at once from any thread.
 */
class Category {
 public:
  constexpr explicit Category(std::string_view name OWL_LIFETIMEBOUND)
      : name_(name) {}

  Category(const Category&) = delete;
  Category& operator=(const Category&) = delete;

  /** The name the lines carry. */
  [[nodiscard]] constexpr std::string_view name() const { return name_; }

  /** Its own least level; empty, the logger's. */
  void set_level(std::optional<owl::log::Level> level) {
    level_.store(level ? static_cast<std::uint8_t>(*level) : kNone,
                 std::memory_order_relaxed);
  }
  [[nodiscard]] std::optional<owl::log::Level> level() const {
    const std::uint8_t value = level_.load(std::memory_order_relaxed);
    if (value == kNone) return std::nullopt;
    return static_cast<owl::log::Level>(value);
  }

 private:
  static_assert(
      std::is_same_v<std::underlying_type_t<owl::log::Level>, std::uint8_t>);
  static constexpr std::uint8_t kNone = 0xFF; /**< No level of its own. */

  std::string_view name_;
  std::atomic<std::uint8_t> level_{kNone};
};

}  // namespace owl::external::qt::log

#endif  // OWL_EXTERNAL_QT_LOG_CATEGORY_H

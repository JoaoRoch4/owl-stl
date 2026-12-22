// SPDX-License-Identifier: BSD-3-Clause
// owl::log's message format, apart from the Logger so a sibling logger (the
// Qt one, include/owl/external/qt/log) takes the same compile-time check
// without copying it.
#ifndef OWL_LOG_FORMAT_H
#define OWL_LOG_FORMAT_H

#include <concepts>
#include <cstddef>
#include <format>
#include <source_location>
#include <string_view>

namespace owl::log {

/** The longest message a Record carries; a longer one is cut, ending "...". */
inline constexpr std::size_t kMessageSize = 1024;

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
      const Text& written,
      std::source_location call = std::source_location::current())
      : text(written), where(call) {}

  std::format_string<Args...> text; /**< The format, as std::format's. */
  std::source_location where;       /**< The call that logs. */
};

}  // namespace owl::log

#endif  // OWL_LOG_FORMAT_H

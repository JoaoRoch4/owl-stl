// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_TERM_PRINT_LOGSINK_H
#define OWL_TERM_PRINT_LOGSINK_H

#include <cstddef>
#include <iostream>
#include <ostream>
#include <string_view>
#include <termcolor/termcolor.hpp>

#include "owl/log/level.h"
#include "owl/log/logger.h"

/**
 * owl::log's colored sink, on termcolor (the user, 2026-12-12: "e
 * colorido", "usa o termcolor pro windows"): termcolor's named colors, not
 * 24-bit ones, because on Windows' console API, termcolor's default there,
 * only the named ones are drawn.
 */
namespace owl::term::print {

/** A level's color: trace grey, debug cyan, info green, warning and error
 * bold yellow and bold red. */
inline std::ostream& tint(std::ostream& out, owl::log::Level level) {
  switch (level) {
    case owl::log::Level::kTrace:
      return out << termcolor::bright_grey;
    case owl::log::Level::kDebug:
      return out << termcolor::cyan;
    case owl::log::Level::kInfo:
      return out << termcolor::green;
    case owl::log::Level::kWarning:
      return out << termcolor::bold << termcolor::yellow;
    case owl::log::Level::kError:
      return out << termcolor::bold << termcolor::red;
  }
  return out;
}

/**
 * One record on out, "level file:line message", as owl::log::write_stderr()
 * writes it. When the record asks for colors (the Logger decided, by its
 * Colors and the terminal), the level in its color, the location grey,
 * and a warning's or an error's message in its color too; termcolor is
 * told to color out even when it isn't a terminal, since the Logger
 * already chose.
 */
inline void put_log(std::ostream& out, const owl::log::Record& record) {
  constexpr std::size_t kTagWidth = 7;  // "warning", the longest name.
  const std::string_view name = owl::log::name_of(record.level);
  const std::string_view file = owl::log::base_name(record.where.file_name());
  const bool loud = record.level >= owl::log::Level::kWarning;
  if (record.colors) {
    out << termcolor::colorize;
    tint(out, record.level);
  }
  out << name;
  for (std::size_t column = name.size(); column < kTagWidth; ++column) {
    out << ' ';
  }
  if (record.colors) out << termcolor::reset;
  out << ' ';
  if (record.colors) out << termcolor::bright_grey;
  out << file << ':' << record.where.line();
  if (record.colors) out << termcolor::reset;
  out << ' ';
  if (record.colors && loud) tint(out, record.level);
  out << record.message;
  if (record.colors && loud) out << termcolor::reset;
  out << '\n';
}

/** The colored sink for a Logger: put_log() on standard error. */
inline void write_log(const owl::log::Record& record) {
  put_log(std::cerr, record);
}

}  // namespace owl::term::print

#endif  // OWL_TERM_PRINT_LOGSINK_H

// SPDX-License-Identifier: BSD-3-Clause
// owl::log's colored sink, on termcolor (owl/term/print/logsink.h).
#include "owl/term/print/logsink.h"

#include <cstddef>
#include <iostream>
#include <ostream>
#include <string_view>
#include <termcolor/termcolor.hpp>

#include "owl/log/level.h"
#include "owl/log/logger.h"

namespace owl::term::print {

std::ostream& tint(std::ostream& out, owl::log::Level level) {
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

void put_log(std::ostream& out, const owl::log::Record& record) {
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

void write_log(const owl::log::Record& record) { put_log(std::cerr, record); }

}  // namespace owl::term::print

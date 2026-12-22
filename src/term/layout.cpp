// SPDX-License-Identifier: BSD-3-Clause
// How a text takes a terminal's rows (owl/term/print/layout.h).
#include "owl/term/print/layout.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace owl::term::print {

namespace {

/** One UTF-8 character's bytes, from its first. */
std::size_t char_bytes(unsigned char first) {
  if (first < 0x80) return 1;
  if ((first >> 5) == 0x6) return 2;
  if ((first >> 4) == 0xE) return 3;
  if ((first >> 3) == 0x1E) return 4;
  return 1;
}

}  // namespace

std::string_view Layout::indent(std::size_t columns) {
  // Room for the indent and a few characters after it, or none.
  return columns > (kIndent.size() * 2) + 1 ? kIndent : std::string_view();
}

std::vector<std::string> Layout::wrap(std::string_view text,
                                      std::size_t columns) {
  const std::size_t first = std::max<std::size_t>(columns, 2) - 1;
  const std::size_t rest = first - indent(columns).size();
  std::vector<std::string> lines(1);
  std::size_t used = 0;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t length = std::min(
        char_bytes(static_cast<unsigned char>(text[at])), text.size() - at);
    if (used == (lines.size() == 1 ? first : rest)) {
      lines.emplace_back();
      used = 0;
    }
    lines.back().append(text.substr(at, length));
    ++used;
    at += length;
  }
  return lines;
}

std::size_t Layout::width(std::string_view text) {
  std::size_t columns = 0;
  for (std::size_t at = 0; at < text.size(); ++columns) {
    at += char_bytes(static_cast<unsigned char>(text[at]));
  }
  return columns;
}

std::size_t Layout::rows(std::string_view text, std::size_t columns) {
  return wrap(text, columns).size();
}

}  // namespace owl::term::print

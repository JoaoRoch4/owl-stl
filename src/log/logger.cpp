// SPDX-License-Identifier: BSD-3-Clause
// owl::log's default sink and what of the Logger is no template
// (owl/log/logger.h).
#include "owl/log/logger.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <source_location>
#include <string_view>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace owl::log {

bool stderr_wants_colors() {
  if (std::getenv("NO_COLOR") != nullptr) return false;
#ifdef _WIN32
  return _isatty(_fileno(stderr)) != 0;
#else
  return isatty(STDERR_FILENO) == 1;
#endif
}

void write_stderr(const Record& record) {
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

namespace detail {

std::size_t fit(std::array<char, kMessageSize>& buffer, std::size_t wanted) {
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

std::size_t put_failure(std::array<char, kMessageSize>& buffer) {
  constexpr std::string_view kFailed =
      "owl::log: this message could not be formatted";
  std::ranges::copy(kFailed, buffer.begin());
  return kFailed.size();
}

}  // namespace detail

Logger::Logger(Build build, Sink sink, Colors colors)
    : build_(build), level_(default_level(build)), sink_(sink) {
  set_colors(colors);
}

void Logger::set_colors(Colors colors) {
  const bool on = colors == Colors::kAlways ||
                  (colors == Colors::kAuto && stderr_wants_colors());
  colors_.store(on, std::memory_order_relaxed);
}

void Logger::set_sink(Sink sink) {
  const owl::async::detail::plain_lock lock(mutex_);
  sink_ = sink;
}

void Logger::deliver(Level level, std::string_view message,
                     std::source_location where) const {
  const Record record{.level = level,
                      .message = message,
                      .where = where,
                      .time = std::chrono::system_clock::now(),
                      .colors = colors()};
  const owl::async::detail::plain_lock lock(mutex_);
  if (sink_) sink_(record);
}

}  // namespace owl::log

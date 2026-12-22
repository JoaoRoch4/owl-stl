// SPDX-License-Identifier: BSD-3-Clause
// What of owl::external::qt::log::Logger is no template
// (owl/external/qt/log/logger.h).
#include "owl/external/qt/log/logger.h"

#include <QDateTime>
#include <QString>
#include <optional>
#include <source_location>
#include <string_view>
#include <utility>

#include "owl/async/plainmutex.h"
#include "owl/external/qt/log/category.h"
#include "owl/log/level.h"

namespace owl::external::qt::log {

namespace detail {

bool& in_sink() {
  thread_local bool inside = false;
  return inside;
}

}  // namespace detail

Logger::Logger(owl::log::Build build, Sink sink)
    : build_(build), level_(owl::log::default_level(build)), sink_(sink) {}

void Logger::set_sink(Sink sink) {
  const owl::async::detail::plain_lock lock(mutex_);
  sink_ = sink;
}

void Logger::forward(const Category& category, owl::log::Level level,
                     QString message, std::source_location where) const {
  if (!wants(category, level)) return;
  deliver(category.name(), level, std::move(message), where);
}

void Logger::forward(std::string_view category, owl::log::Level level,
                     QString message, std::source_location where) const {
  if (!wants(std::nullopt, level)) return;
  deliver(category, level, std::move(message), where);
}

void Logger::deliver(std::string_view category, owl::log::Level level,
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
    const owl::async::detail::plain_lock lock(mutex_);
    sink = sink_;
  }
  if (!sink) return;
  detail::in_sink() = true;
  sink(record);
  detail::in_sink() = false;
}

}  // namespace owl::external::qt::log

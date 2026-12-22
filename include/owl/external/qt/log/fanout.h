// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::log::Fanout: one sink for several (the log file and
// the ring the window reads), called in order. The logger has one sink.
#ifndef OWL_EXTERNAL_QT_LOG_FANOUT_H
#define OWL_EXTERNAL_QT_LOG_FANOUT_H

#include <array>
#include <cstddef>

#include "owl/attributes.h"
#include "owl/external/qt/log/logger.h"

namespace owl::external::qt::log {

/** N sinks behind one; an empty one is skipped. Must outlive its sink(). */
template <std::size_t N>
class Fanout {
 public:
  explicit Fanout(std::array<Sink, N> sinks) : sinks_(sinks) {}

  /** The sink to give the logger. */
  [[nodiscard]] Sink sink() OWL_LIFETIMEBOUND {
    return Sink::bind<&Fanout::deliver>(*this);
  }

 private:
  void deliver(const Record& record) {
    for (const Sink& sink : sinks_) {
      if (sink) sink(record);
    }
  }

  std::array<Sink, N> sinks_;
};

}  // namespace owl::external::qt::log

#endif  // OWL_EXTERNAL_QT_LOG_FANOUT_H

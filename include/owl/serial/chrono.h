// SPDX-License-Identifier: BSD-3-Clause

// A std::chrono::system_clock::time_point for reflect-cpp, as whole
// milliseconds since 1970 (UTC): owl::fileinfo's dates and any struct
// owl::serial writes. A number, not a date text: it is smaller and faster
// in MessagePack, and reflect-cpp's own date text (ParserTimePoint, which
// it picks before any rfl::Reflector) reads a date before 1970 back with
// the wrong sign.

#ifndef OWL_SERIAL_CHRONO_H
#define OWL_SERIAL_CHRONO_H

#include <chrono>
#include <cstdint>
#include <map>
#include <rfl.hpp>
#include <string>

namespace rfl::parsing {

/**
 * A system_clock time_point as milliseconds since 1970: truncated toward
 * zero on the way out (a date before 1970 is negative), exact on the way
 * back.
 *
 * A partial specialization, more specialized than reflect-cpp's default
 * Parser, so it wins over the date text the default would write.
 */
template <class R, class W, class ProcessorsType>
  requires AreReaderAndWriter<R, W, std::chrono::system_clock::time_point>
struct Parser<R, W, std::chrono::system_clock::time_point, ProcessorsType> {
  using TimePoint = std::chrono::system_clock::time_point;
  using Millis = Parser<R, W, std::int64_t, ProcessorsType>;

  static Result<TimePoint> read(const R& r,
                                const typename R::InputVarType& var) noexcept {
    return Millis::read(r, var).transform([](std::int64_t ms) {
      return TimePoint(std::chrono::duration_cast<TimePoint::duration>(
          std::chrono::milliseconds(ms)));
    });
  }

  template <class P>
  static void write(const W& w, const TimePoint& time, const P& parent) {
    Millis::write(w,
                  static_cast<std::int64_t>(
                      std::chrono::duration_cast<std::chrono::milliseconds>(
                          time.time_since_epoch())
                          .count()),
                  parent);
  }

  static schema::Type to_schema(
      std::map<std::string, schema::Type>* definitions) {
    return Millis::to_schema(definitions);
  }
};

}  // namespace rfl::parsing

#endif  // OWL_SERIAL_CHRONO_H

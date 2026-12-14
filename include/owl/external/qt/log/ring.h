// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::log::Ring: the last lines of the log, numbered, for a
// window (QML) or a debug route to read while the app runs. A sink of the
// logger; it tells whoever asked when a line comes in.
#ifndef OWL_EXTERNAL_QT_LOG_RING_H
#define OWL_EXTERNAL_QT_LOG_RING_H

#include <QList>
#include <QtGlobal>
#include <mutex>

#include "owl/external/qt/log/logger.h"
#include "owl/hdelegate.h"

namespace owl::external::qt::log {

/**
 * The last capacity lines, numbered from 1 in the order they came. Any
 * thread adds and reads. The notice is called on the thread that logged,
 * outside the lock: whoever listens moves to its own thread (a queued call).
 */
class Ring {
 public:
  /** One line and its number. */
  struct Line {
    qint64 seq = 0;
    Record record;
  };

  explicit Ring(qsizetype capacity) : capacity_(capacity > 0 ? capacity : 1) {}

  Ring(const Ring&) = delete;
  Ring& operator=(const Ring&) = delete;

  /** Keeps record, dropping the oldest past the capacity. */
  void add(const Record& record) {
    HDelegate<void()> notify;
    {
      const std::scoped_lock lock(mutex_);
      lines_.append(Line{.seq = ++last_, .record = record});
      if (lines_.size() > capacity_) lines_.removeFirst();
      notify = notify_;
    }
    if (notify) notify();
  }

  /** The lines after seq, oldest first. */
  [[nodiscard]] QList<Line> since(qint64 seq) const {
    const std::scoped_lock lock(mutex_);
    QList<Line> out;
    for (const Line& line : lines_) {
      if (line.seq > seq) out.append(line);
    }
    return out;
  }

  /** The newest line's number; 0 before the first. */
  [[nodiscard]] qint64 last() const {
    const std::scoped_lock lock(mutex_);
    return last_;
  }

  /** Called after each line comes in; its target must outlive the ring. */
  void set_notify(HDelegate<void()> notify) {
    const std::scoped_lock lock(mutex_);
    notify_ = notify;
  }

  /** The sink to give the logger (or a Fanout). */
  [[nodiscard]] Sink sink() { return Sink::bind<&Ring::add>(*this); }

 private:
  const qsizetype capacity_;
  mutable std::mutex mutex_;
  QList<Line> lines_;          // Under mutex_.
  qint64 last_ = 0;            // Under mutex_.
  HDelegate<void()> notify_;  // Under mutex_.
};

}  // namespace owl::external::qt::log

#endif  // OWL_EXTERNAL_QT_LOG_RING_H

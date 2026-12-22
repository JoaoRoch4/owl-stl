// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::log::Ring (owl/external/qt/log/ring.h).
#include "owl/external/qt/log/ring.h"

#include <QList>

#include "owl/async/plainmutex.h"
#include "owl/external/qt/log/logger.h"
#include "owl/hdelegate.h"

namespace owl::external::qt::log {

Ring::Ring(qsizetype capacity) : capacity_(capacity > 0 ? capacity : 1) {}

void Ring::add(const Record& record) {
  HDelegate<void()> notify;
  {
    const owl::async::detail::plain_lock lock(mutex_);
    lines_.append(Line{.seq = ++last_, .record = record});
    if (lines_.size() > capacity_) lines_.removeFirst();
    notify = notify_;
  }
  if (notify) notify();
}

QList<Ring::Line> Ring::since(qint64 seq) const {
  const owl::async::detail::plain_lock lock(mutex_);
  QList<Line> out;
  for (const Line& line : lines_) {
    if (line.seq > seq) out.append(line);
  }
  return out;
}

qint64 Ring::last() const {
  const owl::async::detail::plain_lock lock(mutex_);
  return last_;
}

void Ring::set_notify(HDelegate<void()> notify) {
  const owl::async::detail::plain_lock lock(mutex_);
  notify_ = notify;
}

}  // namespace owl::external::qt::log

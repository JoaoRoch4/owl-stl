// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::agent::Alarm: hears a real finger (or mouse) on the
// window, so an agent knows the person touched the app while it acted.
// GUI thread only.
#ifndef OWL_EXTERNAL_QT_AGENT_ALARM_H
#define OWL_EXTERNAL_QT_AGENT_ALARM_H

#include <QElapsedTimer>
#include <QEvent>
#include <QObject>
#include <QPointer>
#include <QPointingDevice>
#include <QQuickWindow>
#include <QtGlobal>

namespace owl::external::qt::agent {

/** The longest lease, in ms. */
inline constexpr int kMaxLeaseMs = 10000;

/**
 * An event filter on the window: a pointer event from any device but ours
 * is real, unless a lease runs (the agent's own touches through adb, which
 * come from the system's device).
 */
class Alarm : public QObject {
  Q_OBJECT

 public:
  Alarm(QQuickWindow* window, const QPointingDevice* ours,
        QObject* parent = nullptr);

  /** Now, in monotonic ms. */
  [[nodiscard]] qint64 mark() const;
  /** Whether a real event came at or after the mark. */
  [[nodiscard]] bool touchedSince(qint64 mark) const;
  /** How long ago the last real event came; -1 before any. */
  [[nodiscard]] qint64 lastRealMsAgo() const;
  /** Real events don't count for ms (at most kMaxLeaseMs) from now. */
  void lease(int ms);
  /** When the lease ends, in mark()'s ms. */
  [[nodiscard]] qint64 leaseEndsAt() const { return lease_ends_; }

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  QPointer<QQuickWindow> window_;
  const QPointingDevice* ours_;
  QElapsedTimer clock_;
  qint64 last_real_ = -1;
  qint64 lease_ends_ = 0;
};

}  // namespace owl::external::qt::agent

#endif  // OWL_EXTERNAL_QT_AGENT_ALARM_H

// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::agent::Settle: when the screen has stopped moving after
// an action, judged by geometry (a playing video doesn't keep it waiting),
// and the scroll strokes that move a Flickable by a measure. GUI thread only.
#ifndef OWL_EXTERNAL_QT_AGENT_SETTLE_H
#define OWL_EXTERNAL_QT_AGENT_SETTLE_H

#include <QElapsedTimer>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRectF>
#include <QTimer>
#include <optional>

#include "owl/external/qt/agent/finger.h"

namespace owl::external::qt::agent {

/** Frames in a row with nothing moving that make the screen still. */
inline constexpr int kStillFrames = 3;
/** The longest any wait lasts, in ms. */
inline constexpr int kMaxWaitMs = 10000;

/**
 * Waits for the screen to be still: kStillFrames frames in a row in which no
 * Flickable of the window moves, and the target's rectangle and its
 * Flickable's content position stay. Without frames (a static screen), a
 * 100 ms timer looks again.
 */
class Settle : public QObject {
  Q_OBJECT

 public:
  explicit Settle(QQuickWindow* window, QObject* parent = nullptr);

  /**
   * Starts a watch; one at a time, a new one replaces the old. target may be
   * nullptr: then only the Flickables count. Ends in settled().
   */
  void watch(QQuickItem* target, int timeoutMs);
  /** Ends the watch without settled() (its client left). */
  void cancel();

 signals:
  /**
   * {settledInMs} or {timedOut: true} or {hidden: true}, with after:
   * describe() of the target and, inside a Flickable, its contentX and
   * contentY.
   */
  void settled(QJsonObject result);

 private:
  struct Look {
    QRectF rect;
    QPointF content;
    bool moving = false;
    bool operator==(const Look&) const = default;
  };

  [[nodiscard]] Look look() const;
  void check();
  void finish(QJsonObject result);

  QPointer<QQuickWindow> window_;
  QPointer<QQuickItem> target_;
  QPointer<QQuickItem> flickable_;
  bool watching_ = false;
  int timeout_ms_ = 0;
  int still_ = 0;
  Look last_;
  QElapsedTimer clock_;
  QTimer recheck_;
};

/** The item if it is a Flickable, or its nearest Flickable ancestor. */
[[nodiscard]] QQuickItem* flickableOf(QQuickItem* item);

/**
 * A vertical drag through the Flickable's middle that moves its content by
 * pages of its height, or by dp, at most 80% of the height a stroke (a
 * positive measure goes on, down the content). Without fling it lasts
 * max(300, distance x 4) ms, so the release is still; with fling, 120 ms.
 * std::nullopt when the item isn't in a Flickable.
 */
[[nodiscard]] std::optional<Stroke> scrollStroke(QQuickItem* flickable,
                                                 double pages, double dp,
                                                 bool fling);

}  // namespace owl::external::qt::agent

#endif  // OWL_EXTERNAL_QT_AGENT_SETTLE_H

// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::agent::Finger: a virtual finger on a Qt Quick window.
// Its touches go through Qt's window system queue, as a real finger's do,
// from a touch device of its own, in real time. GUI thread only.
#ifndef OWL_EXTERNAL_QT_AGENT_FINGER_H
#define OWL_EXTERNAL_QT_AGENT_FINGER_H

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickWindow>

namespace owl::external::qt::agent {

/** How long a tap holds, in ms. */
inline constexpr int kTapMs = 30;
/** The longest step of a drag, in ms. */
inline constexpr int kStepMs = 16;
/** The longest step of a drag, in logical pixels. */
inline constexpr int kStepPx = 16;

/**
 * One touch: down at from, up at to after ms. A tap has from == to and
 * kTapMs; a hold, from == to and a longer ms; a drag, two points.
 */
struct Stroke {
  QPointF from;
  QPointF to;
  int ms = kTapMs;
};

/** Which events carry the stroke. kMouse is for a comparison test only. */
enum class Path { kTouch, kMouse };

/** A finger on one window. One stroke at a time. */
class Finger : public QObject {
  Q_OBJECT

 public:
  explicit Finger(QQuickWindow* window, QObject* parent = nullptr);

  /** The touch device the finger's events come from (QTest's). */
  [[nodiscard]] const QPointingDevice* device() const { return device_; }
  /** Whether a stroke is going on. */
  [[nodiscard]] bool busy() const { return busy_; }

  /**
   * Starts a stroke; false while one goes on, or with no window. Each point
   * is clamped to the window as it is at that step, and done() comes after
   * the release.
   */
  bool stroke(const Stroke& stroke, Path path = Path::kTouch);

 signals:
  /**
   * After the release: {hit: describe() of the item at the press, or null;
   * from: [x, y]; to: [x, y]; ms; gone: whether the pressed item was
   * destroyed before the release}.
   */
  void done(QJsonObject result);

 private:
  enum class Phase { kPress, kMove, kRelease };

  void send(Phase phase, QPointF point);
  /** The next move, or the release once the moves are done. */
  void step();
  /** Waits until the step's time, from the press. */
  void scheduleStep();
  [[nodiscard]] QPointF onWindow(QPointF point) const;

  QPointer<QQuickWindow> window_;
  QPointingDevice* device_ = nullptr;
  QElapsedTimer clock_; /**< Since the finger was made. */
  int mouse_base_ = 0;  /**< QTest's mouse stamp when clock_ started. */
  bool busy_ = false;
  Path path_ = Path::kTouch;
  Stroke stroke_;
  qint64 pressed_at_ = 0; /**< clock_'s ms at the press. */
  int steps_ = 0;         /**< Moves of the stroke; 0 for a tap or hold. */
  int step_ = 0;          /**< Moves made. */
  QPointF last_;          /**< Where the finger is. */
  QPointer<QQuickItem> pressed_;
  bool had_item_ = false;
  QJsonObject hit_;
};

}  // namespace owl::external::qt::agent

#endif  // OWL_EXTERNAL_QT_AGENT_FINGER_H

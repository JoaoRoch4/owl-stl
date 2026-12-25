// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_EXTERNAL_QT_CONTROLS_HAPTICS_H
#define OWL_EXTERNAL_QT_CONTROLS_HAPTICS_H

#include <qqmlregistration.h>

#include <QObject>

namespace owl::external::qt::controls {

/**
 * The phone's own touch feedback for QML: a short buzz when a hold opens the
 * item menu. Android's View.performHapticFeedback on the window, which
 * follows the system's vibration setting and needs no VIBRATE permission;
 * nothing elsewhere.
 */
class Haptics : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  /** The buzz of a long press (HapticFeedbackConstants.LONG_PRESS). */
  Q_INVOKABLE void longPress();
};

}  // namespace owl::external::qt::controls

#endif  // OWL_EXTERNAL_QT_CONTROLS_HAPTICS_H

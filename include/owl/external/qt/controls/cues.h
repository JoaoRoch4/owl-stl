// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_EXTERNAL_QT_CONTROLS_CUES_H
#define OWL_EXTERNAL_QT_CONTROLS_CUES_H

#include <qqmlregistration.h>

#include <QObject>

class QJSEngine;
class QQmlEngine;

namespace owl::external::qt::controls {

/**
 * What happened in a control that an app may want to sound: the controls say
 * it here, and an app with sounds listens (told()). Without one, nothing.
 */
class Cues : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  enum Cue {
    SwitchOn,
    SwitchOff,
  };
  Q_ENUM(Cue)

  static Cues* instance();
  /** The same one for every QML engine, and never the engine's to delete. */
  static Cues* create(QQmlEngine* qml, QJSEngine* js);

  Q_INVOKABLE void happened(owl::external::qt::controls::Cues::Cue cue);

 signals:
  void told(owl::external::qt::controls::Cues::Cue cue);

 private:
  Cues() = default;
};

}  // namespace owl::external::qt::controls

#endif  // OWL_EXTERNAL_QT_CONTROLS_CUES_H

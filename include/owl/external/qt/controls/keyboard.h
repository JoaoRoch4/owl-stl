// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_EXTERNAL_QT_CONTROLS_KEYBOARD_H
#define OWL_EXTERNAL_QT_CONTROLS_KEYBOARD_H

#include <qqmlregistration.h>

#include <QObject>

namespace owl::external::qt::controls {

/**
 * The on-screen keyboard for QML: Qt.inputMethod comes as a plain QObject to
 * QML's compiler, so its show() and hide() can't be compiled; these can. For
 * the search fields and the dialogs that type a name or a link. Defined in
 * keyboard.cpp, which clangd takes this header's flags from.
 */
class Keyboard : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  Q_INVOKABLE void show();
  Q_INVOKABLE void hide();
};

}  // namespace owl::external::qt::controls

#endif  // OWL_EXTERNAL_QT_CONTROLS_KEYBOARD_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_EXTERNAL_QT_CONTROLS_CLIPBOARD_H
#define OWL_EXTERNAL_QT_CONTROLS_CLIPBOARD_H

#include <qqmlregistration.h>

#include <QObject>
#include <QString>

namespace owl::external::qt::controls {

/**
 * The system clipboard for QML, which has none of its own: the info
 * window's "copy" (a tap on a row, or all of it: InfoReader::text()). Its
 * definitions are in a .cpp of their own, so clangd takes this header's flags
 * from it (2026-10-25: from another target's source it found no
 * qqmlregistration.h).
 */
class Clipboard : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  using QObject::QObject;

  Q_INVOKABLE void setText(const QString& text);
};

}  // namespace owl::external::qt::controls

#endif  // OWL_EXTERNAL_QT_CONTROLS_CLIPBOARD_H

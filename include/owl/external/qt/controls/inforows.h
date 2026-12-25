// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_EXTERNAL_QT_CONTROLS_INFOROWS_H
#define OWL_EXTERNAL_QT_CONTROLS_INFOROWS_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>

namespace owl::external::qt::controls {

// The info cards' lines (MediaInfo, imageSections, FileActions::info), as QML
// value types: QML reads them typed (infoRow, infoSection), not as maps, so
// its bindings compile to C++.

/** A line: "Resolution" and "1920 × 1080", already worded. */
struct InfoRow {
  Q_GADGET
  QML_VALUE_TYPE(infoRow)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString label MEMBER label FINAL)
  Q_PROPERTY(QString value MEMBER value FINAL)
  Q_PROPERTY(bool holds MEMBER holds FINAL)

 public:
  QString label;
  QString value;
  /** Holding it does something of the app's own (InfoDialog::held). */
  bool holds = false;

  friend bool operator==(const InfoRow&, const InfoRow&) = default;
};

/** A titled group of lines: "Video", then its codec, resolution… */
struct InfoSection {
  Q_GADGET
  QML_VALUE_TYPE(infoSection)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString title MEMBER title FINAL)
  Q_PROPERTY(QList<owl::external::qt::controls::InfoRow> rows MEMBER rows FINAL)
  Q_PROPERTY(bool folded MEMBER folded FINAL)

 public:
  QString title;
  QList<InfoRow> rows;
  /** A long one (every library): the technical info starts it closed. */
  bool folded = false;

  friend bool operator==(const InfoSection&, const InfoSection&) = default;
};

}  // namespace owl::external::qt::controls

#endif  // OWL_EXTERNAL_QT_CONTROLS_INFOROWS_H

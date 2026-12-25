// SPDX-License-Identifier: BSD-3-Clause

#include "owl/external/qt/controls/cues.h"

#include <QJSEngine>

namespace owl::external::qt::controls {

Cues* Cues::instance() {
  static Cues cues;
  return &cues;
}

Cues* Cues::create(QQmlEngine* /*qml*/, QJSEngine* /*js*/) {
  QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
  return instance();
}

void Cues::happened(Cue cue) { emit told(cue); }

}  // namespace owl::external::qt::controls

#include "moc_cues.cpp"  // IWYU pragma: keep

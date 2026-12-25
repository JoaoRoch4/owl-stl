// SPDX-License-Identifier: BSD-3-Clause

#include "owl/external/qt/controls/clipboard.h"

#include <QClipboard>
#include <QGuiApplication>

namespace owl::external::qt::controls {

void Clipboard::setText(const QString& text) {
  QGuiApplication::clipboard()->setText(text);
}

}  // namespace owl::external::qt::controls

#include "moc_clipboard.cpp"  // IWYU pragma: keep

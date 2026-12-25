// SPDX-License-Identifier: BSD-3-Clause

#include "owl/external/qt/controls/keyboard.h"

#include <QGuiApplication>
#include <QInputMethod>

namespace owl::external::qt::controls {

void Keyboard::show() { QGuiApplication::inputMethod()->show(); }

void Keyboard::hide() { QGuiApplication::inputMethod()->hide(); }

}  // namespace owl::external::qt::controls

#include "moc_keyboard.cpp"  // IWYU pragma: keep

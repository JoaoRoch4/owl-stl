// SPDX-License-Identifier: BSD-3-Clause
// owl::external::qt::core::naturalCompare: names in natural order, the same
// on every platform. Came from the OwlView's src/core/naturalorder.h (the
// user, 2026-12-14: "A owl-stl que ja existe", "Ja tem a pasta
// external/qt"), the first piece of owl::qt-core.
#ifndef OWL_EXTERNAL_QT_CORE_NATURALORDER_H
#define OWL_EXTERNAL_QT_CORE_NATURALORDER_H

#include <QStringView>

namespace owl::external::qt::core {

/**
 * Names in natural order, the same on every platform: runs of digits compare
 * as numbers ("ep2" before "ep10"), letters without their case ("apple"
 * before "Banana"). Names alike but for case or leading zeros still get an
 * order ("Apple" before "apple", "1" before "01"), so sorting is stable
 * across runs.
 *
 * Not QCollator: Qt for Android is built without ICU, and the POSIX collator
 * it falls back to ignores numeric mode and case insensitivity (it only
 * warns), so on the phone "ep10" came before "ep2" and "Zebra" before
 * "apple". Only ASCII digits count as numbers: other scripts' digits compare
 * as letters, which keeps the order a strict weak one (std::sort needs it).
 *
 * < 0 when a comes first, > 0 when b does, 0 for the same text.
 */
int naturalCompare(QStringView a, QStringView b);

/** naturalCompare as a "less than", for std::sort and friends. */
inline bool naturalLess(QStringView a, QStringView b) {
  return naturalCompare(a, b) < 0;
}

}  // namespace owl::external::qt::core

#endif  // OWL_EXTERNAL_QT_CORE_NATURALORDER_H

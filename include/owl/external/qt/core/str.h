// SPDX-License-Identifier: BSD-3-Clause
// owl::str<QString>, and a QString taken by any other owl::str (the user,
// 2026-12-26: "Aceita templates tipo str<QString>"). Headers only.
#ifndef OWL_EXTERNAL_QT_CORE_STR_H
#define OWL_EXTERNAL_QT_CORE_STR_H

#include <QString>
#include <QStringView>
#include <QtTypes>
#include <concepts>
#include <cstddef>
#include <string_view>

#include "owl/str.h"

/** A QString, or what inherits it, as str<QString> does. */
template <std::derived_from<QString> T>
struct owl::str_traits<T> {
  using char_type = char16_t;
  using base = QString;

  static QString make(std::u16string_view text) {
    return QStringView(text).toString();
  }
  static std::u16string_view view(QStringView text) {
    return {text.utf16(), static_cast<std::size_t>(text.size())};
  }
};

#endif  // OWL_EXTERNAL_QT_CORE_STR_H

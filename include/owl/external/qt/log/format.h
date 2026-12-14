// SPDX-License-Identifier: BSD-3-Clause
// std::formatter for the Qt types an app hands its log, so
// log.info(kCat, "opened {}", url) compiles and is checked like any
// std::format argument. Each is written as UTF-8 and takes a string's
// format specification ("{:>10}").
#ifndef OWL_EXTERNAL_QT_LOG_FORMAT_H
#define OWL_EXTERNAL_QT_LOG_FORMAT_H

#include <QByteArray>
#include <QLatin1StringView>
#include <QString>
#include <QStringView>
#include <QUrl>
#include <format>
#include <string_view>

namespace owl::external::qt::log::detail {

/** A formatter that writes UTF-8 bytes it gets from a Qt value. */
struct Utf8Formatter : std::formatter<std::string_view, char> {
  template <class Context>
  auto write(const QByteArray& utf8, Context& context) const {
    return std::formatter<std::string_view, char>::format(
        std::string_view(utf8.constData(),
                         static_cast<std::size_t>(utf8.size())),
        context);
  }
};

}  // namespace owl::external::qt::log::detail

template <>
struct std::formatter<QString, char>
    : owl::external::qt::log::detail::Utf8Formatter {
  template <class Context>
  auto format(const QString& value, Context& context) const {
    return write(value.toUtf8(), context);
  }
};

template <>
struct std::formatter<QStringView, char>
    : owl::external::qt::log::detail::Utf8Formatter {
  template <class Context>
  auto format(QStringView value, Context& context) const {
    return write(value.toUtf8(), context);
  }
};

template <>
struct std::formatter<QLatin1StringView, char>
    : owl::external::qt::log::detail::Utf8Formatter {
  template <class Context>
  auto format(QLatin1StringView value, Context& context) const {
    return write(QString(value).toUtf8(), context);
  }
};

/** The bytes as they are: Qt keeps text in a QByteArray as UTF-8. */
template <>
struct std::formatter<QByteArray, char>
    : owl::external::qt::log::detail::Utf8Formatter {
  template <class Context>
  auto format(const QByteArray& value, Context& context) const {
    return write(value, context);
  }
};

/** The URL as QUrl::toString() writes it. */
template <>
struct std::formatter<QUrl, char>
    : owl::external::qt::log::detail::Utf8Formatter {
  template <class Context>
  auto format(const QUrl& value, Context& context) const {
    return write(value.toString().toUtf8(), context);
  }
};

#endif  // OWL_EXTERNAL_QT_LOG_FORMAT_H
